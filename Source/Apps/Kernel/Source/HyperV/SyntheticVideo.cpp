////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SYNTHETICVIDEO_CPP_
#define _SYNTHETICVIDEO_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The video device of Hyper-V, in a generation 2 machine. A generation 1 machine has the VGA card, and the device stays closed there.

    The size of the screen: UEFI has only one, of 1024 x 768. Hyper-V tells how large the screen can be, and one message sets another size.
        The picture stays in the memory that UEFI has set up, which has room for more than its own size. There is a message for its address
        too (3), but do not send that one: the memory is gone for a moment then, and the text that the kernel displays meanwhile is a fault.
    The pointer: Hyper-V always draws one where the mouse of Windows is, a small dot until the system says what else. TediOS draws its own
        pointer, so Hyper-V gets one that can not be seen.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "SyntheticVideo.h"
#include "VMBus.h"

#include "../Core/Efi.h"
#include "../Core/Paging.H"
#include "../Core/Scheduler.h"
#include "../Drivers/SerialPort.h"
#include "../Drivers/Timer.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define VIDEO_REQUEST			1		//Asks for a version.
#define VIDEO_RESPONSE			2
#define VIDEO_SITUATION			5		//The size of the screen.
#define VIDEO_POINTER_POSITION	7
#define VIDEO_POINTER_SHAPE		8
#define VIDEO_FEATURES			9		//What Hyper-V wants to know from now on. Also when a window to the machine was opened.

#define VIDEO_SIZES_REQUEST		13
#define VIDEO_SIZES				14

#define VIDEO_VERSION			0x50003	//3.5, since Windows 10 and Windows Server 2016.
#define PIPE_DATA				1
#define SHAPE_LAST_PART			0xFF
#define MAX_SIZES				64
#define READY_TIME				1000	//Milliseconds to wait for all the answers.

typedef struct _tag_Video_Message {
	uint uPipeType;
	uint uPipeBytes;			//Of all that follows.
	uint uType;					//VIDEO_*
	uint uBytes;				//Of all that follows, with uType and this.
} __attribute__((packed)) VIDEOMESSAGE;

typedef struct _tag_Video_Request {
	VIDEOMESSAGE Header;
	uint uVersion;
} __attribute__((packed)) VIDEOREQUEST;

typedef struct _tag_Video_Response {
	VIDEOMESSAGE Header;
	uint uVersion;
	byte bAccepted;
	byte uMaxScreens;
} __attribute__((packed)) VIDEORESPONSE;

typedef struct _tag_Video_Situation {
	VIDEOMESSAGE Header;
	ui64 uContext;
	byte uScreens;				//1, what follows is for that one.
	byte bActive;
	uint uOffset;				//Always 0.
	byte uBitsPerPixel;
	uint uWidth;
	uint uHeight;
	uint uBytesPerLine;
} __attribute__((packed)) VIDEOSITUATION;

typedef struct _tag_Video_Sizes_Request {
	VIDEOMESSAGE Header;
	byte uMaxCount;
} __attribute__((packed)) VIDEOSIZESREQUEST;

typedef struct _tag_Video_Sizes {
	VIDEOMESSAGE Header;
	byte uMonitor[128];			//As a monitor describes itself (EDID).
	byte uCount;
	byte uDefault;
	byte bStandard;
	struct {
		ushort uWidth;
		ushort uHeight;
	} __attribute__((packed)) Sizes[MAX_SIZES];	//Only uCount of them.
} __attribute__((packed)) VIDEOSIZES;
#define VIDEO_SIZES_BYTES	(sizeof(VIDEOSIZES) - MAX_SIZES * 2 * sizeof(ushort))	//Without the sizes.

typedef struct _tag_Video_Pointer_Position {
	VIDEOMESSAGE Header;
	byte bVisible;				//Hyper-V draws the dot when this is 0.
	byte uScreen;
	int iX;
	int iY;
} __attribute__((packed)) VIDEOPOINTERPOSITION;

typedef struct _tag_Video_Pointer_Shape {
	VIDEOMESSAGE Header;
	byte uPart;
	byte bAlpha;				//4 bytes for each pixel, the last one says how much of it can be seen.
	uint uWidth;
	uint uHeight;
	uint uHotX;					//The pixel that points.
	uint uHotY;
	byte uPixels[4];
} __attribute__((packed)) VIDEOPOINTERSHAPE;

//The start of every message, for the size of all of it.
#define VIDEO_HEADER(Type, uKind)	{ PIPE_DATA, sizeof(Type) - 2 * sizeof(uint), uKind, sizeof(Type) - 2 * sizeof(uint) }

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static struct _tag_Vmbus_Channel * volatile gChannel;	//NULL while the size can not be set.
static uint gMaxWidth;
static uint gMaxHeight;
static uint gMaxBytes;
static WAITQUEUE gReadyQueue;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void VideoOpened(struct _tag_Vmbus_Channel *pChannel)
{
	const VIDEOREQUEST Request = { VIDEO_HEADER(VIDEOREQUEST, VIDEO_REQUEST), VIDEO_VERSION };
	(void)VMBus::Send(pChannel, &Request, sizeof(Request), 1, false);
}

//One pixel that can almost not be seen. When it can not be seen at all, some windows to the machine draw it black.
static void HidePointer(struct _tag_Vmbus_Channel *pChannel)
{
	const VIDEOPOINTERSHAPE Shape = { VIDEO_HEADER(VIDEOPOINTERSHAPE, VIDEO_POINTER_SHAPE), SHAPE_LAST_PART, 1, 1, 1, 0, 0, { 0, 1, 1, 1 } };
	const VIDEOPOINTERPOSITION Position = { VIDEO_HEADER(VIDEOPOINTERPOSITION, VIDEO_POINTER_POSITION), 1, 0, 0, 0 };
	(void)VMBus::Send(pChannel, &Shape, sizeof(Shape), 1, false);
	(void)VMBus::Send(pChannel, &Position, sizeof(Position), 1, false);
}

//Keeps the largest width and height: anything up to that is possible, not only the sizes in the list.
static void TakeSizes(struct _tag_Vmbus_Channel *pChannel, const VIDEOSIZES *pSizes, uint uBytes)
{
	const uint uFit = (uBytes - VIDEO_SIZES_BYTES) / sizeof(pSizes->Sizes[0]);
	gMaxWidth = 0;
	gMaxHeight = 0;
	for(uint uSize = 0; uSize < pSizes->uCount && uSize < uFit; uSize++)
	{
		gMaxWidth = (pSizes->Sizes[uSize].uWidth > gMaxWidth) ? pSizes->Sizes[uSize].uWidth : gMaxWidth;
		gMaxHeight = (pSizes->Sizes[uSize].uHeight > gMaxHeight) ? pSizes->Sizes[uSize].uHeight : gMaxHeight;
	}
	const uint uMegabytes = VMBus::DeviceMemory(pChannel);
	gMaxBytes = (uMegabytes < DEVICE_MAX_BYTES / 1048576) ? uMegabytes * 1048576 : DEVICE_MAX_BYTES;
	Serial->Log("VMBus: the screen can be %u x %u, with %u MB", gMaxWidth, gMaxHeight, uMegabytes);

	const BOOTEFI *pEfi = Efi::Info();
	if(pEfi && pEfi->uScreen && gMaxWidth && gMaxHeight)
	{
		gChannel = pChannel;
		Scheduler::WakeAll(&gReadyQueue);
	}
}

static bool SendSize(struct _tag_Vmbus_Channel *pChannel, uint uWidth, uint uHeight, uint uBytesPerLine)
{
	const VIDEOSITUATION Situation = { VIDEO_HEADER(VIDEOSITUATION, VIDEO_SITUATION), 0, 1, 1, 0, 32, uWidth, uHeight, uBytesPerLine };
	return VMBus::Send(pChannel, &Situation, sizeof(Situation), 1, false);
}

static void VideoReceived(struct _tag_Vmbus_Channel *pChannel, byte *pData, uint uBytes, ui64 uId)
{
	const VIDEOMESSAGE *pMessage = (const VIDEOMESSAGE *)pData;
	if(uBytes < sizeof(VIDEOMESSAGE) || pMessage->uPipeType != PIPE_DATA)
	{
		return;
	}
	if(pMessage->uType == VIDEO_RESPONSE && uBytes >= sizeof(VIDEORESPONSE))
	{
		if(!((const VIDEORESPONSE *)pData)->bAccepted)
		{
			Serial->Log("VMBus: the video device has another version");
			return;
		}
		HidePointer(pChannel);
		const VIDEOSIZESREQUEST Request = { VIDEO_HEADER(VIDEOSIZESREQUEST, VIDEO_SIZES_REQUEST), MAX_SIZES };
		(void)VMBus::Send(pChannel, &Request, sizeof(Request), 1, false);
	}
	else if(pMessage->uType == VIDEO_FEATURES)
	{
		HidePointer(pChannel); //A window that was just opened does not know it yet.
	}
	else if(pMessage->uType == VIDEO_SIZES && uBytes >= VIDEO_SIZES_BYTES)
	{
		TakeSizes(pChannel, (const VIDEOSIZES *)pData, uBytes);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void SyntheticVideo::WaitUntilReady(void)
{
	static volatile bool bWaited; //Only once, also when there is no answer.
	if(bWaited || !Efi::Info())
	{
		return;
	}
	const uint uStart = GetTickCount();
	if(VMBus::WaitForOffer(&gVideoService, READY_TIME))
	{
		for(;;)
		{
			const uint uSeen = gReadyQueue.uGeneration;
			const uint uTime = GetTickCount() - uStart;
			if(gChannel || uTime >= READY_TIME)
			{
				break;
			}
			(void)Scheduler::Wait(&gReadyQueue, uSeen, READY_TIME - uTime, false);
		}
	}
	bWaited = true;
}

bool SyntheticVideo::HasSize(uint uWidth, uint uHeight)
{
	return gChannel && uWidth <= gMaxWidth && uHeight <= gMaxHeight && (ui64)uWidth * uHeight * sizeof(uint) <= gMaxBytes;
}

bool SyntheticVideo::SetSize(uint uWidth, uint uHeight, uint uBytesPerLine)
{
	return gChannel && SendSize(gChannel, uWidth, uHeight, uBytesPerLine);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//da0a7802-e377-4aac-8e77-0558eb1073f8
const VMBUSSERVICE gVideoService = { "Video",
	{ 0x02, 0x78, 0x0A, 0xDA, 0x77, 0xE3, 0xAC, 0x4A, 0x8E, 0x77, 0x05, 0x58, 0xEB, 0x10, 0x73, 0xF8 },
	false, VideoOpened, VideoReceived, NULL, 0 };

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
