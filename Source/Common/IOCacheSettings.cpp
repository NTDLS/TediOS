////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _IOCACHESETTINGS_CPP_
#define _IOCACHESETTINGS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See IOCacheSettings.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "STDLib.H"
#include "String.H"
#include "IOCacheSettings.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define IOCACHE_FILE_FLUSH		2000

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Cuts off the spaces at both ends, and the quotes around the rest.
static char *Clean(char *sText)
{
	while(*sText == ' ' || *sText == '\t')
	{
		sText++;
	}
	char *pEnd = sText + strlen(sText);
	while(pEnd > sText && (pEnd[-1] == ' ' || pEnd[-1] == '\t' || pEnd[-1] == '\r'))
	{
		pEnd--;
	}
	if(pEnd - sText >= 2 && (*sText == '"' || *sText == '\'') && pEnd[-1] == *sText)
	{
		sText++;
		pEnd--;
	}
	*pEnd = '\0';
	return sText;
}

//A whole number. False if there is anything else in the text.
static bool ParseNumber(const char *sText, uint *pOut)
{
	*pOut = 0;
	if(!*sText)
	{
		return false;
	}
	for(; *sText; sText++)
	{
		if(*sText < '0' || *sText > '9' || *pOut > 100000000)
		{
			return false;
		}
		*pOut = *pOut * 10 + (uint)(*sText - '0');
	}
	return true;
}

//Seconds like 2 or 0.25, as milliseconds. False if it is not such a number.
static bool ParseSeconds(char *sText, uint *pOut)
{
	char *pDot = sText;
	while(*pDot && *pDot != '.')
	{
		pDot++;
	}
	uint uMilliseconds = 0;
	const bool bDot = *pDot != '\0';
	if(bDot)
	{
		*pDot = '\0';
		uint uDigits = 0;
		for(const char *pDigit = pDot + 1; *pDigit; pDigit++, uDigits++)
		{
			if(*pDigit < '0' || *pDigit > '9')
			{
				return false;
			}
			if(uDigits < 3)
			{
				uMilliseconds += (uint)(*pDigit - '0') * (uDigits == 0 ? 100 : uDigits == 1 ? 10 : 1);
			}
		}
	}
	uint uSeconds = 0;
	if(*sText ? !ParseNumber(sText, &uSeconds) : !bDot)
	{
		return false;
	}
	if(uSeconds > 3600)
	{
		return false;
	}
	*pOut = uSeconds * 1000 + uMilliseconds;
	return true;
}

//Adds one drive letter, like D or D:. The error, or NULL.
static const char *AddLetter(char *sText, SYSIOCACHESETTINGS *pSettings)
{
	sText = Clean(sText);
	const uint uLength = strlen(sText);
	const char cLetter = (char)(sText[0] & ~0x20);
	if(!(uLength == 1 || (uLength == 2 && sText[1] == ':')) || cLetter < 'A' || cLetter > 'Z')
	{
		return "this is not a drive letter like D:";
	}
	const uint uCount = strlen(pSettings->sExclude);
	for(uint u = 0; u < uCount; u++)
	{
		if(pSettings->sExclude[u] == cLetter)
		{
			return NULL;
		}
	}
	if(uCount + 1 >= IOCACHE_LETTERS)
	{
		return "there are too many drive letters";
	}
	pSettings->sExclude[uCount] = cLetter;
	pSettings->sExclude[uCount + 1] = '\0';
	return NULL;
}

//The letters of "exclude: D:" or "exclude: [D:, E:]". The error, or NULL.
static const char *AddLetters(char *sText, SYSIOCACHESETTINGS *pSettings)
{
	const uint uLength = strlen(sText);
	if(*sText == '[')
	{
		if(sText[uLength - 1] != ']')
		{
			return "the ] at the end is missing";
		}
		sText[uLength - 1] = '\0';
		sText = Clean(sText + 1);
	}
	while(sText && *Clean(sText))
	{
		char *pNext = sText;
		while(*pNext && *pNext != ',')
		{
			pNext++;
		}
		char *pRest = *pNext ? pNext + 1 : NULL;
		*pNext = '\0';
		const char *sError = AddLetter(sText, pSettings);
		if(sError)
		{
			return sError;
		}
		sText = pRest;
	}
	return NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void DefaultIOCacheSettings(SYSIOCACHESETTINGS *pOut)
{
	memset(pOut, 0, sizeof(SYSIOCACHESETTINGS));
	pOut->bEnabled = true;
	pOut->uMegabytes = 0; //The kernel chooses it.
	pOut->uFlushAfter = IOCACHE_FILE_FLUSH;
}

bool ParseIOCacheSettings(char *sText, IOCACHEFILE *pOut)
{
	memset(pOut, 0, sizeof(IOCACHEFILE));
	SYSIOCACHESETTINGS *pSettings = &pOut->Settings;
	DefaultIOCacheSettings(pSettings);
	const char *sError = NULL;
	uint uLine = 0;
	bool bList = false; //After "exclude:", for lines with "- D:".

	if(sText[0] == '\xEF' && sText[1] == '\xBB' && sText[2] == '\xBF')
	{
		sText += 3; //What some editors write in front.
	}
	while(sText && !sError)
	{
		char *sLine = sText;
		while(*sText && *sText != '\n')
		{
			sText++;
		}
		char *pNext = *sText ? sText + 1 : NULL;
		*sText = '\0';
		sText = pNext;
		uLine++;

		for(char *pComment = sLine; *pComment; pComment++)
		{
			if(*pComment == '#' && (pComment == sLine || pComment[-1] == ' ' || pComment[-1] == '\t'))
			{
				*pComment = '\0';
				break;
			}
		}
		sLine = Clean(sLine);
		if(!*sLine || strcmp(sLine, "---") == 0)
		{
			continue;
		}
		if(*sLine == '-')
		{
			sError = bList ? AddLetter(sLine + 1, pSettings) : "only exclude has a list";
			continue;
		}
		bList = false;

		char *pColon = sLine;
		while(*pColon && *pColon != ':')
		{
			pColon++;
		}
		if(!*pColon)
		{
			sError = "a line is a name, a colon and a value";
			continue;
		}
		*pColon = '\0';
		const char *sName = Clean(sLine);
		char *sValue = Clean(pColon + 1);
		if(strcmpi(sName, "enabled") == 0)
		{
			pSettings->bEnabled = strcmpi(sValue, "true") == 0 || strcmpi(sValue, "yes") == 0 || strcmpi(sValue, "on") == 0;
			if(!pSettings->bEnabled && strcmpi(sValue, "false") != 0 && strcmpi(sValue, "no") != 0 && strcmpi(sValue, "off") != 0)
			{
				sError = "enabled is true or false";
			}
		}
		else if(strcmpi(sName, "size") == 0)
		{
			if(strcmpi(sValue, "auto") == 0)
			{
				pSettings->uMegabytes = 0;
			}
			else if(!ParseNumber(sValue, &pSettings->uMegabytes) || pSettings->uMegabytes < 1 || pSettings->uMegabytes > IOCACHE_MAX_MB)
			{
				sError = "size is the memory in MB, from 1 to 1024, or auto";
			}
		}
		else if(strcmpi(sName, "flushAfter") == 0)
		{
			if(!ParseSeconds(sValue, &pSettings->uFlushAfter))
			{
				sError = "flushAfter is seconds, like 2 or 0.5, at most 3600";
			}
		}
		else if(strcmpi(sName, "exclude") == 0)
		{
			bList = !*sValue;
			sError = AddLetters(sValue, pSettings);
		}
		else{
			sError = "this is not a setting of the cache";
		}
	}
	if(sError)
	{
		pOut->sError = sError;
		pOut->uErrorLine = uLine;
		DefaultIOCacheSettings(pSettings);
		return false;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
