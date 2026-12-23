////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SYSTEM_CPP_
#define _SYSTEM_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Turning interrupts on and off, and stopping or restarting the system.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "System.h"
#include "Ports.h"

#include "Acpi.h"
#include "Efi.h"
#include "../Drivers/SerialPort.h"
#include "../Drivers/Timer.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Hang(void)
{
    __asm__ __volatile__ ("hlt");

    for(;;)
    {
        __asm__ __volatile__ ("nop");
    }
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool StartInterrupts()
{
    __asm__ __volatile__ ("sti");
    return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool StopInterrupts(void)
{
    __asm__ __volatile__ ("cli");
    return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Reboot(void)
{
    Serial->Flush(); //What the log has not sent yet would be lost.
    if(Efi::Info())
    {
        Acpi::Restart(); //New PCs often have no keyboard controller.
    }

    // Get ready for reboot...flush the keyboard controller. Without one, the status is always 0xFF.
    int temp = 0;
    for(uint uTry = 0; uTry < 100000; uTry++)
    {
        if((temp = inportb(0x64)) & 1)
        {
            inportb( 0x60);
        }
        if(temp == 0xFF || !(temp & 2))
        {
            break;
        }
    }

    // Reboot the system...
    outportb(0x64, 0xFE);
    Delay(500);

    //Only a few systems get here. The other ways: ACPI, the reset register of the chipset, the firmware, and an exception without a handler.
    Acpi::Restart();
    outportb(0xCF9, 0x02);
    outportb(0xCF9, 0x06);
    Delay(100);
    Efi::Reset(false);
    static const struct {
        ushort uLimit;
        uintptr_t uBase;
    } __attribute__((packed)) NoIdt = { 0, 0 };
    __asm__ __volatile__ ("cli; lidt %0; int3" : : "m" (NoIdt));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
