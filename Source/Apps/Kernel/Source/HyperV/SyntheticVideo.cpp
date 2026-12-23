////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SYNTHETICVIDEO_CPP_
#define _SYNTHETICVIDEO_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The video device of Hyper-V, in a generation 2 machine. A generation 1 machine has the VGA card, and the device stays closed there.

    The size of the screen: UEFI has only one, of 1024 x 768. Hyper-V tells how large the screen can be, and one message sets another size.
        The picture stays in the memory that UEFI has set up, which has room for more than its own size. There is a message for its address
        too (3), but do not send that one: the memory is gone for a moment then, and the text that the kernel displays meanwhile is a fault.
    What changed: while a window to the machine is open, Hyper-V wants to know which parts of the picture changed. In the size of UEFI it finds
        out by itself, but after another size was set it misses most of what is not told: old pointers and halves of menus stay in the window.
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

#define VIDEO_CHANGED			10		//A part of the picture that is new.
#define VIDEO_SIZES_REQUEST		13
#define VIDEO_SIZES				14

#define VIDEO_VERSION			0x50003	//3.5, since Windows 10 and Windows Server 2016.
#define PIPE_DATA				1
#define SHAPE_LAST_PART			0xFF
#define MAX_SIZES				64
#define READY_TIME				1000	//Milliseconds to wait for all the answers.
#define MAX_CHANGED				8		//Parts that are remembered, more become one that is larger.
#define CHANGED_TIME			10		//Milliseconds between two messages about them.
#define CHANGED_STACK_SIZE		8192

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

typedef struct _tag_Video_Features {
	VIDEOMESSAGE Header;
	byte bWantChanged;			//VIDEO_CHANGED, and then three more that are not used here.
} __attribute__((packed)) VIDEOFEATURES;

typedef struct _tag_Changed_Part {
	int iLeft;
	int iTop;
	int iRight;					//The first column and line after it.
	int iBottom;
} __attribute__((packed)) CHANGEDPART;

typedef struct _tag_Video_Changed {
	VIDEOMESSAGE Header;
	byte uScreen;
	byte uCount;				//1
	CHANGEDPART Part;
} __attribute__((packed)) VIDEOCHANGED;

//The start of every message, for the size of all of it.
#define VIDEO_HEADER(Type, uKind)	{ PIPE_DATA, sizeof(Type) - 2 * sizeof(uint), uKind, sizeof(Type) - 2 * sizeof(uint) }

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static struct _tag_Vmbus_Channel * volatile gChannel;	//NULL while the size can not be set.
static uint gMaxWidth;
static uint gMaxHeight;
static uint gMaxBytes;
static WAITQUEUE gReadyQueue;

static struct _tag_Vmbus_Channel * volatile gChangedChannel;	//NULL until the thread runs.
static volatile bool gWantChanged;
static KLOCK gChangedLock;				//For gParts, gPartCount and the size.
static CHANGEDPART gParts[MAX_CHANGED];
static uint gPartCount;
static uint gWidth;						//The size that the screen has now.
static uint gHeight;
static WAITQUEUE gChangedQueue;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool Touches(const CHANGEDPART *pOne, const CHANGEDPART *pTwo)
{
	return pOne->iLeft <= pTwo->iRight && pTwo->iLeft <= pOne->iRight && pOne->iTop <= pTwo->iBottom && pTwo->iTop <= pOne->iBottom;
}

static void Include(CHANGEDPART *pPart, const CHANGEDPART *pNew)
{
	pPart->iLeft = (pNew->iLeft < pPart->iLeft) ? pNew->iLeft : pPart->iLeft;
	pPart->iTop = (pNew->iTop < pPart->iTop) ? pNew->iTop : pPart->iTop;
	pPart->iRight = (pNew->iRight > pPart->iRight) ? pNew->iRight : pPart->iRight;
	pPart->iBottom = (pNew->iBottom > pPart->iBottom) ? pNew->iBottom : pPart->iBottom;
}

void SyntheticVideo::Changed(uint uX, uint uY, uint uWidth, uint uHeight)
{
	if(!gChangedChannel || !gWantChanged || Locks_InPanic())
	{
		return;
	}
	const CHANGEDPART New = { (int)uX, (int)uY, (int)(uX + uWidth), (int)(uY + uHeight) };
	const uint uFlags = KLock_Acquire(&gChangedLock);
	uint uPart = 0;
	while(uPart < gPartCount && !Touches(&gParts[uPart], &New))
	{
		uPart++;
	}
	const bool bFirst = gPartCount == 0;
	if(uPart < gPartCount || gPartCount == MAX_CHANGED)
	{
		Include(&gParts[(uPart < gPartCount) ? uPart : MAX_CHANGED - 1], &New);
	}
	else{
		memcpy(&gParts[gPartCount++], &New, sizeof(New));
	}
	KLock_Release(&gChangedLock, uFlags);
	if(bFirst)
	{
		Scheduler::WakeAll(&gChangedQueue);
	}
}

//The part can be from before the screen became smaller.
static bool SendChanged(struct _tag_Vmbus_Channel *pChannel, const CHANGEDPART *pPart, uint uWidth, uint uHeight)
{
	VIDEOCHANGED Message = { VIDEO_HEADER(VIDEOCHANGED, VIDEO_CHANGED), 0, 1, *pPart };
	Message.Part.iRight = (Message.Part.iRight < (int)uWidth) ? Message.Part.iRight : (int)uWidth;
	Message.Part.iBottom = (Message.Part.iBottom < (int)uHeight) ? Message.Part.iBottom : (int)uHeight;
	return Message.Part.iLeft >= Message.Part.iRight || Message.Part.iTop >= Message.Part.iBottom
		|| VMBus::Send(pChannel, &Message, sizeof(Message), 1, false);
}

//Sends the parts that changed. What changes while it sleeps goes together in the next messages.
static void ChangedThread(void *pArgument)
{
	(void)Bkl::ReleaseAll();
	for(;;)
	{
		const uint uSeen = gChangedQueue.uGeneration;
		CHANGEDPART Parts[MAX_CHANGED];
		const uint uFlags = KLock_Acquire(&gChangedLock);
		const uint uCount = gPartCount;
		const uint uWidth = gWidth;
		const uint uHeight = gHeight;
		memcpy(Parts, gParts, uCount * sizeof(CHANGEDPART));
		gPartCount = 0;
		KLock_Release(&gChangedLock, uFlags);
		if(!uCount)
		{
			(void)Scheduler::Wait(&gChangedQueue, uSeen, WAIT_FOREVER, false);
			continue;
		}
		for(uint uPart = 0; uPart < uCount; uPart++)
		{
			const CHANGEDPART *pPart = &Parts[uPart];
			if(!SendChanged(gChangedChannel, pPart, uWidth, uHeight))
			{
				//There was no room for the message: again after the pause.
				SyntheticVideo::Changed(pPart->iLeft, pPart->iTop, pPart->iRight - pPart->iLeft, pPart->iBottom - pPart->iTop);
			}
		}
		(void)Scheduler::Sleep(CHANGED_TIME, false);
	}
}

//Hyper-V says it at the start, and each time that a window to the machine is opened or closed. A new window needs the whole picture.
static void WantChanged(struct _tag_Vmbus_Channel *pChannel, bool bWant)
{
	const BOOTEFI *pEfi = Efi::Info();
	if(!pEfi || !pEfi->uScreen)
	{
		return;
	}
	if(!gChangedChannel)
	{
		KLock_Init(&gChangedLock, "screen changes", LOCK_RANK_VIDEO);
		if(!gWidth)
		{
			gWidth = pEfi->uScreenWidth;
			gHeight = pEfi->uScreenHeight;
		}
		if(!Scheduler::CreateThread("Video", ChangedThread, NULL, CHANGED_STACK_SIZE))
		{
			return;
		}
	}
	gChangedChannel = pChannel;
	gWantChanged = bWant;
	SyntheticVideo::Changed(0, 0, gWidth, gHeight);
}

void SyntheticVideo::ShowAll(void)
{
	const CHANGEDPART All = { 0, 0, (int)gWidth, (int)gHeight };
	if(gChangedChannel && gWantChanged)
	{
		(void)SendChanged(gChangedChannel, &All, gWidth, gHeight);
	}
}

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
	else if(pMessage->uType == VIDEO_FEATURES && uBytes >= sizeof(VIDEOFEATURES))
	{
		HidePointer(pChannel); //A window that was just opened does not know it yet.
		WantChanged(pChannel, ((const VIDEOFEATURES *)pData)->bWantChanged != 0);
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
	if(!gChannel || !SendSize(gChannel, uWidth, uHeight, uBytesPerLine))
	{
		return false;
	}
	gWidth = uWidth;
	gHeight = uHeight;
	SyntheticVideo::Changed(0, 0, uWidth, uHeight);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//da0a7802-e377-4aac-8e77-0558eb1073f8
const VMBUSSERVICE gVideoService = { "Video",
	{ 0x02, 0x78, 0x0A, 0xDA, 0x77, 0xE3, 0xAC, 0x4A, 0x8E, 0x77, 0x05, 0x58, 0xEB, 0x10, 0x73, 0xF8 },
	false, VideoOpened, VideoReceived, NULL, 0 };

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
