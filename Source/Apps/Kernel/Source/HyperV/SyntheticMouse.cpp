////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SYNTHETICMOUSE_CPP_
#define _SYNTHETICMOUSE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The mouse of Hyper-V. It sends positions and not movements, so the pointer is where the one of Windows is, and can leave
        the window of the virtual machine by itself.

    A game that captures the mouse needs movements, and those have no end at the edge of a window. So the channel is closed
        then (see Mouse::Capture()), and Hyper-V goes back to the PS/2 mouse until it is open again.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "VMBus.h"

#include "../Drivers/Mouse.h"
#include "../Drivers/PS2Controller.h"
#include "../Drivers/SerialPort.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MOUSE_REQUEST			0		//Asks for a version.
#define MOUSE_RESPONSE			1
#define MOUSE_DEVICE_INFO		2		//What it sends, as the descriptor of a USB mouse. It wants an answer.
#define MOUSE_DEVICE_INFO_ACK	3
#define MOUSE_REPORT			4

#define MOUSE_VERSION			0x20000	//2.0
#define PIPE_DATA				1

typedef struct _tag_Mouse_Message {
	uint uPipeType;
	uint uPipeBytes;			//Of all that follows.
	uint uType;					//MOUSE_*
	uint uBytes;				//Of all that follows.
} MOUSEMESSAGE;

typedef struct _tag_Mouse_Request {
	MOUSEMESSAGE Header;
	uint uVersion;
} MOUSEREQUEST;

typedef struct _tag_Mouse_Response {
	MOUSEMESSAGE Header;
	uint uVersion;
	byte bApproved;
} MOUSERESPONSE;

typedef struct _tag_Mouse_Info_Ack {
	MOUSEMESSAGE Header;
	byte uReserved;
} __attribute__((packed)) MOUSEINFOACK;

typedef struct _tag_Mouse_Report {	//As the descriptor says it, which is always the same.
	MOUSEMESSAGE Header;
	byte uButtons;				//The lowest bits are the same as MOUSEBUTTON_*.
	ushort uX;					//0 to MOUSE_MAX_POSITION, over the whole screen.
	ushort uY;
	schar iWheel;				//Up is positive.
} __attribute__((packed)) MOUSEREPORT;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void MouseOpened(struct _tag_Vmbus_Channel *pChannel)
{
	const MOUSEREQUEST Request = { { PIPE_DATA, 3 * sizeof(uint), MOUSE_REQUEST, sizeof(uint) }, MOUSE_VERSION };
	(void)VMBus::Send(pChannel, &Request, sizeof(Request), 1, true);
}

static void MouseReceived(struct _tag_Vmbus_Channel *pChannel, byte *pData, uint uBytes, ui64 uId)
{
	const MOUSEMESSAGE *pMessage = (const MOUSEMESSAGE *)pData;
	if(uBytes < sizeof(MOUSEMESSAGE) || pMessage->uPipeType != PIPE_DATA)
	{
		return;
	}
	static uint uTEMP = 0; //TEMP
	if(pMessage->uType != MOUSE_REPORT || uTEMP++ < 400) { char sHex[200]; uint n = 0; for(uint i = 8; i < uBytes && n < 190; i++) { const char *h = "0123456789abcdef"; sHex[n++] = h[pData[i] >> 4]; sHex[n++] = h[pData[i] & 15]; } sHex[n] = 0; Serial->Log("MR %s", sHex); if(uBytes > 103) { n = 0; for(uint i = 103; i < uBytes && n < 190; i++) { const char *h = "0123456789abcdef"; sHex[n++] = h[pData[i] >> 4]; sHex[n++] = h[pData[i] & 15]; } sHex[n] = 0; Serial->Log("M2 %s", sHex); } } //TEMP
	if(pMessage->uType == MOUSE_REPORT && uBytes >= sizeof(MOUSEREPORT))
	{
		const MOUSEREPORT *pReport = (const MOUSEREPORT *)pData;
		Mouse->HandlePosition(pReport->uX, pReport->uY, pReport->uButtons, -pReport->iWheel);
		PS2->WakeWaiters();
	}
	else if(pMessage->uType == MOUSE_DEVICE_INFO)
	{
		const MOUSEINFOACK Ack = { { PIPE_DATA, 2 * sizeof(uint) + 1, MOUSE_DEVICE_INFO_ACK, 1 }, 0 };
		(void)VMBus::Send(pChannel, &Ack, sizeof(Ack), 1, false);
	}
	else if(pMessage->uType == MOUSE_RESPONSE && uBytes >= sizeof(MOUSERESPONSE)
		&& !((const MOUSERESPONSE *)pData)->bApproved)
	{
		Serial->Log("VMBus: the mouse has another version");
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//cfa8b69e-5b4a-4cc0-b98b-8ba1a1f3f95a
const VMBUSSERVICE gMouseService = { "Mouse",
	{ 0x9E, 0xB6, 0xA8, 0xCF, 0x4A, 0x5B, 0xC0, 0x4C, 0xB9, 0x8B, 0x8B, 0xA1, 0xA1, 0xF3, 0xF9, 0x5A },
	true, MouseOpened, MouseReceived };

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
