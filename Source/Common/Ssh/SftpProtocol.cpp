////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SSH_SFTPPROTOCOL_CPP_
#define _SSH_SFTPPROTOCOL_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of SftpProtocol.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "SftpProtocol.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MINUTES			60
#define DAY_SECONDS		86400

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint SftpTime::ToUnix(Preferences *pPreferences, const SYSFILETIME *pTime)
{
	const int iDays = pTime->uYear ? DayNumber(pTime->uYear, pTime->uMonth, pTime->uDay) : 0;
	if(iDays <= 0)
	{
		return 0;
	}
	const uint uLocal = (uint)iDays * DAY_SECONDS + (pTime->uHour * 60 + pTime->uMinute) * MINUTES + pTime->uSecond;
	//The offset depends on the time in UTC, so the first one can be wrong in the hours around the start or end of summer time.
	const uint uAbout = uLocal - pPreferences->UtcOffset(uLocal) * MINUTES;
	return uLocal - pPreferences->UtcOffset(uAbout) * MINUTES;
}

void SftpTime::FromUnix(Preferences *pPreferences, uint uTime, SYSFILETIME *pOut)
{
	const uint uLocal = uTime + pPreferences->UtcOffset(uTime) * MINUTES;
	const uint uSeconds = uLocal % DAY_SECONDS;
	SystemDate Date;
	DateOfDay(uLocal / DAY_SECONDS, &Date);
	memset(pOut, 0, sizeof(SYSFILETIME));
	pOut->uYear = (ushort)Date.Year;
	pOut->uMonth = (byte)Date.Month;
	pOut->uDay = (byte)Date.Date;
	pOut->uHour = (byte)(uSeconds / 3600);
	pOut->uMinute = (byte)(uSeconds / 60 % 60);
	pOut->uSecond = (byte)(uSeconds % 60);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
