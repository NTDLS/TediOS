////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MOUSE_CPP_
#define _MOUSE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Mouse driver. Translates what the mouse sends to events with a position. "PS2Controller.cpp" handles the interrupt.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "Mouse.h"
#include "Consoles.h"
#include "GraphicsScreen.h"
#include "Keyboard.h"
#include "PS2Controller.h"
#include "SerialPort.h"
#include "Timer.H"

#include "../Core/DriverLoader.h"
#include "../Core/Loader.H"
#include "../Core/Processor.h"
#include "../Core/System.h"
#include "../HyperV/VMBus.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


//Commands:
#define MOUSE_CMD_SET_RESOLUTION	0xE8
#define MOUSE_CMD_GET_ID			0xF2
#define MOUSE_CMD_SET_SAMPLE_RATE	0xF3
#define MOUSE_CMD_ENABLE			0xF4
#define MOUSE_CMD_SET_DEFAULTS		0xF6

#define MOUSE_ID_WHEEL				3

//The first byte of a packet. The lowest 3 bits are the buttons, the same as MOUSEBUTTON_*.
#define PACKET_BUTTONS				0x07
#define PACKET_ALWAYS_SET			0x08
#define PACKET_X_NEGATIVE			0x10
#define PACKET_Y_NEGATIVE			0x20
#define PACKET_OVERFLOW				0xC0

//For a mouse that only sends positions, see Push().
#define PUSH_EDGE					20	//One part of so many of the screen is the edge.
#define PUSH_SPEED					600	//Steps for each second.
#define PUSH_MAX_TIME				100	//Milliseconds, so that a game that was busy does not turn far at once.
#define PUSH_OUTSIDE_TIME			100	//Milliseconds without a position.

#define PACKET_MAX_TIME				100 //Milliseconds. The bytes of a packet follow each other much faster than this.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


static class Mouse gMouse;
class Mouse *Mouse = &gMouse;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


bool Mouse::SetSampleRate(byte uRate)
{
	return PS2->SendToMouse(MOUSE_CMD_SET_SAMPLE_RATE) && PS2->SendToMouse(uRate);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


//Called by PS2Controller. Interrupts must be disabled.
bool Mouse::Initialize(void)
{
	memset(this, 0, sizeof(*this));

	if(!PS2->SendToMouse(MOUSE_CMD_SET_DEFAULTS))
	{
		Serial->Log("There is no PS/2 mouse");
		return false;
	}

	//A mouse with a wheel only tells about it after these sample rates, so that old software is not confused by it.
	byte uID = 0;
	if(this->SetSampleRate(200) && this->SetSampleRate(100) && this->SetSampleRate(80) && PS2->SendToMouse(MOUSE_CMD_GET_ID))
	{
		PS2->ReadAnswer(&uID);
	}
	this->uPacketSize = (uID == MOUSE_ID_WHEEL) ? 4 : 3;

	this->bReverseY = CPU->IsHyperV();
	this->SetSampleRate(100);
	if(PS2->SendToMouse(MOUSE_CMD_SET_RESOLUTION))
	{
		PS2->SendToMouse(3); //The highest one, 8 steps per millimeter.
	}

	this->bPresent = PS2->SendToMouse(MOUSE_CMD_ENABLE);
	Serial->Log("Mouse: %s%s", !this->bPresent ? "failed to start" : (this->uPacketSize == 4) ? "with a wheel" : "without a wheel",
		this->bReverseY ? ", up and down reversed for Hyper-V" : "");
	return this->bPresent;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


void Mouse::Start(uint uWidth, uint uHeight)
{
	const uint uFlags = KLock_Acquire(&gInputLock);
	this->iWidth = uWidth;
	this->iHeight = uHeight;
	this->iX = uWidth / 2;
	this->iY = uHeight / 2;
	this->uEvents = 0;
	Graphics->MovePointer(this->iX, this->iY);
	this->bActive = true;
	KLock_Release(&gInputLock, uFlags);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


void Mouse::Stop(void)
{
	const uint uFlags = KLock_Acquire(&gInputLock);
	this->uCaptor = 0;
	this->bActive = false;
	this->uEvents = 0;
	KLock_Release(&gInputLock, uFlags);
	this->SetPositionsWanted(true);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


bool Mouse::GetEvent(MOUSEEVENT *pOut)
{
	MOUSEEVENT Event; //The memory of a process must not be used with a KLOCK.
	if(!Consoles::IsFront() || !this->TakeEvent(&Event))
	{
		return false;
	}
	memcpy(pOut, &Event, sizeof(MOUSEEVENT));
	return true;
}

bool Mouse::TakeEvent(MOUSEEVENT *pOut)
{
	bool bResult = false;

	const uint uFlags = KLock_Acquire(&gInputLock); //The next event could arrive in the middle of this.
	if(this->uEvents > 0)
	{
		memcpy(pOut, &this->Events[0], sizeof(MOUSEEVENT));
		this->uEvents--;
		for(uint uEvent = 0; uEvent < this->uEvents; uEvent++)
		{
			memcpy(&this->Events[uEvent], &this->Events[uEvent + 1], sizeof(MOUSEEVENT));
		}
		bResult = true;
	}
	KLock_Release(&gInputLock, uFlags);

	return bResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


//Of a driver, zeros if there is none. Written once, while the kernel starts.
static MOUSEHOST gHost;

void Mouse::FindHost(BootStatusMsg bootStatusMsg)
{
	MOUSEHOST Host;
	DRIVERSTART Start;
	memset(&Host, 0, sizeof(Host));
	memset(&Start, 0, sizeof(Start));
	Start.pMouse = &Host;
	if(DriverLoader::Start(DRIVERKIND_MOUSE, &Start))
	{
		const uint uFlags = KLock_Acquire(&gInputLock);
		memcpy(&gHost, &Host, sizeof(gHost));
		KLock_Release(&gInputLock, uFlags);
		bootStatusMsg(BMS_VERBOSE, "The mouse follows the pointer of the host.");
	}
}

//Whether the virtual machine sends positions, if it can. Not with gInputLock.
void Mouse::SetPositionsWanted(bool bWanted)
{
	VMBus::SetWanted(&gMouseService, bWanted);
	if(gHost.SetWanted)
	{
		gHost.SetWanted(bWanted);
	}
}

bool Mouse::Capture(bool bCapture)
{
	const uint uProcessId = CurrentProcessId();
	if(!bCapture)
	{
		if(this->uCaptor == uProcessId)
		{
			this->EndCapture();
		}
		return true;
	}
	if(!this->bPresent || !this->bActive || !KBD->IsMine())
	{
		return false;
	}
	if(this->uCaptor != uProcessId)
	{
		this->EndCapture();
		this->bPointerBefore = Graphics->IsPointerShown();
		Graphics->ShowPointer(false);
		const uint uFlags = KLock_Acquire(&gInputLock);
		this->iMotionX = 0;
		this->iMotionY = 0;
		this->iPushX = 0;
		this->iPushY = 0;
		this->uCaptor = uProcessId;
		KLock_Release(&gInputLock, uFlags);
		if(this->HasPS2())
		{
			this->SetPositionsWanted(false); //The PS/2 mouse sends movements then.
		}
	}
	return true;
}

void Mouse::EndCapture(void)
{
	if(this->uCaptor)
	{
		this->uCaptor = 0;
		this->SetPositionsWanted(true);
		Graphics->ShowPointer(this->bPointerBefore);
	}
}

bool Mouse::GetMotion(MOUSEMOTION *pOut)
{
	MOUSEMOTION Motion;
	memset(&Motion, 0, sizeof(Motion));
	const uint uFlags = KLock_Acquire(&gInputLock);
	const bool bResult = this->uCaptor && this->uCaptor == CurrentProcessId();
	if(bResult)
	{
		this->Push();
		Motion.iX = this->iMotionX;
		Motion.iY = this->iMotionY;
		this->iMotionX = 0;
		this->iMotionY = 0;
	}
	KLock_Release(&gInputLock, uFlags);
	memcpy(pOut, &Motion, sizeof(Motion));
	return bResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Mouse::HandleByte(byte uByte)
{
	if(!this->uPacketSize)
	{
		return; //There is no PS/2 mouse, but maybe one on USB.
	}

	//Find the start of the packet again if a byte got lost, otherwise everything after it would be wrong too.
	if(this->uPacketBytes > 0 && GetTickCount() - this->uLastByteTick > PACKET_MAX_TIME)
	{
		this->uPacketBytes = 0;
	}
	this->uLastByteTick = GetTickCount();
	if(this->uPacketBytes == 0 && !(uByte & PACKET_ALWAYS_SET))
	{
		return;
	}

	this->uPacket[this->uPacketBytes++] = uByte;
	if(this->uPacketBytes == this->uPacketSize)
	{
		this->uPacketBytes = 0;
		this->HandlePacket();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


static int Limit(int iValue, int iMax)
{
	return (iValue < 0) ? 0 : (iValue > iMax) ? iMax : iValue;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


//With gInputLock.
void Mouse::HandlePacket(void)
{
	const byte uFlags = this->uPacket[0];
	int iMoveX = 0;
	int iMoveY = 0;
	if(!(uFlags & PACKET_OVERFLOW)) //The movement is not valid then.
	{
		iMoveX = this->uPacket[1] - ((uFlags & PACKET_X_NEGATIVE) ? 256 : 0);
		iMoveY = this->uPacket[2] - ((uFlags & PACKET_Y_NEGATIVE) ? 256 : 0);
		iMoveY = this->bReverseY ? iMoveY : -iMoveY; //Up is positive for the mouse, but down for the screen.
	}
	const int iWheel = (this->uPacketSize == 4) ? (signed char)this->uPacket[3] : 0;
	if(!this->MoveToHost(uFlags & PACKET_BUTTONS, iWheel))
	{
		this->Move(iMoveX, iMoveY, uFlags & PACKET_BUTTONS, iWheel);
	}
}

void Mouse::FollowHost(void)
{
	(void)this->MoveToHost(this->uButtons, 0);
}

//Moves the pointer to where the host has it, like VirtualBox. Returns false if it does not say so, or a process has captured the mouse. With gInputLock.
bool Mouse::MoveToHost(byte uButtons, int iWheel)
{
	uint uX = 0;
	uint uY = 0;
	if(this->uCaptor || !gHost.GetPosition || !gHost.GetPosition(&uX, &uY))
	{
		return false;
	}
	//When the mouse is captured, a USB tablet can take over, and MoveByPosition() goes on from here.
	this->iLastX = this->ScreenX(uX);
	this->iLastY = this->ScreenY(uY);
	this->uLastPosition = GetTickCount();
	this->Update(this->iLastX, this->iLastY, uButtons, iWheel);
	return true;
}

//With gInputLock.
void Mouse::Move(int iMoveX, int iMoveY, byte uButtons, int iWheel)
{
	if(this->uCaptor)
	{
		this->iMotionX += iMoveX;
		this->iMotionY += iMoveY;
		iMoveX = 0;
		iMoveY = 0;
	}
	this->Update(this->iX + iMoveX, this->iY + iMoveY, uButtons, iWheel);
}

void Mouse::HandleMovement(int iMoveX, int iMoveY, byte uButtons, int iWheel)
{
	const uint uFlags = KLock_Acquire(&gInputLock);
	this->Move(iMoveX, iMoveY, uButtons & PACKET_BUTTONS, iWheel);
	KLock_Release(&gInputLock, uFlags);
}

static int Distance(int iFrom, int iTo)
{
	return (iFrom < iTo) ? iTo - iFrom : iFrom - iTo;
}

//Whether a mouse that only sends positions goes over an edge: it is close to it, or fast enough to be over it by now. It stays that way
//	until it moves back.
static int PushOf(int iOld, int iNew, int iSize, int iBefore)
{
	const int iMove = iNew - iOld;
	const int iNext = iNew + iMove;
	const int iEdge = iSize / PUSH_EDGE;
	if(iMove > 0 && iNext >= iSize - iEdge)
	{
		return 1;
	}
	if(iMove < 0 && iNext < iEdge)
	{
		return -1;
	}
	const bool bKeep = iMove == 0 && ((iBefore > 0 && iNew >= iSize - iEdge) || (iBefore < 0 && iNew < iEdge));
	return bKeep ? iBefore : 0;
}

//The movement for a process that has captured the mouse, from the difference between two positions. With gInputLock.
void Mouse::MoveByPosition(int iNewX, int iNewY)
{
	const int iMoveX = iNewX - this->iLastX;
	const int iMoveY = iNewY - this->iLastY;
	const bool bWasOutside = (this->iPushX || this->iPushY) && GetTickCount() - this->uLastPosition > PUSH_OUTSIDE_TIME;
	const bool bFar = Distance(iNewX, this->iLastX) > this->iWidth / PUSH_EDGE || Distance(iNewY, this->iLastY) > this->iHeight / PUSH_EDGE;
	if(bWasOutside && bFar)
	{
		//It left the window of the virtual machine, and came back in another place.
		this->iPushX = 0;
		this->iPushY = 0;
		return;
	}
	this->iMotionX += iMoveX;
	this->iMotionY += iMoveY;
	if(!this->iPushX && !this->iPushY)
	{
		this->uLastPush = GetTickCount();
		this->uPushRest = 0;
	}
	this->iPushX = PushOf(this->iLastX, iNewX, this->iWidth, this->iPushX);
	this->iPushY = PushOf(this->iLastY, iNewY, this->iHeight, this->iPushY);
}

//Over the edge there are no positions any more, so the movement goes on by itself, at the same speed. With gInputLock.
void Mouse::Push(void)
{
	if(!this->iPushX && !this->iPushY)
	{
		return;
	}
	const uint uNow = GetTickCount();
	const uint uTime = uNow - this->uLastPush;
	const uint uSteps = ((uTime < PUSH_MAX_TIME) ? uTime : PUSH_MAX_TIME) * PUSH_SPEED + this->uPushRest;
	this->uLastPush = uNow;
	this->uPushRest = uSteps % 1000;
	this->iMotionX += this->iPushX * (int)(uSteps / 1000);
	this->iMotionY += this->iPushY * (int)(uSteps / 1000);
}

void Mouse::HandlePosition(uint uX, uint uY, byte uButtons, int iWheel, bool bOnly)
{
	const uint uFlags = KLock_Acquire(&gInputLock);
	this->bPresent = true;
	const int iNewX = this->ScreenX(uX);
	const int iNewY = this->ScreenY(uY);
	const bool bMove = !this->uCaptor; //While it is captured, the last positions can still arrive.
	if(!bMove && bOnly)
	{
		this->MoveByPosition(iNewX, iNewY);
	}
	if(bOnly)
	{
		this->iLastX = iNewX;
		this->iLastY = iNewY;
		this->uLastPosition = GetTickCount();
	}
	this->Update(bMove ? iNewX : this->iX, bMove ? iNewY : this->iY, uButtons & PACKET_BUTTONS, iWheel);
	KLock_Release(&gInputLock, uFlags);
}

bool Mouse::Arrived(void)
{
	const uint uFlags = KLock_Acquire(&gInputLock);
	const bool bFirst = !this->bPresent;
	this->bPresent = true;
	KLock_Release(&gInputLock, uFlags);
	return bFirst;
}

//Moves the pointer, and remembers what happened for the process. With gInputLock.
void Mouse::Update(int iNewX, int iNewY, ushort uNewButtons, int iWheel)
{
	const ushort uChanged = uNewButtons ^ this->uButtons;
	this->uButtons = uNewButtons;
	if(!this->bActive)
	{
		return;
	}
	iNewX = Limit(iNewX, this->iWidth - 1);
	iNewY = Limit(iNewY, this->iHeight - 1);

	const bool bMoved = iNewX != this->iX || iNewY != this->iY;
	if(bMoved)
	{
		this->iX = iNewX;
		this->iY = iNewY;
		Graphics->MovePointer(iNewX, iNewY);
	}
	if(bMoved || uChanged || iWheel)
	{
		this->AddEvent(iWheel, uChanged);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


void Mouse::AddEvent(int iWheel, ushort uChanged)
{
	MOUSEEVENT *pEvent = (this->uEvents > 0) ? &this->Events[this->uEvents - 1] : NULL;

	//Movements in a row become one event, otherwise they would push the clicks out while the process is busy.
	if(!pEvent || pEvent->uChanged || uChanged)
	{
		if(this->uEvents == MOUSE_MAX_EVENTS)
		{
			//Forget the oldest one.
			this->uEvents--;
			for(uint uEvent = 0; uEvent < this->uEvents; uEvent++)
			{
				memcpy(&this->Events[uEvent], &this->Events[uEvent + 1], sizeof(MOUSEEVENT));
			}
		}
		pEvent = &this->Events[this->uEvents++];
		pEvent->iWheel = 0;
	}

	pEvent->iX = this->iX;
	pEvent->iY = this->iY;
	pEvent->iWheel += iWheel;
	pEvent->uButtons = this->uButtons;
	pEvent->uChanged = uChanged;
	pEvent->uModifiers = KBD->Modifiers();
	pEvent->uReserved = 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
