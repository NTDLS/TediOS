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

		INITSTATTEXT IST;

		Console->SetColor(BLUE, BLACK);
		printf("%s", OS_NAME);
		Console->SetColor(GREEN, BLACK);
		printf(" %s\n", OS_VERSION);
		Console->SetColor(WHITE, BLACK);
		Console->DrawHRule();

		BeginInitText(&IST, "CPU");
		EndInitText(&IST, CPU->Initialize(), true);

		BeginInitText(&IST, "Memory");
		EndInitText(&IST, Mem->Initialize(pBoot), true);

		BeginInitText(&IST, "Systems");
		CriticalInit("GDT", GDT_Install());
		CriticalInit("IDT", IDT_Install());
		CriticalInit("ISR", ISR_Install());
		Acpi::Initialize(); //Before paging, which does not map the ACPI tables.
		Smp::FindCpus();
		Smp::DropBiosInterrupts(); //Also before paging, and after the IDT.
		CriticalInit("Paging", Paging_Install()); //After the ISRs, so that mistakes are reported.
		CriticalInit("IRQ", IRQ_Install());
		SysCall_InstallCpu();
		CriticalInit("Timer", Timer_Install());
		CriticalInit("Scheduler", Scheduler::Initialize());
		CriticalInit("Consoles", Consoles::StartSwitching());
		CriticalInit("Reaper", StartReaper());
		CriticalInit("Desktops", Desktops::Initialize());

		KBD = (Keyboard *) calloc(sizeof(Keyboard), 1);
		CriticalInit("Keyboard", PS2->Initialize()); //Also the mouse, but that is optional.
		Editor = (LineEditor *) calloc(sizeof(LineEditor), 1);
		EndInitText(&IST, true, true);

		StartInterrupts();

		ATA = (ATADisks *) calloc(sizeof(ATADisks), 1);
		BeginInitText(&IST, "ATA");
		EndInitText(&IST, ATA->Initialize(), false);

		BIOSDisks = (BiosDisks *) calloc(sizeof(BiosDisks), 1);
		BeginInitText(&IST, "BIOS");
		EndInitText(&IST, BIOSDisks->Initialize(), false);

		CD = (CDDrive *) calloc(sizeof(CDDrive), 1);
		CDFS = (CDFileSystem *) calloc(sizeof(CDFileSystem), 1);
		Files = (FileManager *) calloc(sizeof(FileManager), 1);
		BeginInitText(&IST, "CD");
		if(CD->Initialize())
		{
			printf("         (%c:)\n", CD_DISK_LETTER);
		}
		else{
			printf("         (no drive)\n");
		}
		EndInitText(&IST, true, false); //It is optional.

		SFS = (SimpleFileSystem *) calloc(sizeof(SimpleFileSystem), 1);
		BeginInitText(&IST, "SFS");
		EndInitText(&IST, SFS->Initialize(), false);

		BeginInitText(&IST, "Boot");
		EndInitText(&IST, SFS->CreateBootDisk(pBoot), true);

		//After the boot disk: the start code of the CPUs goes where the boot loader left its information.
		BeginInitText(&IST, "CPUs");
		const uint uCpus = Smp::Start();
		printf("         (%u running)\n", uCpus);
		EndInitText(&IST, true, false);
		CriticalInit("Power", Power::Initialize());
		const char *sCacheError = IOCache->Start(); //After the CPUs, so that what they write is cached too.
		if(*sCacheError)
		{
			printf("%s\n", sCacheError);
		}
		(void)VMBus::Initialize(); //Only in a virtual machine of Hyper-V.
		BeginInitText(&IST, "Network");
		if(Network::Initialize())
		{
			SYSNETINFO Info;
			Network::GetInfo(&Info);
			printf("         (%s)\n", Info.sCard);
		}
		else{
			printf("         (no card)\n");
		}
		EndInitText(&IST, true, false); //It is optional.
		if(*Network::SettingsError())
		{
			printf("%s\n", Network::SettingsError());
		}

		///////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//WARNING: This test OVERWRITES the first ATA disk from sector 64 onward at every boot.
//	Define ATA_DESTRUCTIVE_TEST to enable it.
#ifdef ATA_DESTRUCTIVE_TEST
        int iSectors = 1;

		unsigned char *sWriteText = (unsigned char *) calloc(sizeof(char), (SECTOR_SIZE * iSectors) + 1);
		unsigned char *sReadText = (unsigned char *) calloc(sizeof(char), (SECTOR_SIZE * iSectors) + 1);

		for(int iSector = 64; iSector < 1024 * 100; iSector += iSectors)
		{
    		memset(sWriteText, (char)(iSector & 255), (SECTOR_SIZE * iSectors));
            sWriteText[(SECTOR_SIZE * iSectors)] = '\0';

            if(!ATA->WriteSectors(0, 0, iSector, iSectors, sWriteText))
			{
    			printf("Write failed\n");
		  	}

    		memset(sReadText, 0, (SECTOR_SIZE * iSectors));
			if(ATA->ReadSectors(0, 0, iSector, iSectors, sReadText))
			{
                sReadText[(SECTOR_SIZE * iSectors)] = '\0';
                if(strcmp((char *)sReadText, (char *)sWriteText) != 0)
                {
                    for(int i = 0; i < (SECTOR_SIZE * iSectors); i++)
                    {
                        if(sReadText[i] != sWriteText[i])
                        {
                            printf("%d: %d vs %d\n", i, sReadText[i], sWriteText[i]);
                        }
                    }

    				printf("Read %d is wrong: [%d] vs [%d]\n",
                        iSector, strlen((char *)sReadText), strlen((char *)sWriteText));

        			KBD->Pause();
                }
			}
			else {
				printf("Read failed: [%s]\n", sReadText);
    			KBD->Pause();
            }

			//printf("%d: [%s]\n", iSector, sReadText);
			//KBD->Pause();
		}

#endif //ATA_DESTRUCTIVE_TEST


		///////////////////////////////////////////////////////////////////////////////////////////////////////////////////

		BeginInitText(&IST, "Shell");
		VisualSpin(2);

		if((uintptr_t)&_end > BASE_MEMORY_ADDRESS)
		{
			BSOD("The kernel is too large, it overlaps the memory of MemoryManager.");
		}

		const char *sShell = "X:\\APPS\\SHELL" APPLICATION_EXTENSION; //On the boot disk, see Documentation/Kernel/Boot.md.
		uint uResult = CheckApplication(sShell);
		if(uResult == PROCESS_WRONG_VERSION)
		{
			printf("\nThe shell was built for another version of the kernel. Rebuild both.\n");
		}

		if(EndInitText(&IST, uResult == PROCESS_EXITED, true))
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
