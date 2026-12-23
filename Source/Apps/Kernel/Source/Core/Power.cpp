////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _POWER_CPP_
#define _POWER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The thread that shuts down, see Power.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/sprintf.H"

#include "Acpi.h"
#include "Efi.h"
#include "Loader.H"
#include "Power.h"
#include "Scheduler.h"
#include "Smp.h"
#include "System.h"

#include "../Desktop/Desktops.h"
#include "../Drivers/ATADisks.h"
#include "../Drivers/Consoles.h"
#include "../Drivers/SerialPort.h"
#include "../Drivers/TextScreen.h"
#include "../Drivers/Timer.H"
#include "../FileSystems/DiskCache.h"
#include "../FileSystems/FileManager.h"
#include "../USB/USB.h"
#include "../HyperV/SyntheticVideo.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define POWER_STACK_SIZE	8192
#define BUTTON_TIME			200		//Milliseconds between two looks at the power button.
#define CLOSE_TIME			15000	//That the windows get to close, someone may have to answer a question.
#define KILL_TIME			3000	//That the processes get to exit after that.

static WAITQUEUE gPowerQueue;
static volatile bool gRequested;
static volatile bool gRestart;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Waits until bRunning() is false. Returns false if that took too long.
static bool WaitWhile(bool (*bRunning)(void), uint uTime)
{
	const uint uStart = GetTickCount();
	while(bRunning())
	{
		if(GetTickCount() - uStart > uTime)
		{
			return false;
		}
		(void)Scheduler::Sleep(50, false);
	}
	return true;
}

static void ShutDownNow(void)
{
	Serial->Log("%s: closing the processes", gRestart ? "Restart" : "Shutdown");
	Desktops::AskToClose();
	if(!WaitWhile(Desktops::HasProcessWindows, CLOSE_TIME))
	{
		Serial->Log("Some windows did not close");
	}
	KillAllProcesses();
	if(!WaitWhile(AreProcessesRunning, KILL_TIME))
	{
		Serial->Log("Some processes did not exit");
	}

	Scheduler::Lock(&gStorageLock); //Nothing is being written now, and nothing will be.
	if(!IOCache->Flush(NULL))
	{
		Serial->Log("Some of what the write cache had could not be written to the disks");
	}
	ATA->Finish(!gRestart);
	USB::Stop();
	Serial->Log("%s", gRestart ? "Restarting" : "Turning off");
	if(gRestart)
	{
		Reboot();
	}
	else{
		Serial->Flush();
		Acpi::PowerOff();
		if(Efi::Info())
		{
			Serial->Log("ACPI can not turn this system off, the firmware may");
			Serial->Flush();
			StopInterrupts();
			Smp::StopOthers();
			Efi::Reset(true);
		}
	}

	Serial->Log("That is not possible on this system");
	Consoles::RequestSwitch(0);
	(void)Scheduler::Sleep(500, false);
	TextScreen::StopDrawing(); //Its thread does not run anymore after this.
	Console->Clear();
	printf("It is now safe to turn off your system.\n");
	SyntheticVideo::ShowAll();
	StopInterrupts();
	Hang();
}

static void PowerThread(void *pArgument)
{
	//It keeps the kernel lock, which the registers of ACPI need. It only runs for a moment, and gives it back while it waits.
	const bool bButton = Acpi::StartPowerButton();
	uint uSeen = gPowerQueue.uGeneration;
	while(!gRequested)
	{
		if(bButton && Acpi::PowerButtonPressed())
		{
			Serial->Log("The power button was pressed");
			break;
		}
		(void)Scheduler::Wait(&gPowerQueue, uSeen, bButton ? BUTTON_TIME : WAIT_FOREVER, false);
		uSeen = gPowerQueue.uGeneration;
	}
	ShutDownNow();
}

bool Power::Initialize(void)
{
	return Scheduler::CreateThread("Power", PowerThread, NULL, POWER_STACK_SIZE) != NULL;
}

void Power::ShutDown(bool bRestart)
{
	if(!gRequested)
	{
		gRestart = bRestart;
		gRequested = true;
		Scheduler::WakeAll(&gPowerQueue);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
