////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SCHEDULER_CRON_CPP_
#define _SCHEDULER_CRON_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Cron.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"

#include "Cron.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SEARCH_DAYS		(8 * 366 + 1)	//February 29th can be 8 years away, like from 1896 to 1904.
#define MAX_FIELD		128

static const struct {
	const char *sName;
	const char *sFields;
} gShort[] = {
	{ "@hourly", "0 * * * *" },
	{ "@daily", "0 0 * * *" },
	{ "@midnight", "0 0 * * *" },
	{ "@weekly", "0 0 * * 0" },
	{ "@monthly", "0 0 1 * *" },
	{ "@yearly", "0 0 1 1 *" },
	{ "@annually", "0 0 1 1 *" }
};

static const char gMonthNames[] = "janfebmaraprmayjunjulaugsepoctnovdec";
static const char gDayNames[] = "sunmontuewedthufrisat";

static const struct {
	const char *sName;
	int iMinimum;
	int iMaximum;
	const char *sNames;		//Three letters each, the first is iMinimum.
} gFields[5] = {
	{ "minute", 0, 59, "" },
	{ "hour", 0, 23, "" },
	{ "day of the month", 1, 31, "" },
	{ "month", 1, 12, gMonthNames },
	{ "day of the week", 0, 7, gDayNames }
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool IsLeapYear(int iYear)
{
	return (iYear % 4 == 0 && iYear % 100 != 0) || iYear % 400 == 0;
}

static int DaysInMonth(int iYear, int iMonth)
{
	static const byte uDays[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
	return (iMonth == 2 && IsLeapYear(iYear)) ? 29 : uDays[iMonth - 1];
}

//Days since 1970-01-01. The year is counted from March, so that the leap day is its last.
static int DayNumber(int iYear, int iMonth, int iDay)
{
	iYear -= (iMonth <= 2) ? 1 : 0;
	const int iMonths = (iMonth + 9) % 12;
	return iYear * 365 + iYear / 4 - iYear / 100 + iYear / 400 + (iMonths * 153 + 2) / 5 + iDay - 1 - 719468;
}

int MinuteNumber(const MINUTE *pTime)
{
	return DayNumber(pTime->iYear, pTime->iMonth, pTime->iDay) * 1440 + pTime->iHour * 60 + pTime->iMinute;
}

MINUTE CurrentMinute(void)
{
	SystemDate Date;
	SystemDate Again;
	SystemTime Time;
	do{
		GetDate(&Date);
		GetTime(&Time);
		GetDate(&Again);
	}while(Date.Date != Again.Date); //Midnight came in between.
	MINUTE Now = { Date.Year, Date.Month, Date.Date, Time.Hour, Time.Minute };
	return Now;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

CronExpression::CronExpression(void)
{
	memset(this, 0, sizeof(*this));
}

//A number or a name of the field uField. -1 if it is neither.
static int ReadValue(const char **psAt, uint uField)
{
	const char *sAt = *psAt;
	if(*sAt >= '0' && *sAt <= '9')
	{
		int iValue = 0;
		for(; *sAt >= '0' && *sAt <= '9'; sAt++)
		{
			iValue = (iValue > 1000) ? iValue : iValue * 10 + (*sAt - '0');
		}
		*psAt = sAt;
		return iValue;
	}
	const char *sNames = gFields[uField].sNames;
	for(int iName = 0; sNames[iName * 3]; iName++)
	{
		if(strnicmp(sAt, sNames + iName * 3, 3) == 0)
		{
			*psAt = sAt + 3;
			return iName + gFields[uField].iMinimum;
		}
	}
	return -1;
}

//"1-5,10,*" with a "/step" after each: sets a bit in pBits for each value.
static bool ParseField(const char *sField, uint uField, uint *pBits)
{
	const int iMinimum = gFields[uField].iMinimum;
	const int iMaximum = gFields[uField].iMaximum;
	for(;;)
	{
		int iFirst = iMinimum;
		int iLast = iMaximum;
		bool bRange = true;
		if(*sField == '*')
		{
			sField++;
			iLast = (uField == 4) ? 6 : iMaximum; //Not Sunday twice, for the steps.
		}
		else{
			iFirst = ReadValue(&sField, uField);
			iLast = iFirst;
			bRange = *sField == '-';
			if(bRange)
			{
				sField++;
				iLast = ReadValue(&sField, uField);
				iLast = (uField == 4 && iLast == 0 && iFirst > 0) ? 7 : iLast; //"fri-sun"
			}
		}
		int iStep = 1;
		if(*sField == '/')
		{
			sField++;
			iStep = (*sField >= '0' && *sField <= '9') ? ReadValue(&sField, 0) : 0;
			iLast = bRange ? iLast : iMaximum; //"5/10" is "5-59/10".
		}
		if(iFirst < iMinimum || iLast > iMaximum || iFirst > iLast || iStep < 1)
		{
			return false;
		}
		for(int iValue = iFirst; iValue <= iLast; iValue += iStep)
		{
			const int iBit = (uField == 4) ? iValue % 7 : iValue;
			pBits[iBit / 32] |= 1ul << (iBit % 32);
		}
		if(*sField != ',')
		{
			return *sField == '\0';
		}
		sField++;
	}
}

bool CronExpression::Parse(const char *sText, char *sError, uint uErrorSize)
{
	memset(this, 0, sizeof(*this));
	if(strcmpi(sText, "@startup") == 0 || strcmpi(sText, "@reboot") == 0)
	{
		this->bStartup = true;
		return true;
	}
	if(*sText == '@')
	{
		const char *sFields = NULL;
		for(uint uShort = 0; uShort < sizeof(gShort) / sizeof(gShort[0]); uShort++)
		{
			sFields = (strcmpi(sText, gShort[uShort].sName) == 0) ? gShort[uShort].sFields : sFields;
		}
		if(!sFields)
		{
			snprintf(sError, uErrorSize, "%s is not one of @startup, @hourly, @daily, @weekly, @monthly and @yearly", sText);
			return false;
		}
		sText = sFields;
	}

	uint *pBits[5] = { this->uMinutes, &this->uHours, &this->uDays, &this->uMonths, &this->uWeekDays };
	uint uField = 0;
	for(; ; uField++)
	{
		while(*sText == ' ' || *sText == '\t')
		{
			sText++;
		}
		if(!*sText || uField == 5)
		{
			break;
		}
		char sField[MAX_FIELD];
		uint uLength = 0;
		for(; *sText && *sText != ' ' && *sText != '\t'; sText++)
		{
			if(uLength < MAX_FIELD - 1)
			{
				sField[uLength++] = *sText;
			}
		}
		sField[uLength] = '\0';
		if(!ParseField(sField, uField, pBits[uField]))
		{
			snprintf(sError, uErrorSize, "\"%s\" is not a %s, which is %d to %d", sField, gFields[uField].sName, gFields[uField].iMinimum, gFields[uField].iMaximum);
			return false;
		}
		this->bAnyDay = (uField == 2) ? sField[0] == '*' : this->bAnyDay;
		this->bAnyWeekDay = (uField == 4) ? sField[0] == '*' : this->bAnyWeekDay;
	}
	if(uField != 5 || *sText)
	{
		snprintf(sError, uErrorSize, "a cron expression has 5 fields: minute, hour, day, month, day of the week");
		return false;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool CronExpression::MatchesDay(int iYear, int iMonth, int iDay) const
{
	if(!((this->uMonths >> iMonth) & 1))
	{
		return false;
	}
	const bool bDay = (this->uDays >> iDay) & 1;
	const bool bWeekDay = (this->uWeekDays >> ((DayNumber(iYear, iMonth, iDay) + 4) % 7)) & 1; //1970-01-01 was a Thursday.
	return (this->bAnyDay || this->bAnyWeekDay) ? bDay && bWeekDay : bDay || bWeekDay;
}

bool CronExpression::Matches(const MINUTE *pTime) const
{
	return ((this->uMinutes[pTime->iMinute / 32] >> (pTime->iMinute % 32)) & 1) && ((this->uHours >> pTime->iHour) & 1)
		&& this->MatchesDay(pTime->iYear, pTime->iMonth, pTime->iDay);
}

bool CronExpression::Next(const MINUTE *pFrom, MINUTE *pOut) const
{
	MINUTE Time = *pFrom;
	Time.iMinute++; //It can be 60 now, then the loop goes on to the next hour.
	for(uint uDay = 0; uDay < SEARCH_DAYS && !this->bStartup; uDay++)
	{
		if(this->MatchesDay(Time.iYear, Time.iMonth, Time.iDay))
		{
			for(; Time.iHour < 24; Time.iHour++, Time.iMinute = 0)
			{
				for(; Time.iMinute < 60; Time.iMinute++)
				{
					if(this->Matches(&Time))
					{
						*pOut = Time;
						return true;
					}
				}
			}
		}
		Time.iHour = 0;
		Time.iMinute = 0;
		if(++Time.iDay > DaysInMonth(Time.iYear, Time.iMonth))
		{
			Time.iDay = 1;
			if(++Time.iMonth > 12)
			{
				Time.iMonth = 1;
				Time.iYear++;
			}
		}
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
