////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BIOS_CPP_
#define _BIOS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Calls the BIOS. The part that switches to 16-bit code and back is in "BIOS.asm".

    This uses the memory from 0x1000 to 0x9000. Only the boot loader used it before, and nothing is needed from that once
        a process is running.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "BIOS.H"
#include "Efi.h"
#include "IRQ.H"
#include "Locks.h"
#include "Paging.H"
#include "Ports.h"
#include "IoApic.h"
#include "Scheduler.h"
#include "Smp.h"
#include "../Drivers/Timer.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//These must match "BIOS.asm".
#define BIOS_CODE_ADDRESS	0x7000u
#define BIOS_REGS_ADDRESS	0x7800u

//Where the BIOS has the interrupts of the interrupt controller: IRQ 0 to 7 at 0x08, IRQ 8 to 15 at 0x70.
#define BIOS_MASTER_VECTOR	0x08
#define BIOS_SLAVE_VECTOR	0x70
#define PIC_MASTER_DATA		0x21
#define PIC_SLAVE_DATA		0xA1

extern "C" void BIOSCode(void);
extern "C" void BIOSCodeEnd(void);
extern "C" void BIOSInterrupt(void);
extern "C" void BIOSKernelSpace(void);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Copies the code below 1 MB with the number of the interrupt, and runs it.
static void RunBIOSCode(byte uInterrupt, BIOSREGS *pRegs)
{
	memcpy(PhysicalToPointer(BIOS_CODE_ADDRESS), (const void *)BIOSCode, (uintptr_t)BIOSCodeEnd - (uintptr_t)BIOSCode);
	*(byte *)PhysicalToPointer(BIOS_CODE_ADDRESS + ((uintptr_t)BIOSInterrupt - (uintptr_t)BIOSCode)) = uInterrupt;
	*(uintptr_t *)PhysicalToPointer(BIOS_CODE_ADDRESS + ((uintptr_t)BIOSKernelSpace - (uintptr_t)BIOSCode))
		= PointerToPhysical(Paging_KernelSpace());
	memcpy(PhysicalToPointer(BIOS_REGS_ADDRESS), pRegs, sizeof(BIOSREGS));

	((void (*)(void))(uintptr_t)BIOS_CODE_ADDRESS)(); //The start of memory is mapped at its own address.

	memcpy(pRegs, PhysicalToPointer(BIOS_REGS_ADDRESS), sizeof(BIOSREGS));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//There is none on a PC that has started with UEFI: the call fails.
static bool HasNoBios(BIOSREGS *pRegs)
{
	if(!Efi::Info())
	{
		return false;
	}
	pRegs->uFlags |= BIOS_FLAG_CARRY;
	return true;
}

void CallBIOS(byte uInterrupt, BIOSREGS *pRegs)
{
	if(HasNoBios(pRegs))
	{
		return;
	}
	Scheduler::PinToFirstCpu(); //Real mode, only on the first CPU.
	Bkl::Enter(); //One at a time, also for the disk calls, which come without it. And FlushOthers() must not wait for this CPU meanwhile.
	//The BIOS can enable interrupts, but the numbers that IRQ_Remap() gave them mean something else in real mode.
	const byte uMask1 = inportb(PIC_MASTER_DATA);
	const byte uMask2 = inportb(PIC_SLAVE_DATA);
	outportb(PIC_MASTER_DATA, 0xFF);
	outportb(PIC_SLAVE_DATA, 0xFF);
	Smp::HoldInterrupts(true); //The same for the interrupts from other CPUs, which keep running.
	IoApic::HoldDevices(true); //And those of the devices that the BIOS may use, which can go to other CPUs.

	RunBIOSCode(uInterrupt, pRegs);

	IoApic::HoldDevices(false);
	Smp::HoldInterrupts(false);
	outportb(PIC_MASTER_DATA, uMask1);
	outportb(PIC_SLAVE_DATA, uMask2);
	Bkl::Leave();
	Scheduler::UnpinFromFirstCpu();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void CallBIOSWithTimer(byte uInterrupt, BIOSREGS *pRegs, ushort uIrqs)
{
	if(HasNoBios(pRegs))
	{
		return;
	}
	Scheduler::PinToFirstCpu();
	Bkl::Enter(); //See CallBIOS().
	const uint uFlags = Irq_Save(); //Nothing may come in while the controller has the numbers of the BIOS.
	const byte uMask1 = inportb(PIC_MASTER_DATA);
	const byte uMask2 = inportb(PIC_SLAVE_DATA);
	Smp::HoldInterrupts(true);
	IoApic::HoldDevices(true);

	uIrqs |= (1 << 0); //The timer.
	if(uIrqs & 0xFF00)
	{
		uIrqs |= (1 << 2); //The slave controller is connected there.
	}
	IRQ_SetVectors(BIOS_MASTER_VECTOR, BIOS_SLAVE_VECTOR);
	outportb(PIC_MASTER_DATA, (byte)~(uIrqs & 0xFF));
	outportb(PIC_SLAVE_DATA, (byte)~(uIrqs >> 8));
	Timer_SetBiosRate(true);

	RunBIOSCode(uInterrupt, pRegs);

	Timer_SetBiosRate(false);
	IRQ_SetVectors(IRQ_MASTER_VECTOR, IRQ_SLAVE_VECTOR);
	outportb(PIC_MASTER_DATA, uMask1);
	outportb(PIC_SLAVE_DATA, uMask2);

	IoApic::HoldDevices(false);
	Smp::HoldInterrupts(false);
	Irq_Restore(uFlags);
	Bkl::Leave();
	Scheduler::UnpinFromFirstCpu();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
