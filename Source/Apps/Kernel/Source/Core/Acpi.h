////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _ACPI_H_
#define _ACPI_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What the BIOS tells about the computer in its ACPI tables, and the two things that the kernel uses of ACPI: turning the
        computer off, and the power button.

    Most of ACPI needs an interpreter for the programs in those tables (AML), which the kernel does not have. Turning off
        needs one value of them, which is easy to find. The power button only works when it is a "fixed" one, a bit in a
        register. When a computer has the other kind, ACPI stays off, and the BIOS handles the button: that turns the
        computer off at once.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

namespace Acpi {
	void Initialize(void);			//Finds the tables. Before paging, which does not map them.
	const byte *FindTable(const char *sSignature); //Like "APIC". NULL if there is none. Only before paging.

	bool StartPowerButton(void);	//False if the computer has none that we can use.
	bool PowerButtonPressed(void);	//Since the last time.

	void PowerOff(void);			//Only returns when it is not possible.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
