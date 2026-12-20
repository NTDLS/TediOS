////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_PREFERENCES_CPP_
#define _API_PREFERENCES_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Preferences.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../STDLib.H"
#include "../../String.H"
#include "../../sprintf.H"
#include "File.h"
#include "FileSystem.h"
#include "Applications.h"
#include "Time.h"
#include "Preferences.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PREFERENCES_FILE		"System\\Preferences.yaml"
#define PREFERENCES_MAX_FILE	8192
#define DEFAULT_SHORT_TIME		"hh:mm tt"
#define DEFAULT_LONG_TIME		"hh:mm:ss tt"
#define DEFAULT_SHORT_DATE		"yyyy-MM-dd"
#define DEFAULT_LONG_DATE		"dddd, MMMM d, yyyy"

static const char * const gDays[] = { "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" };
static const char * const gMonths[] = { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October",
	"November", "December" };

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Preferences::Preferences(void)
{
	this->sPath[0] = '\0';
	this->uFileSize = 0;
	memset(&this->Modified, 0, sizeof(this->Modified));
	this->iCount = 0;
	this->Refresh();
}

bool Preferences::Refresh(void)
{
	SYSFILEINFO Info;
	if(!this->sPath[0] || !FileSystem::GetFileInfo(this->sPath, &Info))
	{
		if(!FindSystemFile(PREFERENCES_FILE, this->sPath) || !FileSystem::GetFileInfo(this->sPath, &Info))
		{
			const bool bHad = this->iCount > 0;
			this->sPath[0] = '\0';
			this->uFileSize = 0;
			memset(&this->Modified, 0, sizeof(this->Modified));
			this->iCount = 0;
			return bHad;
		}
	}
	if(Info.uSize == this->uFileSize && memcmp(&Info.Modified, &this->Modified, sizeof(this->Modified)) == 0)
	{
		return false;
	}
	this->uFileSize = Info.uSize;
	this->Modified = Info.Modified;
	this->Load();
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static char *SkipSpaces(char *sText)
{
	while(*sText == ' ' || *sText == '\t')
	{
		sText++;
	}
	return sText;
}

//Keeps "name: value", also with the value in quotes and with a # comment after it.
void Preferences::AddLine(char *sLine)
{
	char *pColon = sLine;
	while(*pColon && *pColon != ':' && *pColon != '#')
	{
		pColon++;
	}
	if(*pColon != ':' || this->iCount == PREFERENCES_MAX_VALUES)
	{
		return;
	}
	*pColon = '\0';
	char *pValue = SkipSpaces(pColon + 1);
	char *pEnd = pValue;
	if(*pValue == '"' || *pValue == '\'')
	{
		const char cQuote = *pValue++;
		pEnd = pValue;
		while(*pEnd && *pEnd != cQuote)
		{
			pEnd++;
		}
	}
	else{
		while(*pEnd && !(*pEnd == '#' && (pEnd[-1] == ' ' || pEnd[-1] == '\t')))
		{
			pEnd++;
		}
		while(pEnd > pValue && (pEnd[-1] == ' ' || pEnd[-1] == '\t' || pEnd[-1] == '\r'))
		{
			pEnd--;
		}
	}
	*pEnd = '\0';

	if(*sLine && strlen(sLine) < PREFERENCES_NAME_SIZE && strlen(pValue) < PREFERENCES_VALUE_SIZE)
	{
		strcpy(this->Values[this->iCount].sName, sLine);
		strcpy(this->Values[this->iCount].sValue, pValue);
		this->iCount++;
	}
}

void Preferences::Load(void)
{
	this->iCount = 0;
	File Input(this->sPath, FILE_READ);
	if(!Input.IsOpen())
	{
		return;
	}
	char *sText = new char[PREFERENCES_MAX_FILE + 1];
	const uint uRead = Input.Read(sText, PREFERENCES_MAX_FILE);
	sText[(uRead == FILE_ERROR) ? 0 : uRead] = '\0';
	for(char *pLine = sText; *pLine;)
	{
		char *pEnd = pLine;
		while(*pEnd && *pEnd != '\n')
		{
			pEnd++;
		}
		char *pNext = *pEnd ? pEnd + 1 : pEnd;
		*pEnd = '\0';
		this->AddLine(pLine);
		pLine = pNext;
	}
	delete [] sText;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const char *Preferences::Get(const char *sName, const char *sDefault) const
{
	for(int iValue = 0; iValue < this->iCount; iValue++)
	{
		if(strcmp(this->Values[iValue].sName, sName) == 0)
		{
			return this->Values[iValue].sValue[0] ? this->Values[iValue].sValue : sDefault;
		}
	}
	return sDefault;
}

int Preferences::GetInt(const char *sName, int iDefault, int iMin, int iMax) const
{
	const char *sValue = this->Get(sName, "");
	const bool bMinus = (*sValue == '-');
	sValue += bMinus ? 1 : 0;
	const uint uLength = strlen(sValue);
	for(uint uChar = 0; uChar < uLength; uChar++)
	{
		if(sValue[uChar] < '0' || sValue[uChar] > '9')
		{
			return iDefault;
		}
	}
	if(uLength == 0 || uLength > 9)
	{
		return iDefault;
	}
	const int iValue = bMinus ? -atoi(sValue) : atoi(sValue);
	return (iValue < iMin || iValue > iMax) ? iDefault : iValue;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Makes the text for a format as in C#. The letters of a date are only letters without pDate, and those of a time without pTime.
//	What is between two ' is copied, so that it can have those letters.
void Preferences::Format(const char *sFormat, const SystemDate *pDate, const SystemTime *pTime, char *sOut, uint uSize)
{
	uint uLength = 0;
	bool bQuoted = false;
	sOut[0] = '\0';
	while(*sFormat && uLength + 1 < uSize)
	{
		const char cField = *sFormat;
		if(cField == '\'')
		{
			bQuoted = !bQuoted;
			sFormat++;
			continue;
		}

		//At most 4 characters are one field in a date, and 2 in a time: "hhh" is "hh" and "h".
		const bool bDate = !bQuoted && pDate && (cField == 'y' || cField == 'M' || cField == 'd');
		const bool bTime = !bQuoted && pTime && (cField == 'h' || cField == 'H' || cField == 'm' || cField == 's');
		const uint uMost = bDate ? 4 : bTime ? 2 : 1;
		uint uField = 1;
		while(uField < uMost && sFormat[uField] == cField)
		{
			uField++;
		}

		const char *sName = NULL;
		int iValue = -1;
		switch((bDate || bTime) ? cField : '\0')
		{
			case 'h': iValue = (pTime->Hour % 12) ? pTime->Hour % 12 : 12; break;
			case 'H': iValue = pTime->Hour; break;
			case 'm': iValue = pTime->Minute; break;
			case 's': iValue = pTime->Second; break;
			case 'y': iValue = (uField <= 2) ? pDate->Year % 100 : pDate->Year; break;
			case 'M':
				iValue = pDate->Month;
				sName = (uField >= 3) ? gMonths[(uint)(pDate->Month - 1) % 12] : NULL;
				break;
			case 'd':
				iValue = pDate->Date;
				sName = (uField >= 3) ? gDays[(uint)pDate->Day % 7] : NULL;
				break;
		}

		char *sEnd = sOut + uLength;
		const uint uLeft = uSize - uLength;
		if(sName)
		{
			snprintf(sEnd, uLeft, "%s", sName);
			if(uField == 3 && uLeft > 3)
			{
				sEnd[3] = '\0';
			}
		}
		else if(iValue >= 0)
		{
			snprintf(sEnd, uLeft, (uField == 1) ? "%d" : (uField == 2) ? "%02d" : "%04d", iValue);
		}
		else if(!bQuoted && pTime && sFormat[0] == 't' && sFormat[1] == 't')
		{
			snprintf(sEnd, uLeft, "%s", (pTime->Hour < 12) ? "AM" : "PM");
			uField = 2;
		}
		else{
			snprintf(sEnd, uLeft, "%c", cField);
		}
		sFormat += uField;
		uLength += strlen(sEnd);
	}
}

void Preferences::FormatTime(const SystemTime *pTime, bool bSeconds, char *sOut, uint uSize) const
{
	Format(bSeconds ? this->Get("longTime", DEFAULT_LONG_TIME) : this->Get("shortTime", DEFAULT_SHORT_TIME), NULL, pTime, sOut, uSize);
}

void Preferences::FormatDate(const SystemDate *pDate, bool bLong, char *sOut, uint uSize) const
{
	Format(bLong ? this->Get("longDate", DEFAULT_LONG_DATE) : this->Get("shortDate", DEFAULT_SHORT_DATE), pDate, NULL, sOut, uSize);
}

void Preferences::FormatFileTime(const SYSFILETIME *pTime, char *sOut, uint uSize) const
{
	sOut[0] = '\0';
	if(!pTime->uYear)
	{
		return;
	}
	const int iDay = (DayNumber(pTime->uYear, pTime->uMonth, pTime->uDay) + 4) % 7; //1970-01-01 was a Thursday.
	const SystemDate Date = { pTime->uYear, pTime->uMonth, pTime->uDay, iDay };
	const SystemTime Time = { pTime->uHour, pTime->uMinute, pTime->uSecond };
	this->FormatDate(&Date, false, sOut, uSize);
	const uint uLength = strlen(sOut);
	if(uLength + 2 < uSize)
	{
		sOut[uLength] = ' ';
		this->FormatTime(&Time, false, sOut + uLength + 1, uSize - uLength - 1);
	}
}

uint Preferences::FileTimeWidth(void) const
{
	const SYSFILETIME Longest = { 2026, 9, 30, 22, 59, 59, 0 }; //A Wednesday in September: the longest names, and only two digits.
	char sText[PREFERENCES_TEXT_SIZE];
	this->FormatFileTime(&Longest, sText, sizeof(sText));
	return strlen(sText);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The time zone.

//The first Sunday from this day on, as a day number.
static int SundayFrom(int iYear, int iMonth, int iDay)
{
	const int iFirst = DayNumber(iYear, iMonth, iDay);
	return iFirst + (7 - (iFirst + 4) % 7) % 7;
}

//"-05:00", "+5:30" or "-5" in minutes, 0 if it is something else.
static int ParseOffset(const char *sText)
{
	const bool bMinus = (*sText == '-');
	sText += (*sText == '-' || *sText == '+') ? 1 : 0;
	int iParts[2] = { 0, 0 };
	uint uPart = 0;
	uint uDigits = 0;
	for(; *sText; sText++)
	{
		if(*sText == ':' && uPart == 0 && uDigits > 0)
		{
			uPart = 1;
			uDigits = 0;
		}
		else if(*sText >= '0' && *sText <= '9' && uDigits++ < 2)
		{
			iParts[uPart] = iParts[uPart] * 10 + (*sText - '0');
		}
		else{
			return 0;
		}
	}
	if(uDigits == 0 || iParts[0] > 14 || iParts[1] > 59)
	{
		return 0;
	}
	const int iMinutes = iParts[0] * 60 + iParts[1];
	return bMinus ? -iMinutes : iMinutes;
}

int Preferences::UtcOffset(uint uTime) const
{
	const int iOffset = ParseOffset(this->Get("timeZone", ""));
	const char *sSummer = this->Get("summerTime", "none");
	const bool bAmerica = (strcmpi(sSummer, "us") == 0);
	if(!bAmerica && strcmpi(sSummer, "eu") != 0)
	{
		return iOffset;
	}

	//America changes at 2:00 of each zone, which is 1:00 in winter time when the summer ends. Europe changes everywhere at 1:00 UTC.
	const int iMinute = (int)(uTime / 60) + (bAmerica ? iOffset : 0);
	SystemDate Date;
	DateOfDay(iMinute / 1440, &Date);
	const int iStart = bAmerica ? SundayFrom(Date.Year, 3, 8) * 1440 + 120 : SundayFrom(Date.Year, 3, 25) * 1440 + 60;
	const int iEnd = (bAmerica ? SundayFrom(Date.Year, 11, 1) : SundayFrom(Date.Year, 10, 25)) * 1440 + 60;
	return iOffset + ((iMinute >= iStart && iMinute < iEnd) ? 60 : 0);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
