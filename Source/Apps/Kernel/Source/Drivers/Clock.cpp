////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CLOCK_CPP_
#define _CLOCK_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The real-time clock, which keeps the date and time while the system is off. See "Timer.cpp" for measuring time.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/Math.H"

#include "Clock.h"

#include "../Core/Locks.h"
#include "../Core/Ports.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CMOS_OUT_PORT   0x70
#define CMOS_IN_PORT    0x71

#define CLOCK_SECOND    0x00
#define CLOCK_MINUTE    0x02
#define CLOCK_HOUR      0x04
#define CLOCK_DATE      0x07
#define CLOCK_MONTH     0x08
#define CLOCK_YEAR      0x09
#define CLOCK_STATUS    0x0A

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool IsBusy(void)
{
	outportb(CMOS_OUT_PORT, 0x80|CLOCK_STATUS );

	if( inportb(CMOS_IN_PORT) & 0x80 ) // Bit 7 is set in Status Register A if Clock is busy
    {
		return true;
    }
	else return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Two port writes belong together, so only one CPU at a time may do this. The system calls for files come here without the kernel lock. It is not a
//	KLOCK, because the clock can be busy for 2 milliseconds: too long with interrupts off.
static int ReadRegister(byte iAddress)
{
	Bkl::Enter();
	while( IsBusy() );
	outportb(CMOS_OUT_PORT, 0x80|iAddress ); // Use 0x80 because we need to disable NMI
	const byte uValue = inportb(CMOS_IN_PORT);
	Bkl::Leave();
	return BCD2BIN(uValue);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void GetTime(SystemTime *time)
{
    time -> Second = ReadRegister(CLOCK_SECOND);
    time -> Minute = ReadRegister(CLOCK_MINUTE);
    time -> Hour   = ReadRegister(CLOCK_HOUR);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void GetDate(SystemDate *date)
{
    date -> Year  = ReadRegister(CLOCK_YEAR) + 2000;
    date -> Month = ReadRegister(CLOCK_MONTH);
    date -> Date  = ReadRegister(CLOCK_DATE);

    //Calculate the day of the week (0 = Sunday), the clock counts from 1 and not every BIOS sets it correctly.
    static const int iMonthOffset[12] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    int iYear = date -> Year - (date -> Month < 3);
    date -> Day = (iYear + (iYear / 4) - (iYear / 100) + (iYear / 400)
        + iMonthOffset[date -> Month - 1] + date -> Date) % 7;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
