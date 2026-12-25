////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_SETTINGSFILE_CPP_
#define _API_SETTINGSFILE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of SettingsFile.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../STDLib.H"
#include "../../String.H"
#include "File.h"
#include "FileSystem.h"
#include "SettingsFile.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Where the parts of a line are.
typedef struct _tag_Settings_Line {
	char *pColon;		//NULL if the line has no setting.
	char *pValue;		//With its quotes.
	char *pValueEnd;
	bool bQuoted;
	char *pNext;		//The line after it.
} SETTINGSLINE;

static void ParseLine(char *pLine, SETTINGSLINE *pOut)
{
	char *pEnd = pLine;
	while(*pEnd && *pEnd != '\n')
	{
		pEnd++;
	}
	pOut->pNext = *pEnd ? pEnd + 1 : pEnd;
	pOut->pColon = NULL;

	char *pColon = pLine;
	while(pColon < pEnd && *pColon != ':' && *pColon != '#')
	{
		pColon++;
	}
	if(pColon == pEnd || *pColon != ':' || pColon == pLine)
	{
		return;
	}
	char *pValue = pColon + 1;
	while(pValue < pEnd && (*pValue == ' ' || *pValue == '\t'))
	{
		pValue++;
	}
	char *pValueEnd = pValue;
	pOut->bQuoted = false;
	if(pValue < pEnd && (*pValue == '"' || *pValue == '\''))
	{
		pValueEnd++;
		while(pValueEnd < pEnd && *pValueEnd != *pValue)
		{
			pValueEnd++;
		}
		pOut->bQuoted = pValueEnd < pEnd;
		pValueEnd += pOut->bQuoted ? 1 : 0;
	}
	if(!pOut->bQuoted)
	{
		pValueEnd = pValue;
		while(pValueEnd < pEnd && !(*pValueEnd == '#' && (pValueEnd[-1] == ' ' || pValueEnd[-1] == '\t')))
		{
			pValueEnd++;
		}
		while(pValueEnd > pValue && (pValueEnd[-1] == ' ' || pValueEnd[-1] == '\t' || pValueEnd[-1] == '\r'))
		{
			pValueEnd--;
		}
	}
	pOut->pColon = pColon;
	pOut->pValue = pValue;
	pOut->pValueEnd = pValueEnd;
}

char *SettingsFile::Read(const char *sPath)
{
	File Input(sPath, FILE_READ);
	if(!Input.IsOpen() || Input.Size() > SETTINGSFILE_MAX_BYTES)
	{
		return NULL;
	}
	const uint uBytes = (uint)Input.Size();
	char *sText = new char[uBytes + 1];
	if(Input.Read(sText, uBytes) != uBytes)
	{
		delete [] sText;
		return NULL;
	}
	sText[uBytes] = '\0';
	return sText;
}

bool SettingsFile::Next(char **psText, char **psName, char **psValue)
{
	while(**psText)
	{
		char *pLine = *psText;
		SETTINGSLINE Line;
		ParseLine(pLine, &Line);
		*psText = Line.pNext;
		if(Line.pColon)
		{
			*Line.pColon = '\0';
			*(Line.bQuoted ? Line.pValueEnd - 1 : Line.pValueEnd) = '\0';
			*psName = pLine;
			*psValue = Line.bQuoted ? Line.pValue + 1 : Line.pValue;
			return true;
		}
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A value that would be read as something else needs quotes.
static bool NeedsQuotes(const char *sValue)
{
	return IndexOf(sValue, '#') >= 0 || *sValue == '"' || *sValue == '\'' || *sValue == ' ';
}

//The text with another value for this name, which replaces sText. The one that it had is deleted.
static char *ChangeValue(char *sText, const char *sName, const char *sValue)
{
	const uint uName = strlen(sName);
	const uint uLength = strlen(sText);
	char *pLine = sText;
	SETTINGSLINE Line;
	bool bFound = false;
	while(*pLine && !bFound)
	{
		ParseLine(pLine, &Line);
		bFound = Line.pColon && (uint)(Line.pColon - pLine) == uName && strncmp(pLine, sName, uName) == 0;
		pLine = Line.pNext;
	}

	const char *sQuote = !NeedsQuotes(sValue) ? "" : (IndexOf(sValue, '"') >= 0) ? "'" : "\"";
	char *sNew = new char[uLength + uName + strlen(sValue) + 12];
	if(bFound)
	{
		const uint uBefore = Line.pValue - sText;
		memcpy(sNew, sText, uBefore);
		sNew[uBefore] = '\0';
		strcat(sNew, (Line.pValue[-1] == ':') ? " " : "");
		strcat(sNew, sQuote);
		strcat(sNew, sValue);
		strcat(sNew, sQuote);
		strcat(sNew, (*Line.pValueEnd == '#') ? " " : "");
		strcat(sNew, Line.pValueEnd);
	}
	else{
		strcpy(sNew, sText);
		strcat(sNew, (uLength > 0 && sText[uLength - 1] != '\n') ? "\r\n" : "");
		strcat(sNew, sName);
		strcat(sNew, ": ");
		strcat(sNew, sQuote);
		strcat(sNew, sValue);
		strcat(sNew, sQuote);
		strcat(sNew, "\r\n");
	}
	delete [] sText;
	return sNew;
}

bool SettingsFile::Write(const char *sPath, const SETTING *pSettings, uint uCount)
{
	SYSFILEINFO Info;
	char *sText = Read(sPath);
	if(!sText)
	{
		if(FileSystem::GetFileInfo(sPath, &Info))
		{
			return false; //What it has would be lost.
		}
		sText = new char[1];
		sText[0] = '\0';
	}
	for(uint uSetting = 0; uSetting < uCount; uSetting++)
	{
		sText = ChangeValue(sText, pSettings[uSetting].sName, pSettings[uSetting].sValue);
	}

	//First to a temporary file: if the disk is full or the power goes out, the old file is still there.
	char sTemporary[APPLICATION_MAX_PATH];
	bool bWritten = FileSystem::MakeTemporary(sPath, sTemporary);
	if(bWritten)
	{
		const uint uBytes = strlen(sText);
		File Output(sTemporary, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE);
		bWritten = Output.IsOpen() && Output.Write(sText, uBytes) == uBytes;
		if(!bWritten)
		{
			const bool bOpen = Output.IsOpen();
			Output.Close();
			if(bOpen)
			{
				FileSystem::DeleteFile(sTemporary);
			}
		}
	}
	delete [] sText;
	return bWritten && FileSystem::Replace(sTemporary, sPath);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SettingsFile::ParseColor(const char *sText, uint *pColor)
{
	sText += (*sText == '#') ? 1 : 0;
	uint uColor = 0;
	for(uint uChar = 0; uChar < 6; uChar++)
	{
		const char cDigit = sText[uChar];
		const char cLetter = cDigit | 0x20;
		if(cDigit >= '0' && cDigit <= '9')
		{
			uColor = uColor * 16 + (cDigit - '0');
		}
		else if(cLetter >= 'a' && cLetter <= 'f')
		{
			uColor = uColor * 16 + (cLetter - 'a' + 10);
		}
		else{
			return false;
		}
	}
	if(sText[6])
	{
		return false;
	}
	*pColor = uColor;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
