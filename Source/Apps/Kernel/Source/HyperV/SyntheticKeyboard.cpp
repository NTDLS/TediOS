////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SYNTHETICKEYBOARD_CPP_
#define _SYNTHETICKEYBOARD_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The keyboard of Hyper-V. A generation 2 machine has no other one, it has no PS/2 controller. It sends the scan codes of a PS/2 keyboard,
        so Keyboard does the rest. Text that Hyper-V types itself, like "Type clipboard text", can come as characters instead.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "VMBus.h"

#include "../Core/Scheduler.h"
#include "../Drivers/Keyboard.h"
#include "../Drivers/PS2Controller.h"
#include "../Drivers/SerialPort.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define KEYBOARD_REQUEST		1		//Asks for a version.
#define KEYBOARD_RESPONSE		2
#define KEYBOARD_EVENT			3

#define KEYBOARD_VERSION		0x10000	//1.0
#define KEYBOARD_ACCEPTED		1		//KEYBOARDRESPONSE.uStatus.

//KEYBOARDEVENT.uFlags.
#define EVENT_CHARACTER			1		//uCode is a character, not a scan code.
#define EVENT_RELEASED			2
#define EVENT_EXTENDED			4		//With SCAN_EXTENDED before it.
#define EVENT_PAUSE				8		//With SCAN_PAUSE before it, only the Pause key.

typedef struct _tag_Keyboard_Request {
	uint uType;
	uint uVersion;
} KEYBOARDREQUEST;

typedef struct _tag_Keyboard_Response {
	uint uType;
	uint uStatus;
} KEYBOARDRESPONSE;

typedef struct _tag_Keyboard_Event {
	uint uType;
	ushort uCode;
	ushort uReserved;
	uint uFlags;
} KEYBOARDEVENT;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void KeyboardOpened(struct _tag_Vmbus_Channel *pChannel)
{
	const KEYBOARDREQUEST Request = { KEYBOARD_REQUEST, KEYBOARD_VERSION };
	(void)VMBus::Send(pChannel, &Request, sizeof(Request), 1, true);
}

//Gives a key to Keyboard, as the bytes that a PS/2 keyboard would send for it.
static void HandleEvent(const KEYBOARDEVENT *pEvent)
{
	const uint uFlags = KLock_Acquire(&gInputLock);
	if(pEvent->uFlags & EVENT_CHARACTER)
	{
		if(!(pEvent->uFlags & EVENT_RELEASED) && pEvent->uCode < 128)
		{
			KBD->HandleCharacter((uchar)pEvent->uCode);
		}
	}
	else if(!(pEvent->uFlags & EVENT_PAUSE)) //Nothing uses that one.
	{
		if(pEvent->uFlags & EVENT_EXTENDED)
		{
			KBD->HandleScanCode(SCAN_EXTENDED);
		}
		KBD->HandleScanCode((byte)((pEvent->uCode & ~SCAN_RELEASED) | ((pEvent->uFlags & EVENT_RELEASED) ? SCAN_RELEASED : 0)));
	}
	const bool bDump = KBD->TakeDump();
	KLock_Release(&gInputLock, uFlags);

	PS2Controller::WakeWaiters();
	if(bDump)
	{
		Scheduler::DumpThreads(); //Without the lock, it takes a while.
	}
}

static void KeyboardReceived(struct _tag_Vmbus_Channel *pChannel, byte *pData, uint uBytes, ui64 uId)
{
	const uint uType = (uBytes >= sizeof(uint)) ? *(const uint *)pData : 0;
	if(uType == KEYBOARD_EVENT && uBytes >= sizeof(KEYBOARDEVENT))
	{
		HandleEvent((const KEYBOARDEVENT *)pData);
	}
	else if(uType == KEYBOARD_RESPONSE && uBytes >= sizeof(KEYBOARDRESPONSE)
		&& !(((const KEYBOARDRESPONSE *)pData)->uStatus & KEYBOARD_ACCEPTED))
	{
		Serial->Log("VMBus: the keyboard has another version");
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//f912ad6d-2b17-48ea-bd65-f927a61c7684
const VMBUSSERVICE gKeyboardService = { "Keyboard",
	{ 0x6D, 0xAD, 0x12, 0xF9, 0x17, 0x2B, 0xEA, 0x48, 0xBD, 0x65, 0xF9, 0x27, 0xA6, 0x1C, 0x76, 0x84 },
	true, KeyboardOpened, KeyboardReceived, NULL, 0 };

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
