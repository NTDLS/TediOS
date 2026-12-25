////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BATCHFILE_CPP_
#define _BATCHFILE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See BatchFile.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/Application/API.h"

#include "BatchFile.h"

#define SYSTEM_NAME		"TediOS"				//%OS%
#define TEMP_DIRECTORY	"AppData\\Shell\\Temp"	//%TEMP%, on the disk that TediOS started from, or on C:.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

SavedVariables::SavedVariables(SavedVariables *pPrevious)
{
	this->pPrevious = pPrevious;
	this->uCount = 0;
	while(char *sVariable = GetEnvAt(this->uCount))
	{
		free(sVariable);
		this->uCount++;
	}
	this->psVariables = (char **)calloc(this->uCount + 1, sizeof(char *));
	for(uint uVariable = 0; this->psVariables && uVariable < this->uCount; uVariable++)
	{
		this->psVariables[uVariable] = GetEnvAt(uVariable);
	}
	snprintf(this->sDirectory, sizeof(this->sDirectory), "%s", GetCurrentDirectory());
}

SavedVariables::~SavedVariables(void)
{
	for(uint uVariable = 0; this->psVariables && uVariable < this->uCount; uVariable++)
	{
		free(this->psVariables[uVariable]);
	}
	free(this->psVariables);
}

//Sets "NAME=value", or removes the variable.
static void SetVariable(char *sVariable, bool bRemove)
{
	const int iEquals = IndexOf(sVariable, '=');
	if(iEquals > 0)
	{
		sVariable[iEquals] = '\0';
		(void)SetEnv(sVariable, bRemove ? "" : sVariable + iEquals + 1);
		sVariable[iEquals] = '=';
	}
}

void SavedVariables::Restore(void)
{
	if(!this->psVariables)
	{
		return;
	}
	//Removes all: then they are in the same order again.
	while(char *sVariable = GetEnvAt(0))
	{
		SetVariable(sVariable, true);
		free(sVariable);
	}
	for(uint uVariable = 0; uVariable < this->uCount; uVariable++)
	{
		if(this->psVariables[uVariable])
		{
			SetVariable(this->psVariables[uVariable], false);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

BatchFile::BatchFile(BatchFile *pCaller)
{
	this->pCaller = pCaller;
	this->uCalls = pCaller ? pCaller->uCalls + 1 : 1;
	this->sPos = "";
	this->sFile = NULL;
	this->sText = "";
	this->sPath[0] = '\0';
	this->psArguments = NULL;
	this->uArguments = 0;
	this->sAll = NULL;
	this->pSaved = NULL;
}

BatchFile::~BatchFile(void)
{
	while(this->RestoreVariables());
	for(uint uArgument = 0; uArgument < this->uArguments; uArgument++)
	{
		free(this->psArguments[uArgument]);
	}
	free(this->psArguments);
	free(this->sAll);
	free(this->sFile);
}

bool BatchFile::Load(const char *sPath, const char *sName, const char *sArguments)
{
	SYSFILEINFO Info;
	File Input;
	if(!FileSystem::GetFileInfo(sPath, &Info) || Info.uSize > BATCH_MAX_SIZE || !Input.Open(sPath, FILE_READ))
	{
		return false;
	}
	this->sFile = (char *)malloc((uint)Info.uSize + 1);
	const uint uRead = this->sFile ? Input.Read(this->sFile, (uint)Info.uSize) : FILE_ERROR;
	if(uRead == FILE_ERROR)
	{
		return false;
	}
	this->sFile[uRead] = '\0';
	this->sText = this->sFile;
	this->sPos = this->sFile;
	snprintf(this->sPath, sizeof(this->sPath), "%s", sPath);
	this->SetArguments(sName, sArguments);
	return true;
}

void BatchFile::CallLabel(const char *sName, const char *sArguments)
{
	this->sText = this->pCaller->sText;
	strcpy(this->sPath, this->pCaller->sPath);
	this->SetArguments(sName, sArguments);
}

void BatchFile::AddArgument(const char *pText, uint uLength)
{
	char **psMore = (char **)realloc(this->psArguments, (this->uArguments + 1) * sizeof(char *));
	char *sArgument = psMore ? (char *)malloc(uLength + 1) : NULL;
	this->psArguments = psMore ? psMore : this->psArguments;
	if(sArgument)
	{
		memcpy(sArgument, pText, uLength);
		sArgument[uLength] = '\0';
		this->psArguments[this->uArguments++] = sArgument;
	}
}

static bool IsSeparator(char cChar)
{
	return cChar == ' ' || cChar == '\t' || cChar == ',' || cChar == ';' || cChar == '=';
}

//They keep their quotes: "%~1" is without them.
void BatchFile::SetArguments(const char *sName, const char *sArguments)
{
	this->sAll = DuplicateText(sArguments);
	this->AddArgument(sName, strlen(sName));
	while(*sArguments)
	{
		if(IsSeparator(*sArguments))
		{
			sArguments++;
			continue;
		}
		const char *sStart = sArguments;
		bool bQuotes = false;
		while(*sArguments && (bQuotes || !IsSeparator(*sArguments)))
		{
			bQuotes = (*sArguments == '"') ? !bQuotes : bQuotes;
			sArguments++;
		}
		this->AddArgument(sStart, sArguments - sStart);
	}
}

void BatchFile::Shift(void)
{
	if(this->uArguments)
	{
		free(this->psArguments[0]);
		this->uArguments--;
		memmove(this->psArguments, this->psArguments + 1, this->uArguments * sizeof(char *));
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const char *BatchFile::FindLabel(const char *sName) const
{
	sName += (*sName == ':') ? 1 : 0;
	uint uLength = 0;
	while(sName[uLength] && sName[uLength] != ' ' && sName[uLength] != '\t')
	{
		uLength++;
	}
	const char *sLine = this->sText;
	while(*sLine)
	{
		const char *sChar = sLine;
		while(*sChar == ' ' || *sChar == '\t')
		{
			sChar++;
		}
		bool bFound = false;
		if(*sChar == ':')
		{
			const char cEnd = strnicmp(sChar + 1, sName, uLength) == 0 ? sChar[1 + uLength] : 'x';
			bFound = uLength && (cEnd == '\0' || cEnd == ' ' || cEnd == '\t' || cEnd == '\r' || cEnd == '\n');
		}
		while(*sLine && *sLine != '\n')
		{
			sLine++;
		}
		sLine += *sLine ? 1 : 0;
		if(bFound)
		{
			return sLine;
		}
	}
	return (uLength == 3 && strnicmp(sName, "EOF", 3) == 0) ? sLine : NULL;
}

uint BatchFile::LineOf(const char *sPosition) const
{
	uint uLine = 1;
	for(const char *sChar = this->sText; *sChar && sChar < sPosition; sChar++)
	{
		uLine += (*sChar == '\n') ? 1 : 0;
	}
	return uLine;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void BatchFile::SaveVariables(void)
{
	this->pSaved = new SavedVariables(this->pSaved);
}

bool BatchFile::RestoreVariables(void)
{
	SavedVariables *pLast = this->pSaved;
	if(!pLast)
	{
		return false;
	}
	pLast->Restore();
	if(pLast->Directory()[0])
	{
		(void)SetCurrentDirectory(pLast->Directory());
	}
	this->pSaved = pLast->pPrevious;
	delete pLast;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Variables::Unquote(char *sText)
{
	char *sOut = sText;
	for(const char *sChar = sText; *sChar; sChar++)
	{
		if(*sChar != '"')
		{
			*sOut++ = *sChar;
		}
	}
	*sOut = '\0';
}

//The directory for temporary files. It is made when it is used the first time. False if no disk can have it.
static bool GetTemporaryDirectory(char *sOut, uint uMaxSize)
{
	const char cDisks[2] = { FileSystem::GetBootDisk(), 'C' };
	for(uint uTry = 0; uTry < 2; uTry++)
	{
		if(!cDisks[uTry])
		{
			continue;
		}
		snprintf(sOut, uMaxSize, "%c:\\%s", cDisks[uTry], TEMP_DIRECTORY);
		for(uint uChar = 3; ; uChar++)
		{
			const char cChar = sOut[uChar];
			if(cChar == '\\' || cChar == '\0')
			{
				sOut[uChar] = '\0';
				(void)FileSystem::CreateDirectory(sOut); //It can be there.
				sOut[uChar] = cChar;
			}
			if(cChar == '\0')
			{
				break;
			}
		}
		SYSFILEINFO Info;
		if(FileSystem::GetFileInfo(sOut, &Info) && (Info.uAttributes & FILEATTRIB_DIRECTORY))
		{
			return true;
		}
	}
	return false;
}

char *Variables::Get(const char *sName, int iErrorLevel)
{
	char *sValue = GetEnv(sName);
	if(sValue)
	{
		return sValue;
	}
	char sText[APPLICATION_MAX_PATH];
	if(strcmpi(sName, "ERRORLEVEL") == 0)
	{
		snprintf(sText, sizeof(sText), "%d", iErrorLevel);
	}
	else if(strcmpi(sName, "CD") == 0)
	{
		snprintf(sText, sizeof(sText), "%s", GetCurrentDirectory());
	}
	else if(strcmpi(sName, "RANDOM") == 0)
	{
		ushort uRandom;
		GetRandomBytes(&uRandom, sizeof(uRandom));
		snprintf(sText, sizeof(sText), "%u", uRandom & 0x7FFF);
	}
	else if(strcmpi(sName, "OS") == 0)
	{
		strcpy(sText, SYSTEM_NAME);
	}
	else if(strcmpi(sName, "TEMP") != 0 || !GetTemporaryDirectory(sText, sizeof(sText)))
	{
		return NULL;
	}
	return DuplicateText(sText);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool IsPart(char cLetter)
{
	return cLetter && IndexOf("FDPNXZfdpnxz", cLetter) >= 0;
}

//"%~dp0": the parts of a path, by their letters. Without letters, only the quotes go.
static void AddParts(TextBuffer *pOut, const char *sValue, const char *pLetters, uint uLetters)
{
	char *sPath = DuplicateText(sValue);
	if(!sPath)
	{
		return;
	}
	//Only the quotes around it, one in the middle is a part of the text.
	const uint uLength = strlen(sPath);
	if(uLength > 1 && sPath[0] == '"' && sPath[uLength - 1] == '"')
	{
		sPath[uLength - 1] = '\0';
		memmove(sPath, sPath + 1, uLength - 1);
	}
	bool bParts[128] = { false };
	bool bAny = false;
	for(uint uLetter = 0; uLetter < uLetters; uLetter++)
	{
		bParts[(byte)ToUpper(pLetters[uLetter])] = true;
		bAny = true;
	}
	char sFull[APPLICATION_MAX_PATH];
	if(!bAny || !sPath[0] || !FullPath(sPath, sFull))
	{
		pOut->Add(sPath);
		free(sPath);
		return;
	}
	const uint uPath = strlen(sPath);
	const bool bDirectory = sPath[uPath - 1] == '\\' || sPath[uPath - 1] == '/';	//"C:\A\" is all directory.
	free(sPath);
	if(bParts['Z'])
	{
		SYSFILEINFO Info;
		char sSize[32];
		snprintf(sSize, sizeof(sSize), "%llu", FileSystem::GetFileInfo(sFull, &Info) ? Info.uSize : 0ull);
		pOut->Add(sSize);
		return;
	}
	const uint uFull = strlen(sFull);
	const uint uName = bDirectory ? uFull : (uint)(LastIndexOf(sFull, '\\') + 1);
	const int iDot = LastIndexOf(sFull, '.');
	const uint uExtension = (iDot >= (int)uName) ? (uint)iDot : uFull;
	const bool bAll = bParts['F'];
	if(bAll || bParts['D'])
	{
		pOut->Add(sFull, 2);
	}
	if(bAll || bParts['P'])
	{
		pOut->Add(sFull + 2, uName - 2);
		if(bDirectory && sFull[uFull - 1] != '\\')
		{
			pOut->Add('\\');
		}
	}
	if(bAll || bParts['N'])
	{
		pOut->Add(sFull + uName, uExtension - uName);
	}
	if(bAll || bParts['X'])
	{
		pOut->Add(sFull + uExtension);
	}
}

//At a "%" in a batch file: an argument, like "%1", "%*" or "%~dp0". Returns how many characters of the text it is, 0 if it is none.
static uint AddArgumentValue(TextBuffer *pOut, const char *sText, const BatchFile *pBatch)
{
	if(sText[1] == '*')
	{
		pOut->Add(pBatch->AllArguments());
		return 2;
	}
	if(sText[1] >= '0' && sText[1] <= '9')
	{
		pOut->Add(pBatch->Argument(sText[1] - '0'));
		return 2;
	}
	if(sText[1] != '~')
	{
		return 0;
	}
	uint uAt = 2;
	while(IsPart(sText[uAt]))
	{
		uAt++;
	}
	if(sText[uAt] < '0' || sText[uAt] > '9')
	{
		return 0;
	}
	//"%~dp0" is where the file is, whatever it was started with. That is also so after calling a label.
	const uint uArgument = sText[uAt] - '0';
	AddParts(pOut, (uArgument == 0 && uAt > 2) ? pBatch->Path() : pBatch->Argument(uArgument), sText + 2, uAt - 2);
	return uAt + 1;
}

//The length of the name in "%NAME%", 0 if this is none.
static uint NameLength(const char *sText)
{
	uint uName = 0;
	while(IsLetterOrDigit(sText[1 + uName]) || sText[1 + uName] == '_')
	{
		uName++;
	}
	return (sText[1 + uName] == '%' && uName < ENV_MAX_NAME) ? uName : 0;
}

//Never NULL for an empty text.
static char *TakeText(TextBuffer *pText)
{
	char *sText = pText->Take();
	return sText ? sText : DuplicateText("");
}

char *Variables::Expand(const char *sText, const BatchFile *pBatch, int iErrorLevel)
{
	TextBuffer Out;
	while(*sText)
	{
		if(*sText != '%')
		{
			Out.Add(*sText++);
			continue;
		}
		if(sText[1] == '%')
		{
			Out.Add('%');
			sText += 2;
			continue;
		}
		const uint uArgument = pBatch ? AddArgumentValue(&Out, sText, pBatch) : 0;
		if(uArgument)
		{
			sText += uArgument;
			continue;
		}
		const uint uName = NameLength(sText);
		if(!uName)
		{
			Out.Add(*sText++);
			continue;
		}
		char sName[ENV_MAX_NAME];
		memcpy(sName, sText + 1, uName);
		sName[uName] = '\0';
		char *sValue = Get(sName, iErrorLevel);
		if(sValue)
		{
			Out.Add(sValue);
			free(sValue);
		}
		sText += uName + 2;
	}
	return TakeText(&Out);
}

char *Variables::ExpandLoops(const char *sText, const LOOPVALUES *pLoops)
{
	TextBuffer Out;
	while(*sText)
	{
		if(*sText != '%')
		{
			Out.Add(*sText++);
			continue;
		}
		if(sText[1] == '~')
		{
			//The last letter that is the variable of a loop: in "%~nxA" that is A.
			uint uVariable = 0;
			for(uint uAt = 2; IsLetter(sText[uAt]); uAt++)
			{
				uVariable = pLoops->sValues[(byte)sText[uAt]] ? uAt : uVariable;
				if(!IsPart(sText[uAt]))
				{
					break;
				}
			}
			if(uVariable)
			{
				AddParts(&Out, pLoops->sValues[(byte)sText[uVariable]], sText + 2, uVariable - 2);
				sText += uVariable + 1;
				continue;
			}
		}
		else if(IsLetter(sText[1]) && pLoops->sValues[(byte)sText[1]])
		{
			Out.Add(pLoops->sValues[(byte)sText[1]]);
			sText += 2;
			continue;
		}
		Out.Add(*sText++);
	}
	return TakeText(&Out);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
