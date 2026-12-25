////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_RDPNAMES_CPP_
#define _RDPSERV_RDPNAMES_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of RdpNames.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Text/TextBuffer.h"
#include "RdpNames.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TICKS_PER_SECOND	10000000ull		//Times of Windows are in units of 100 nanoseconds,
#define DAYS_BEFORE_1970	134774			//	since 1601.
#define SECONDS_PER_DAY		86400

#define MARK_SIZE			5				//"~3F2A"
#define MAX_ENDING			12				//Of a name, like ".html". Something longer is not one.
#define MAX_OTHERS			65536

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Days since 1970. The year starts with March here, so that the day that a leap year adds is the last one.
static int DaysOf(int iYear, int iMonth, int iDay)
{
	iYear -= (iMonth <= 2) ? 1 : 0;
	const int iEra = iYear / 400;
	const int iYearOfEra = iYear % 400;
	const int iDayOfYear = (153 * (iMonth + ((iMonth > 2) ? -3 : 9)) + 2) / 5 + iDay - 1;
	return iEra * 146097 + iYearOfEra * 365 + iYearOfEra / 4 - iYearOfEra / 100 + iDayOfYear - 719468;
}

static void DateOf(int iDays, int *pYear, int *pMonth, int *pDay)
{
	iDays += 719468;
	const int iEra = iDays / 146097;
	const int iDayOfEra = iDays % 146097;
	const int iYearOfEra = (iDayOfEra - iDayOfEra / 1460 + iDayOfEra / 36524 - iDayOfEra / 146096) / 365;
	const int iDayOfYear = iDayOfEra - (365 * iYearOfEra + iYearOfEra / 4 - iYearOfEra / 100);
	const int iMonth = (5 * iDayOfYear + 2) / 153;
	*pDay = iDayOfYear - (153 * iMonth + 2) / 5 + 1;
	*pMonth = iMonth + ((iMonth < 10) ? 3 : -9);
	*pYear = iYearOfEra + iEra * 400 + ((*pMonth <= 2) ? 1 : 0);
}

//When a part of the year starts, in seconds since 1970 of the local time.
static si64 StartOf(const ushort *pDate, int iYear)
{
	int iDay = pDate[3];
	if(!pDate[0]) //Not a date of one year, but like "the last Sunday".
	{
		const int iFirst = DaysOf(iYear, pDate[1], 1);
		const int iWeekDay = (iFirst + 4) % 7; //1970 started with a Thursday.
		iDay = 1 + (pDate[2] + 7 - iWeekDay) % 7 + (pDate[3] - 1) * 7;
		const int iNext = (pDate[1] == 12) ? DaysOf(iYear + 1, 1, 1) : DaysOf(iYear, pDate[1] + 1, 1);
		while(iDay > iNext - iFirst)
		{
			iDay -= 7;
		}
	}
	return (si64)DaysOf(iYear, pDate[1], iDay) * SECONDS_PER_DAY + pDate[4] * 3600 + pDate[5] * 60 + pDate[6];
}

static bool IsDate(const ushort *pDate)
{
	return pDate[1] >= 1 && pDate[1] <= 12 && pDate[2] < 7 && pDate[3] >= 1 && pDate[3] <= 31 && pDate[4] < 24 && pDate[5] < 60 && pDate[6] < 60;
}

//Minutes that UTC is later than this local time.
static int BiasAt(si64 iLocal, const RDPTIMEZONE *pZone)
{
	if(!IsDate(pZone->Standard) || !IsDate(pZone->Daylight))
	{
		return pZone->iBias + pZone->iStandardBias;
	}
	int iYear, iMonth, iDay;
	DateOf((int)(iLocal / SECONDS_PER_DAY), &iYear, &iMonth, &iDay);
	const si64 iDaylight = StartOf(pZone->Daylight, iYear);
	const si64 iStandard = StartOf(pZone->Standard, iYear);
	const bool bIsDaylight = (iDaylight < iStandard) ? (iLocal >= iDaylight && iLocal < iStandard) : (iLocal >= iDaylight || iLocal < iStandard);
	return pZone->iBias + (bIsDaylight ? pZone->iDaylightBias : pZone->iStandardBias);
}

void RdpTimes::FromWindows(ui64 uTime, const RDPTIMEZONE *pZone, SYSFILETIME *pOut)
{
	memset(pOut, 0, sizeof(*pOut));
	const si64 iUtc = (si64)(uTime / TICKS_PER_SECOND) - (si64)DAYS_BEFORE_1970 * SECONDS_PER_DAY;
	if(iUtc < 0 || iUtc / SECONDS_PER_DAY > DaysOf(9999, 1, 1))
	{
		pOut->uYear = 1970; //Something without a time.
		pOut->uMonth = 1;
		pOut->uDay = 1;
		return;
	}
	si64 iLocal = iUtc - pZone->iBias * 60; //Close enough to know the part of the year, but for one hour.
	iLocal = iUtc - BiasAt(iLocal, pZone) * 60;
	iLocal = (iLocal < 0) ? 0 : iLocal;
	int iYear, iMonth, iDay;
	DateOf((int)(iLocal / SECONDS_PER_DAY), &iYear, &iMonth, &iDay);
	const uint uSeconds = (uint)(iLocal % SECONDS_PER_DAY);
	pOut->uYear = (ushort)iYear;
	pOut->uMonth = (byte)iMonth;
	pOut->uDay = (byte)iDay;
	pOut->uHour = (byte)(uSeconds / 3600);
	pOut->uMinute = (byte)(uSeconds / 60 % 60);
	pOut->uSecond = (byte)(uSeconds % 60);
}

ui64 RdpTimes::ToWindows(const SYSFILETIME *pTime, const RDPTIMEZONE *pZone)
{
	if(pTime->uYear < 1970 || pTime->uYear > 9999 || pTime->uMonth < 1 || pTime->uMonth > 12 || pTime->uDay < 1 || pTime->uDay > 31)
	{
		return 0;
	}
	const si64 iLocal = (si64)DaysOf(pTime->uYear, pTime->uMonth, pTime->uDay) * SECONDS_PER_DAY + pTime->uHour * 3600 + pTime->uMinute * 60 + pTime->uSecond;
	return (ui64)(iLocal + BiasAt(iLocal, pZone) * 60 + (si64)DAYS_BEFORE_1970 * SECONDS_PER_DAY) * TICKS_PER_SECOND;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

RdpNames::RdpNames(void)
{
	this->pOthers = NULL;
	this->uOthers = 0;
	this->uRoom = 0;
}

RdpNames::~RdpNames(void)
{
	for(uint uOther = 0; uOther < this->uOthers; uOther++)
	{
		free(this->pOthers[uOther].sPath);
		free(this->pOthers[uOther].pUnits);
	}
	free(this->pOthers);
}

//The first uLength characters of the path.
const RdpNames::OTHERNAME *RdpNames::Find(const char *sPath, uint uLength) const
{
	for(uint uOther = 0; uOther < this->uOthers; uOther++)
	{
		if(strnicmp(this->pOthers[uOther].sPath, sPath, uLength) == 0 && !this->pOthers[uOther].sPath[uLength])
		{
			return &this->pOthers[uOther];
		}
	}
	return NULL;
}

bool RdpNames::Remember(const char *sPath, const byte *pUnits, uint uUnits)
{
	if(this->uOthers == this->uRoom)
	{
		const uint uNew = this->uRoom ? this->uRoom * 2 : 32;
		OTHERNAME *pNew = (uNew <= MAX_OTHERS) ? (OTHERNAME *)realloc(this->pOthers, uNew * sizeof(OTHERNAME)) : NULL;
		if(!pNew)
		{
			return false;
		}
		this->pOthers = pNew;
		this->uRoom = uNew;
	}
	OTHERNAME *pOther = &this->pOthers[this->uOthers];
	pOther->sPath = CopyString(sPath);
	pOther->pUnits = (byte *)malloc(uUnits * 2);
	pOther->uUnits = uUnits;
	if(!pOther->sPath || !pOther->pUnits)
	{
		free(pOther->sPath);
		free(pOther->pUnits);
		return false;
	}
	memcpy(pOther->pUnits, pUnits, uUnits * 2);
	this->uOthers++;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The character of the font, 0 if there is none.
static char ForFont(uint uCode)
{
	if(uCode < 0x80)
	{
		return (uCode >= ' ' && uCode != 0x7F) ? (char)uCode : 0;
	}
	for(uint uChar = 0x80; uChar < 0x100; uChar++)
	{
		if(Charset::FromFont((byte)uChar) == uCode)
		{
			return (char)uChar;
		}
	}
	return 0;
}

static uint UnitAt(const byte *pUnits, uint uUnit)
{
	return pUnits[uUnit * 2] | (pUnits[uUnit * 2 + 1] << 8);
}

bool RdpNames::FromWindows(const char *sDirectory, const byte *pUnits, uint uUnits, char *sOut)
{
	bool bSame = uUnits < FILE_MAX_NAME;
	uint uLength = 0;
	uint uEnding = 0;			//Where the last "." is.
	uint uMark = 5381;
	for(uint uUnit = 0; uUnit < uUnits; uUnit++)
	{
		const uint uCode = UnitAt(pUnits, uUnit);
		const char cChar = ForFont(uCode);
		if(uCode == '\\' || uCode == '/' || uCode == ':' || uCode == 0)
		{
			return false;
		}
		uEnding = (uCode == '.') ? uUnit : uEnding;
		uMark = uMark * 33 + uCode;
		bSame = bSame && cChar;
		if(uLength < FILE_MAX_NAME - 1)
		{
			sOut[uLength++] = cChar ? cChar : '_';
		}
	}
	sOut[uLength] = '\0';
	if(!uUnits || strcmp(sOut, ".") == 0 || strcmp(sOut, "..") == 0)
	{
		return false;
	}
	if(bSame)
	{
		return true;
	}

	//The start, a number made from the whole name, and the ending.
	char sEnding[MAX_ENDING + 1];
	uint uEndingLength = (uEnding && uUnits - uEnding <= MAX_ENDING) ? uUnits - uEnding : 0;
	for(uint uChar = 0; uChar < uEndingLength; uChar++)
	{
		const char cChar = ForFont(UnitAt(pUnits, uEnding + uChar));
		sEnding[uChar] = cChar ? cChar : '_';
	}
	sEnding[uEndingLength] = '\0';
	const uint uStart = uEndingLength ? uEnding : uUnits;
	const uint uMost = FILE_MAX_NAME - 1 - MARK_SIZE - uEndingLength;
	const uint uKeep = (uStart < uMost) ? uStart : uMost;
	for(uint uTry = 0; uTry < 100; uTry++)
	{
		char sPath[APPLICATION_MAX_PATH + FILE_MAX_NAME];
		snprintf(sOut + uKeep, FILE_MAX_NAME - uKeep, "~%04X%s", (uMark + uTry) & 0xFFFF, sEnding);
		snprintf(sPath, sizeof(sPath), "%s%s%s", sDirectory, sDirectory[1] ? "\\" : "", sOut);
		const OTHERNAME *pOther = this->Find(sPath, strlen(sPath));
		if(!pOther)
		{
			return this->Remember(sPath, pUnits, uUnits);
		}
		if(pOther->uUnits == uUnits && memcmp(pOther->pUnits, (void *)pUnits, uUnits * 2) == 0)
		{
			return true;
		}
	}
	return false;
}

void RdpNames::ToWindows(const char *sPath, RdpWriter *pOut) const
{
	uint uAt = 0;
	while(sPath[uAt] == '\\')
	{
		pOut->Word('\\');
		const uint uName = ++uAt;
		bool bMark = false; //Most names are not in the table.
		for(; sPath[uAt] && sPath[uAt] != '\\'; uAt++)
		{
			bMark = bMark || sPath[uAt] == '~';
		}
		const OTHERNAME *pOther = bMark ? this->Find(sPath, uAt) : NULL;
		if(pOther)
		{
			pOut->Bytes(pOther->pUnits, pOther->uUnits * 2);
			continue;
		}
		for(uint uChar = uName; uChar < uAt; uChar++)
		{
			pOut->Word(Charset::FromFont((byte)sPath[uChar]));
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
