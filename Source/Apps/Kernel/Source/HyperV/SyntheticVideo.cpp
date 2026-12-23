////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SYNTHETICVIDEO_CPP_
#define _SYNTHETICVIDEO_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The video device of Hyper-V, only for its pointer. Hyper-V always draws one where the mouse of Windows is: a small dot, until the
        system says what else. TediOS draws its own pointer, so Hyper-V gets one that can not be seen.

    The picture does not need this device: Hyper-V keeps displaying the memory that UEFI has set up, see GraphicsScreen. A generation 1
        machine has the VGA card for that, and the device stays closed there.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "VMBus.h"

#include "../Drivers/SerialPort.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define VIDEO_REQUEST			1		//Asks for a version.
#define VIDEO_RESPONSE			2
#define VIDEO_POINTER_POSITION	7
#define VIDEO_POINTER_SHAPE		8
#define VIDEO_FEATURES			9		//What Hyper-V wants to know from now on. Also when a window to the machine was opened.

#define VIDEO_VERSION			0x50003	//3.5, since Windows 10 and Windows Server 2016.
#define PIPE_DATA				1
#define SHAPE_LAST_PART			0xFF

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

static void VideoReceived(struct _tag_Vmbus_Channel *pChannel, byte *pData, uint uBytes, ui64 uId)
{
	const VIDEOMESSAGE *pMessage = (const VIDEOMESSAGE *)pData;
	if(uBytes < sizeof(VIDEOMESSAGE) || pMessage->uPipeType != PIPE_DATA)
	{
		return;
	}
	if(pMessage->uType == VIDEO_RESPONSE && uBytes >= sizeof(VIDEORESPONSE) && !((const VIDEORESPONSE *)pData)->bAccepted)
	{
		Serial->Log("VMBus: the video device has another version");
	}
	else if(pMessage->uType == VIDEO_RESPONSE || pMessage->uType == VIDEO_FEATURES)
	{
		HidePointer(pChannel); //A window that was just opened does not know it yet.
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//da0a7802-e377-4aac-8e77-0558eb1073f8
const VMBUSSERVICE gVideoService = { "Video",
	{ 0x02, 0x78, 0x0A, 0xDA, 0x77, 0xE3, 0xAC, 0x4A, 0x8E, 0x77, 0x05, 0x58, 0xEB, 0x10, 0x73, 0xF8 },
	false, VideoOpened, VideoReceived, NULL, 0 };

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
