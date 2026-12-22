////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _Entry_CPP_
#define _Entry_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    C++ entry of the kernel, called from "Start.asm" after the boot loader has loaded it. Initializes all of the drivers,
    then loads and runs the shell.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/OS.H"
#include "../../../../Common/STDLib.H"
#include "../../../../Common/String.H"

#include "Acpi.h"
#include "BootInfo.h"
#include "BSOD.h"
#include "GDT.H"
#include "IDT.H"
#include "IRQ.H"
#include "ISR.H"
#include "LineEditor.h"
#include "Loader.H"
#include "MemoryManager.h"
#include "Paging.H"
#include "Power.h"
#include "Processor.h"
#include "Scheduler.h"
#include "Smp.h"
#include "Startup.h"
#include "SysCall.H"
#include "System.h"

#include "../Drivers/ATADisks.h"
#include "../Drivers/BiosDisks.h"
#include "../Drivers/CDDrive.h"
#include "../Drivers/Consoles.h"
#include "../Drivers/Keyboard.h"
#include "../Drivers/PS2Controller.h"
#include "../Drivers/SerialPort.h"
#include "../Drivers/Timer.H"

#include "../FileSystems/CDFileSystem.h"
#include "../FileSystems/DiskCache.h"
#include "../FileSystems/FileManager.h"
#include "../FileSystems/SimpleFileSystem.h"

#include "../HyperV/VMBus.h"
#include "../Network/Network.h"
#include "../Desktop/Desktops.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int main(const BOOTINFO *pBootInfo, uint uMagic)
{
	StopInterrupts();

	(void)SerialPorts[1].Initialize(1);
	if(Serial->Initialize(0))
	{
		Serial->Log("%s %s", OS_NAME, OS_VERSION);
	}

	if(Consoles::Initialize())
	{
		//Without the information of the boot loader, there are no processes, and the memory is measured.
		const BOOTINFO *pBoot = (uMagic == BOOTINFO_MAGIC) ? pBootInfo : NULL;

		Console->SetColor(LIGHTBLUE, BLACK);
		printf("%s", OS_NAME);
		Console->SetColor(GREEN, BLACK);
		printf(" %s\n", OS_VERSION);
		Console->SetColor(WHITE, BLACK);
		Console->DrawHRule();

		bool bInitResult = false;
		char sInitMsg[255];
		INITSTATTEXT ist;

		//----------------------------------------------------------------------------------------------
		BeginInitText(&ist, "CPU");
		EndInitText(&ist, CPU->Initialize(BootStatusMsgCallbak) ? BSR_SUCCESS : BSR_HALT);

		//----------------------------------------------------------------------------------------------
		BeginInitText(&ist, "MEMORY");
		if((uintptr_t)&_end > BASE_MEMORY_ADDRESS)
		{
			BSOD("The kernel is too large, it overlaps the memory of MemoryManager.");
		}
		EndInitText(&ist, Mem->Initialize(BootStatusMsgCallbak, pBoot) ? BSR_SUCCESS : BSR_HALT);

		//----------------------------------------------------------------------------------------------
		BeginInitText(&ist, "Global Descriptor Table");
		GDT_Install();
		EndInitText(&ist, BSR_SUCCESS);

		//----------------------------------------------------------------------------------------------
		BeginInitText(&ist, "Interrupt Descriptor Table");
		IDT_Install(BootStatusMsgCallbak);
		EndInitText(&ist, BSR_SUCCESS);

		//----------------------------------------------------------------------------------------------
		BeginInitText(&ist, "Interrupt Service Routines");
		ISR_Install(BootStatusMsgCallbak);
		EndInitText(&ist, BSR_SUCCESS);

		//----------------------------------------------------------------------------------------------
		BeginInitText(&ist, "ACPI");
		EndInitText(&ist, Acpi::Initialize(BootStatusMsgCallbak) ? BSR_SUCCESS : BSR_HALT);

		//----------------------------------------------------------------------------------------------
		BeginInitText(&ist, "SMP");
		EndInitText(&ist, Smp::FindCpus(BootStatusMsgCallbak) ? BSR_SUCCESS : BSR_HALT);


		StartInit("Dropping BIOS interrupts");
		EndInit(Smp::DropBiosInterrupts(), true);

		/*

		StartInit("Paging");
		EndInit(Paging_Install(), true);

		StartInit("IRQ");
		EndInit(IRQ_Install(), true);

		StartInit("CPU");
		EndInit(SysCall_InstallCpu(), true);

		StartInit("Timer");
		EndInit(Timer_Install(), true);

		StartInit("Scheduler");
		EndInit(Scheduler::Initialize(), true);

		StartInit("Consoles");
		EndInit(Consoles::StartSwitching(), true);

		StartInit("Reaper");
		EndInit(StartReaper(), true);

		StartInit("Desktops");
		EndInit(Desktops::Initialize(), true);

		StartInit("Keyboard");
		KBD = (Keyboard *) calloc(sizeof(Keyboard), 1);
		bInitResult = PS2->Initialize();
		Editor = (LineEditor *) calloc(sizeof(LineEditor), 1);
		EndInit(bInitResult, true);

		StartInit("Starting interrupts");
		EndInit(StartInterrupts(), true);

		StartInit("ATA");
		ATA = (ATADisks *) calloc(sizeof(ATADisks), 1);
		EndInit(ATA->Initialize(), false);

		StartInit("RAM Disk");
		BIOSDisks = (BiosDisks *) calloc(sizeof(BiosDisks), 1);

		bInitResult = BIOSDisks->Initialize();
		if(bInitResult)
		{
		    uint count = BIOSDisks->Count();
		    printf(" (%u disk%s)", count, count == 1 ? "" : "s");
	    }
		EndInit(bInitResult, true);

		StartInit("CD");
		EndInit((CD = (CDDrive *) calloc(sizeof(CDDrive), 1)) != NULL, true);

		StartInit("CDFS");
		EndInit((CDFS = (CDFileSystem *) calloc(sizeof(CDFileSystem), 1)) != NULL, true);

		StartInit("File manager");
		EndInit((Files = (FileManager *) calloc(sizeof(FileManager), 1)) != NULL, true);

		StartInit("CDROM");
		if(CD->Initialize())
		{
			printf(" (%c:) ", CD_DISK_LETTER);
		}
		else{
			printf(" (no drive) ");
		}
		EndInit(true, false);

		StartInit("SFS");
		SFS = (SimpleFileSystem *) calloc(sizeof(SimpleFileSystem), 1);
		EndInit(SFS->Initialize(), true);

		StartInit("Boot");
		EndInit(SFS->CreateBootDisk(pBoot), true);

		//StartInit("xxxxxxxxxxx");
		//EndInit(xxxxxxxxxxxx(), true);

		//StartInit("xxxxxxxxxxx");
		//EndInit(xxxxxxxxxxxx(), true);

		//After the boot disk: the start code of the CPUs goes where the boot loader left its information.
		StartInit("CPU");
		const uint uCpus = Smp::Start();
		printf(" (%u) ", uCpus);
		EndInit(uCpus > 0, true);

		StartInit("Power");
		const char *sCacheError = IOCache->Start(); //After the CPUs, so that what they write is cached too.
		if(*sCacheError)
		{
			printf("%s\n", sCacheError);
		}
		EndInit(sCacheError != NULL, true);

		StartInit("VMBus");
		VMBus::Initialize();
		EndInit(true, false);

		StartInit("Network");
		if(Network::Initialize())
		{
			SYSNETINFO Info;
			Network::GetInfo(&Info);
			printf(" (%s) ", Info.sCard);
		}
		else{
			printf(" n/a");
		}

		if(*Network::SettingsError())
		{
			printf(" %s ", Network::SettingsError());
		}
		EndInit(true, false);
		///////////////////////////////////////////////////////////////////////////////////////////////////////////////////
		VisualSpin(250);

		//StartInit("Shell");
		//VisualSpin(2);

		//On the disk that TediOS started from if it has the shell, otherwise on the memory disk, see Documentation/Kernel/Boot.md.
		char sShell[] = "X:\\APPS\\SHELL" APPLICATION_EXTENSION;
		if(SFS->BootDisk() && SFS->BootDisk() != CD_DISK_LETTER)
		{
			sShell[0] = SFS->BootDisk();
		}
		uint uResult = CheckApplication(sShell);
		if(uResult == PROCESS_WRONG_VERSION)
		{
			printf(" The shell was built for another version of the kernel. Rebuild both ");
		}
		EndInit(uResult == PROCESS_EXITED, false);

		if(uResult == PROCESS_EXITED)
		{
			Console->PutCh('\n');
			Console->DrawHRule();
			Console->PutCh('\n');

			while((uResult = RunApplication(sShell, "")) == PROCESS_CRASHED || uResult == PROCESS_KILLED)
			{
				KBD->Pause("Press any key to restart the shell...\n");
				Console->PutCh('\n');
			}

			if(uResult != PROCESS_EXITED)
			{
				BSOD("Failed to load the shell.");
			}
		}

		*/

		Hang();
	}

	{
		MutexGuard Guard(&gStorageLock); //What the write cache has goes to the disks first.
		(void)IOCache->Flush(NULL);
	}
	StopInterrupts();
	Reboot();

	Console->SetColor(WHITE, BLACK);
	Console->Clear();
	printf("It is now safe to shutdown your system...\n");

	Hang();

	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
