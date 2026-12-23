////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _ACPI_H_
#define _ACPI_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What the BIOS tells about the system in its ACPI tables, and the two things that the kernel uses of ACPI: turning the
        system off, and the power button.

    Most of ACPI needs an interpreter for the programs in those tables (AML), which the kernel does not have. Turning off
        needs one value of them, which is easy to find. The power button only works when it is a "fixed" one, a bit in a
        register. When a system has the other kind, ACPI stays off, and the BIOS handles the button: that turns the
        system off at once.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"
#include "../../Source/Core/Startup.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

namespace Acpi {
	bool Initialize(BootStatusMsg bootStatusMsg);			//Finds the tables. Before paging, which does not map them.
	const byte *FindTable(const char *sSignature); //Like "APIC". NULL if there is none. Only before paging.

	bool StartPowerButton(void);	//False if the system has none that we can use.
	bool PowerButtonPressed(void);	//Since the last time.

	void PowerOff(void);			//Only returns when it is not possible.
	void Restart(void);				//The same.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
