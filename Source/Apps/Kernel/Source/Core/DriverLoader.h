////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DRIVERLOADER_H_
#define _DRIVERLOADER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Finds the drivers in System\Drivers, and loads those that the PC has a device for. See Driver.h for what a driver is.

    The drivers for the disks can not be here, they are needed to read this directory. They are in the kernel, with everything else that it can not start
        without.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Driver.h"
#include "Startup.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

namespace DriverLoader {
	//Reads what all drivers are for. After the boot disk, and before the first Start().
	void Find(BootStatusMsg bootStatusMsg);

	//Starts one driver of a kind: the first whose device is there and works. False if there is none.
	bool Start(uint uKind, DRIVERSTART *pStart);

	uint List(DRIVERLISTITEM *pOut, uint uMaxCount);	//SYS_DRIVER_LIST.

	//The driver that has this code, and where in it. NULL if it is not in a driver. For the blue screen.
	const char *FindAddress(uintptr_t uAddress, uint *pOffset);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
