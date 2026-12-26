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
#include "DriverLoader.h"
#include "Efi.h"
#include "GDT.H"
#include "IDT.H"
#include "IRQ.H"
#include "ISR.H"
#include "LineEditor.h"
#include "Loader.H"
#include "MemoryManager.h"
#include "Paging.H"
#include "Power.h"
#include "IoApic.h"
#include "Processor.h"
#include "Scheduler.h"
#include "Smp.h"
#include "Startup.h"
#include "SysCall.H"
#include "System.h"

#include "../Drivers/AHCI.h"
#include "../Drivers/NVMe.h"
#include "../Drivers/ATADisks.h"
#include "../Drivers/BiosDisks.h"
#include "../Drivers/CDDrive.h"
#include "../Drivers/Consoles.h"
#include "../Drivers/Keyboard.h"
#include "../Drivers/PCI.h"
#include "../Drivers/PS2Controller.h"
#include "../Drivers/SerialPort.h"
#include "../Drivers/TextScreen.h"
#include "../Drivers/Timer.H"

#include "../FileSystems/CDFileSystem.h"
#include "../FileSystems/DiskCache.h"
#include "../FileSystems/FileManager.h"
#include "../FileSystems/SimpleFileSystem.h"

#include "../HyperV/SyntheticDisks.h"
#include "../HyperV/VMBus.h"
#include "../Network/Network.h"
#include "../Desktop/Desktops.h"
#include "../Sound/SoundCard.h"
#include "../USB/USB.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int main(const BOOTINFO *pBootInfo, uint uMagic)
{
	StopInterrupts();
	Efi::Initialize((uMagic == BOOTINFO_MAGIC) ? pBootInfo : NULL);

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
		BeginInitText(&ist, "Global Descriptor Table (GDT)");
		GDT_Install();
		EndInitText(&ist, BSR_SUCCESS);

		//----------------------------------------------------------------------------------------------
		BeginInitText(&ist, "Interrupt Descriptor Table (IDT)");
		IDT_Install(BootStatusMsgCallbak);
		EndInitText(&ist, BSR_SUCCESS);

		//----------------------------------------------------------------------------------------------
		BeginInitText(&ist, "Interrupt Service Routines (ISR)");
		ISR_Install(BootStatusMsgCallbak);
		EndInitText(&ist, BSR_SUCCESS);

		//----------------------------------------------------------------------------------------------
		BeginInitText(&ist, "Advanced Configuration and Power Interface (ACPI)");
		EndInitText(&ist, Acpi::Initialize(BootStatusMsgCallbak) ? BSR_SUCCESS : BSR_HALT);

		//----------------------------------------------------------------------------------------------
		BeginInitText(&ist, "Symmetric Multi-Processing (SMP)");
		EndInitText(&ist, Smp::FindCpus(BootStatusMsgCallbak) ? BSR_SUCCESS : BSR_HALT);

		//----------------------------------------------------------------------------------------------
		//Only reads and displays them: the PIC does the work until "I/O APIC routing". Also before paging, which does not map the tables.
		BeginInitText(&ist, "I/O APIC");
		EndInitText(&ist, IoApic::Initialize(BootStatusMsgCallbak) ? BSR_SUCCESS : BSR_FAIL);

		//----------------------------------------------------------------------------------------------
		BeginInitText(&ist, "Dropping BIOS interrupts");
		EndInitText(&ist, Smp::DropBiosInterrupts(BootStatusMsgCallbak) ? BSR_SUCCESS : BSR_HALT);

		//----------------------------------------------------------------------------------------------
		BeginInitText(&ist, "Kernel memory paging");
		EndInitText(&ist, Paging_Install(BootStatusMsgCallbak) ? BSR_SUCCESS : BSR_HALT);

		//----------------------------------------------------------------------------------------------
		BeginInitText(&ist, "Interrupt Request (IRQ)");
		EndInitText(&ist, IRQ_Install(BootStatusMsgCallbak) ? BSR_SUCCESS : BSR_HALT);

		//----------------------------------------------------------------------------------------------
		BeginInitText(&ist, "CPU system calls (syscall/sysret)");
		EndInitText(&ist, SysCall_InstallCpu() ? BSR_SUCCESS : BSR_HALT);

		//----------------------------------------------------------------------------------------------
		BeginInitText(&ist, "System timer (IRQ0)");
		EndInitText(&ist, Timer_Install() ? BSR_SUCCESS : BSR_HALT);

		//----------------------------------------------------------------------------------------------
		BeginInitText(&ist, "Threads scheduler");
		EndInitText(&ist, Scheduler::Initialize(BootStatusMsgCallbak) ? BSR_SUCCESS : BSR_HALT);

		//----------------------------------------------------------------------------------------------
		BeginInitText(&ist, "Virtual consoles");
		EndInitText(&ist, (SerialPort::StartLog() && Consoles::StartSwitching()) ? BSR_SUCCESS : BSR_HALT);

		//----------------------------------------------------------------------------------------------
		BeginInitText(&ist, "Thread reaper");
		EndInitText(&ist, StartReaper() ? BSR_SUCCESS : BSR_HALT);

		//----------------------------------------------------------------------------------------------
		BeginInitText(&ist, "Desktops");
		EndInitText(&ist, Desktops::Initialize() ? BSR_SUCCESS : BSR_HALT);

		//----------------------------------------------------------------------------------------------
		BeginInitText(&ist, "PS2 (keyboard and mouse)");
		KBD = (Keyboard *) calloc(sizeof(Keyboard), 1);
		bInitResult = PS2->Initialize(BootStatusMsgCallbak);
		Editor = (LineEditor *) calloc(sizeof(LineEditor), 1);
		EndInitText(&ist, bInitResult ? BSR_SUCCESS : BSR_FAIL);

		//----------------------------------------------------------------------------------------------
		BeginInitText(&ist, "Starting interrupts");
		EndInitText(&ist, Timer_Start() ? BSR_SUCCESS : BSR_HALT);

		//----------------------------------------------------------------------------------------------
		BeginInitText(&ist, "Advanced Technology Attachment (ATA)");
		PCI::Initialize(); //The first of the drivers that need it.
		ATA = (ATADisks *) calloc(sizeof(ATADisks), 1);
		EndInitText(&ist, ATA->Initialize(BootStatusMsgCallbak) ? BSR_SUCCESS : BSR_HALT);

		//----------------------------------------------------------------------------------------------
		BeginInitText(&ist, "BIOS disks");
		BIOSDisks = (BiosDisks *) calloc(sizeof(BiosDisks), 1);
		EndInitText(&ist, BIOSDisks->Initialize(BootStatusMsgCallbak) ? BSR_SUCCESS : BSR_HALT);

		//----------------------------------------------------------------------------------------------
		//Before the file system: the disks of a generation 2 machine are on it. The rest of its devices come by themselves.
		if(CPU->IsHyperV())
		{
			BeginInitText(&ist, "Hyper-V vmBus");
			bInitResult = VMBus::Initialize(BootStatusMsgCallbak);
			const uint uSyntheticDisks = bInitResult ? SyntheticDisks::WaitForDisks() : 0;
			if(uSyntheticDisks > 0)
			{
				snprintf(sInitMsg, sizeof(sInitMsg), "%u SCSI disk%s found.", uSyntheticDisks, uSyntheticDisks == 1 ? "" : "s");
				BootStatusMsgCallbak(BMS_VERBOSE, sInitMsg);
			}
			EndInitText(&ist, bInitResult ? BSR_SUCCESS : BSR_FAIL);
		}

		//----------------------------------------------------------------------------------------------
		//The BIOS can not use the disks on these controllers anymore after this, so it comes after "BIOS disks".
		BeginInitText(&ist, "Serial ATA (SATA)");
		if(!BIOSDISK_INSTEAD_OF_ATA)
		{
			AHCI::Initialize(BootStatusMsgCallbak);
			ATA->AddSata(BootStatusMsgCallbak);
		}
		EndInitText(&ist, BSR_SUCCESS);

		//----------------------------------------------------------------------------------------------
		BeginInitText(&ist, "NVMe disks");
		if(!BIOSDISK_INSTEAD_OF_ATA)
		{
			NVMe::Initialize(BootStatusMsgCallbak);
			ATA->AddNvme(BootStatusMsgCallbak);
		}
		EndInitText(&ist, BSR_SUCCESS);

		//----------------------------------------------------------------------------------------------
		//The same for the disks on USB. The devices are found by a thread, only the disks that the BIOS has seen are waited for: TediOS may have started from one.
		BeginInitText(&ist, "Universal Serial Bus (USB)");
		if(!BIOSDISK_INSTEAD_OF_ATA)
		{
			USB::Initialize(BootStatusMsgCallbak);
			const BOOTEFI *pEfi = Efi::Info();
			const uint uUsbDisks = BIOSDisks->CountUsb();
			if(pEfi && (pEfi->uFlags & BOOTEFI_USB))
			{
				USB::WaitForBootDisk(pEfi->uDiskUid);
			}
			if(uUsbDisks > 0)
			{
				USB::WaitForDisks(uUsbDisks);
			}
		}
		EndInitText(&ist, BIOSDisks->Choose(BootStatusMsgCallbak) ? BSR_SUCCESS : BSR_HALT);

		//----------------------------------------------------------------------------------------------
		BeginInitText(&ist, "Compact-disk (CD)");
		CD = (CDDrive *) calloc(sizeof(CDDrive), 1);
		if(CD == NULL)
		{
		    BootStatusMsgCallbak(BMS_FAIL, "Memory allocation failed.");
			EndInitText(&ist, BSR_HALT);
		}
		EndInitText(&ist, CD->Initialize(BootStatusMsgCallbak) ? BSR_SUCCESS : BSR_FAIL);

		//----------------------------------------------------------------------------------------------
		BeginInitText(&ist, "CD file-system");
		CDFS = (CDFileSystem *) calloc(sizeof(CDFileSystem), 1);
		EndInitText(&ist, CDFS != NULL ? BSR_SUCCESS : BSR_FAIL);

		//----------------------------------------------------------------------------------------------
		BeginInitText(&ist, "File manager");
		Files = (FileManager *) calloc(sizeof(FileManager), 1);
		EndInitText(&ist, Files != NULL ? BSR_SUCCESS : BSR_HALT);

		//----------------------------------------------------------------------------------------------
		BeginInitText(&ist, "Simple File System (SFS)");
		Scheduler::Lock(&gStorageLock); //From here on, a USB disk can come or go.
		SFS = (SimpleFileSystem *) calloc(sizeof(SimpleFileSystem), 1);
		bInitResult = SFS != NULL && SFS->Initialize(BootStatusMsgCallbak);
		Scheduler::Unlock(&gStorageLock);
		EndInitText(&ist, bInitResult ? BSR_SUCCESS : BSR_HALT);

		//----------------------------------------------------------------------------------------------
		BeginInitText(&ist, "Boot disk");
		Scheduler::Lock(&gStorageLock);
		bInitResult = SFS->CreateBootDisk(BootStatusMsgCallbak, pBoot);
		Scheduler::Unlock(&gStorageLock);
		EndInitText(&ist, bInitResult ? BSR_SUCCESS : BSR_HALT);

		//----------------------------------------------------------------------------------------------
		//After the boot disk: the start code of the CPUs goes where the boot loader left its information.
		BeginInitText(&ist, "Start CPU SMP");
		const uint uCpus = Smp::Start(BootStatusMsgCallbak);
		VMBus::StartOnOthers();
		EndInitText(&ist, uCpus > 0 ? BSR_SUCCESS : BSR_HALT);

		//----------------------------------------------------------------------------------------------
		//After the CPUs: the local APIC is on then. The IRQs come from the I/O APIC now, and the PIC is retired by the network step, the last that installs one.
		if(IoApic::ChipCount() > 0)
		{
			BeginInitText(&ist, "I/O APIC routing");
			const bool bTimer = Timer_IsApic() || IoApic::Route(BootStatusMsgCallbak, 0, true);
			const bool bKeyboard = bTimer && IoApic::Route(BootStatusMsgCallbak, 1, false);
			//Everything else that has a handler: the mouse, the disks, the serial ports. The network card did it when it started.
			bool bAll = bTimer && bKeyboard;
			for(uint uIrq = 2; uIrq < 16; uIrq++)
			{
				if(uIrq != 2 && IRQ_InUse(uIrq) && !IoApic::IsRouted(uIrq) && !IoApic::Route(BootStatusMsgCallbak, uIrq, false))
				{
					bAll = false;
				}
			}
			EndInitText(&ist, bAll ? BSR_SUCCESS : BSR_FAIL);
		}

		//----------------------------------------------------------------------------------------------
		//The thread that shuts down for the power button, Hyper-V and when the shell exits. After the scheduler.
		BeginInitText(&ist, "Power");
		EndInitText(&ist, Power::Initialize() ? BSR_SUCCESS : BSR_HALT);

		//----------------------------------------------------------------------------------------------
		//After the CPUs, so that what they write is cached too.
		BeginInitText(&ist, "I/O Cache");
		EndInitText(&ist, IOCache->Start(BootStatusMsgCallbak) ? BSR_SUCCESS : BSR_HALT);

		//----------------------------------------------------------------------------------------------
		//Those that are not needed to get here: for the network, sound and the mouse of virtual machines. The steps below start them.
		BeginInitText(&ist, "Device drivers");
		DriverLoader::Find(BootStatusMsgCallbak);
		EndInitText(&ist, BSR_SUCCESS);

		//----------------------------------------------------------------------------------------------
        BeginInitText(&ist, "Network and TCP/IP");
		EndInitText(&ist, Network::Initialize(BootStatusMsgCallbak) ? BSR_SUCCESS : BSR_FAIL);

		//----------------------------------------------------------------------------------------------
		//After the drivers that need an IRQ line: this one only takes one that is left.
		if(AHCI::PortCount() > 0)
		{
			BeginInitText(&ist, "Serial ATA interrupts");
			AHCI::StartInterrupts(BootStatusMsgCallbak);
			EndInitText(&ist, BSR_SUCCESS);
		}

		if(NVMe::DiskCount() > 0)
		{
			BeginInitText(&ist, "NVMe interrupts");
			NVMe::StartInterrupts(BootStatusMsgCallbak);
			EndInitText(&ist, BSR_SUCCESS);
		}

		if(USB::ControllerCount() > 0)
		{
			BeginInitText(&ist, "USB interrupts");
			USB::StartInterrupts(BootStatusMsgCallbak);
			EndInitText(&ist, BSR_SUCCESS);
		}

		BeginInitText(&ist, "Sound");
		EndInitText(&ist, SoundCard::Initialize(BootStatusMsgCallbak) ? BSR_SUCCESS : BSR_FAIL);

		BeginInitText(&ist, "Mouse integration");
		Mouse::FindHost(BootStatusMsgCallbak);
		EndInitText(&ist, BSR_SUCCESS);

		//All of the drivers that use an IRQ have started now. The 8259 PIC has nothing left to do.
		if(IoApic::ChipCount() > 0)
		{
			BeginInitText(&ist, "Retiring the 8259 PIC");
			EndInitText(&ist, IRQ_RetirePic() ? BSR_SUCCESS : BSR_FAIL);

			BeginInitText(&ist, "Spreading interrupts");
			IoApic::Spread();
			EndInitText(&ist, BSR_SUCCESS);
		}
		///////////////////////////////////////////////////////////////////////////////////////////////////////////////////

		BeginInitText(&ist, "Text screen");
		EndInitText(&ist, TextScreen::StartDrawing() ? BSR_SUCCESS : BSR_FAIL);

		BeginInitText(&ist, "Shell");
		//VisualSpin(250);

		//On the disk that TediOS started from if it has the shell, otherwise on the memory disk, see Documentation/Kernel/Boot.md.
		char sShell[] = "X:\\Apps\\Shell" APPLICATION_EXTENSION;
		if(SFS->BootDisk())
		{
			sShell[0] = SFS->BootDisk();
		}
		uint uResult = CheckApplication(sShell);
		if(uResult == PROCESS_WRONG_VERSION)
		{
			printf(" The shell was built for another version of the kernel. Rebuild both ");
		}
		EndInitText(&ist, uResult == PROCESS_EXITED ? BSR_SUCCESS : BSR_FAIL);

		if(uResult == PROCESS_EXITED)
		{
			Console->PutCh('\n');
			Console->DrawHRule();
			Console->PutCh('\n');

			while((uResult = RunApplication(sShell, "")) != PROCESS_EXITED)
			{
				if(uResult == PROCESS_CRASHED || uResult == PROCESS_KILLED)
				{
					KBD->Pause("Press any key to restart the shell...\n");
				}
				else if(SFS->BootDisk() == CD_DISK_LETTER)
				{
					//The disc can be taken out while TediOS runs.
					KBD->Pause("The shell can not be loaded. Put the TediOS CD in the drive, and press any key...\n");
				}
				else{
					BSOD("Failed to load the shell.");
				}
				Console->PutCh('\n');
			}
		}

		//The shell is the last process of the first console. The Power thread closes what is left, writes the disk cache and turns the PC
		//	off, as for the power button. It returns at once, and main() must stay until then.
		printf("The shell has exited. Shutting down...\n");
		Power::ShutDown(false);
		while(true)
		{
			(void)Scheduler::Sleep(1000, false);
		}
	}

	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
