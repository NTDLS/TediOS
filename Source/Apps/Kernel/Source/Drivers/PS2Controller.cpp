////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PS2CONTROLLER_CPP_
#define _PS2CONTROLLER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The PS/2 controller (8042): sends commands to the keyboard and the mouse, and gives them what they send to us.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "PS2Controller.h"
#include "Keyboard.h"
#include "Consoles.h"
#include "Mouse.h"

#include "../Core/IRQ.H"
#include "../Core/Loader.H"
#include "../Core/Ports.h"
#include "../Core/Scheduler.h"
#include "../Desktop/Desktops.h"
#include "../HyperV/VMBus.h"
#include "../USB/USB.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


static PS2Controller gPS2;
PS2Controller *PS2 = &gPS2;
KLOCK gInputLock;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


//Has the controller a byte for us? Ports that nobody answers on have all bits set. A PC can lose its controller when USB.cpp starts: the BIOS made it up.
bool PS2Controller::HasData(void)
{
	const byte uStatus = inportb(K_STATUS);
	return uStatus != 0xFF && (uStatus & K_OBUF_FUL);
}

//Waits until the controller accepts a byte. Returns false if it takes too long.
bool PS2Controller::WaitToWrite(void)
{
	for(uint uTry = 0; uTry < 100000; uTry++)
	{
		if(!(inportb(K_STATUS) & K_IBUF_FUL))
		{
			return true;
		}
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


void PS2Controller::WriteCommand(byte uCommand)
{
	if(this->WaitToWrite())
	{
		outportb(K_CMD, uCommand);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


void PS2Controller::WriteData(byte uData)
{
	if(this->WaitToWrite())
	{
		outportb(K_RDWR, uData);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


//Waits until the controller has a byte for us. Returns false if it takes too long.
bool PS2Controller::WaitForData(void)
{
	for(uint uTry = 0; uTry < 100000; uTry++)
	{
		if(this->HasData())
		{
			return true;
		}
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


/*
	Throws away everything that the controller still has for us. It only causes an interrupt for a new byte after the
		previous one has been read, so a single forgotten byte blocks the keyboard and the mouse for good.
*/
void PS2Controller::FlushData(void)
{
	for(uint uByte = 0; uByte < 256 && this->HasData(); uByte++)
	{
		inportb(K_RDWR);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


//Sends a byte to the keyboard and waits until it is accepted. Not if it did not answer the last time, because that takes long.
bool PS2Controller::SendToKeyboard(byte uByte)
{
	if(!this->bKeyboard)
	{
		return false;
	}
	this->WriteData(uByte);

	while(this->WaitForData())
	{
		const bool bFromMouse = (inportb(K_STATUS) & K_AUX_OBUF_FUL) != 0;
		const byte uAnswer = inportb(K_RDWR);
		if(bFromMouse)
		{
			Mouse->HandleByte(uAnswer);
		}
		else if(uAnswer == K_RET_ACK)
		{
			return true;
		}
		else if(uAnswer == K_RET_RESEND)
		{
			return false;
		}
		//Anything else is a key that was pressed just before this.
	}
	this->bKeyboard = false; //Until it sends something.
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


bool PS2Controller::ReadAnswer(byte *pOut)
{
	if(!this->WaitForData())
	{
		return false;
	}
	*pOut = inportb(K_RDWR);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


//Sends a byte to the mouse and waits until it is accepted. Only for Mouse::Initialize(), the keyboard is off then.
bool PS2Controller::SendToMouse(byte uByte)
{
	for(uint uTry = 0; uTry < 3 && this->bController; uTry++)
	{
		this->WriteCommand(KC_CMD_WR_AUX);
		this->WriteData(uByte);

		byte uAnswer;
		if(!this->ReadAnswer(&uAnswer))
		{
			return false;
		}
		if(uAnswer == K_RET_ACK)
		{
			return true;
		}
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

/*
    Handles everything that the controller has for us. On any CPU, also on two at once: the lock lets one after the other do it.

    An interrupt can get lost, and there is no other one until the waiting byte has been read. That would block the
        keyboard and the mouse for good, so this reads all of them, and the timer calls it too.
*/
static WAITQUEUE gInputQueue; //Woken by every byte from the keyboard or mouse.

void PS2Controller::HandleInterrupt(void)
{
	const uint uFlags = KLock_Acquire(&gInputLock);
	uint uByte = 0;
	for(; uByte < 256; uByte++)
	{
		const byte uStatus = inportb(K_STATUS);
		if(uStatus == 0xFF || !(uStatus & K_OBUF_FUL)) //See HasData().
		{
			break;
		}

		const byte uData = inportb(K_RDWR);
		if(uStatus & K_AUX_OBUF_FUL)
		{
			Mouse->HandleByte(uData);
		}
		else{
			this->bKeyboard = true;
			KBD->HandleScanCode(uData);
		}
	}
	const bool bDump = KBD->TakeDump();
	KLock_Release(&gInputLock, uFlags);

	if(uByte > 0)
	{
		Scheduler::WakeAll(&gInputQueue);
	}
	if(bDump)
	{
		Scheduler::DumpThreads(); //For debugging, see the serial log. Without the lock, it takes a while.
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


bool PS2Controller::WaitForInput(bool bMouse, bool bBreak)
{
	uint uSeen = gInputQueue.uGeneration;
	while(!KBD->CanGetKey() && !(bMouse && Consoles::IsFront() && Mouse->HasEvent()))
	{
		if((bBreak && KBD->KillCommand()) || CurrentProcess()->bKilled)
		{
			return false;
		}
		if(Scheduler::CanWait())
		{
			(void)Scheduler::Wait(&gInputQueue, uSeen, WAIT_FOREVER, true); //CTRL+C is checked above.
			uSeen = gInputQueue.uGeneration;
		}
		else{
			PS2->HandleInterrupt(); //Interrupts are off, like on the blue screen.
			USB::Poll();
			VMBus::Poll();
		}
	}
	return true;
}

void PS2Controller::WaitForDesktopInput(void)
{
	uint uSeen = gInputQueue.uGeneration;
	while(!(Desktops::IsFront() && (KBD->HasKey() || Mouse->HasEvent())))
	{
		(void)Scheduler::Wait(&gInputQueue, uSeen, WAIT_FOREVER, false);
		uSeen = gInputQueue.uGeneration;
	}
}

void PS2Controller::WakeWaiters(void)
{
	Scheduler::WakeAll(&gInputQueue);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//For the keyboard (IRQ1) and the mouse (IRQ12).
static void PS2_Handler(struct regs *r)
{
	PS2->HandleInterrupt();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


byte PS2Controller::ReadSettings(void)
{
	byte uSettings = K_CB_SETSYSF;
	this->WriteCommand(KC_CMD_READ);
	this->ReadAnswer(&uSettings);
	return uSettings;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


void PS2Controller::WriteSettings(byte uSettings)
{
	this->WriteCommand(KC_CMD_WRITE);
	this->WriteData(uSettings);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


//The BIOS and boot loader can leave the controller in any state, so do not assume anything.
bool PS2Controller::Initialize(BootStatusMsg bootStatusMsg)
{
	this->bController = (inportb(K_STATUS) != 0xFF);
	if(!this->bController)
	{
		(void)Mouse->Initialize();
		(void)KBD->Initialize();
		return true; //New PCs have none, and USB comes later.
	}

	//Nothing may interfere while changing the settings.
	this->WriteCommand(KC_CMD_DISABLE);
	this->WriteCommand(KC_CMD_DIS_AUX);
	this->FlushData();

	byte uSettings = this->ReadSettings() | K_CB_SCAN;
	uSettings &= ~(K_CB_ENBLIRQ | K_CB_AUXIRQ);
	this->WriteSettings(uSettings | K_CB_DISBLE | K_CB_AUXDISBLE);

	//One after the other, so that their answers do not get mixed up.
	this->WriteCommand(KC_CMD_ENB_AUX);
	const bool bMouse = Mouse->Initialize();
	this->WriteCommand(KC_CMD_DIS_AUX);
	this->FlushData();

	this->WriteCommand(KC_CMD_ENABLE);
	this->bKeyboard = true;
	(void)KBD->Initialize();

	uSettings = (uSettings | K_CB_ENBLIRQ) & ~K_CB_DISBLE;
	if(bMouse)
	{
		uSettings = (uSettings | K_CB_AUXIRQ) & ~K_CB_AUXDISBLE;
	}
	else
	{
		uSettings |= K_CB_AUXDISBLE; //Nothing would ever read its data.
	}
	this->WriteSettings(uSettings);

	IRQ_Install_Handler(1, "Keyboard", PS2_Handler, false);
	IRQ_Install_Handler(12, "Mouse", PS2_Handler, false);
	this->FlushData();

	return this->bKeyboard;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
