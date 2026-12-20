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
#include "Programs.h"
#include "Preferences.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PREFERENCES_FILE		"System\\Preferences.yaml"
#define PREFERENCES_MAX_FILE	8192
#define DEFAULT_SHORT_TIME		"hh:mm tt"
#define DEFAULT_LONG_TIME		"hh:mm:ss tt"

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

//How often the first character is repeated, at most twice: "hh" is one field, "hhh" is two.
static int FieldLength(const char *sFormat)
{
	return (sFormat[1] == sFormat[0]) ? 2 : 1;
}

void Preferences::FormatTime(const SystemTime *pTime, bool bSeconds, char *sOut, uint uSize) const
{
	const char *sFormat = bSeconds ? this->Get("longTime", DEFAULT_LONG_TIME) : this->Get("shortTime", DEFAULT_SHORT_TIME);
	uint uLength = 0;
	while(*sFormat && uLength + 1 < uSize)
	{
		const int iField = FieldLength(sFormat);
		int iValue;
		switch(*sFormat)
		{
			case 'h': iValue = (pTime->Hour % 12) ? pTime->Hour % 12 : 12; break;
			case 'H': iValue = pTime->Hour; break;
			case 'm': iValue = pTime->Minute; break;
			case 's': iValue = pTime->Second; break;
			default: iValue = -1; break;
		}
		if(iValue >= 0)
		{
			snprintf(sOut + uLength, uSize - uLength, (iField == 2) ? "%02d" : "%d", iValue);
			sFormat += iField;
		}
		else if(sFormat[0] == 't' && sFormat[1] == 't')
		{
			snprintf(sOut + uLength, uSize - uLength, "%s", (pTime->Hour < 12) ? "AM" : "PM");
			sFormat += 2;
		}
		else{
			snprintf(sOut + uLength, uSize - uLength, "%c", *sFormat++);
		}
		uLength += strlen(sOut + uLength);
	}
	sOut[uLength] = '\0';
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
