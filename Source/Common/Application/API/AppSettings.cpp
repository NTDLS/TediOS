////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_APPSETTINGS_CPP_
#define _API_APPSETTINGS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of AppSettings.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../STDLib.H"
#include "../../String.H"
#include "../../sprintf.H"
#include "File.h"
#include "FileSystem.h"
#include "Applications.h"
#include "AppSettings.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define APPSETTINGS_MAX_FILE	4096

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Reads what the application saved the last time. The first time there is no file, and it starts empty.
AppSettings::AppSettings(const char *sApplicationName)
{
	GetPath(sApplicationName, "", this->sDirectory);
	this->sDirectory[strlen(this->sDirectory) - 1] = '\0'; //Without the last backslash.
	GetPath(sApplicationName, "Settings.yaml", this->sPath);
	this->iCount = 0;
	this->Load();
}

//The complete path of a file in AppData\<application>, on the disk that the application was started from. The file does not have to exist.
void AppSettings::GetPath(const char *sApplicationName, const char *sFile, char *sOut)
{
	//The disk is the one of the application: "C:" of "C:\Apps\Snake.bxe".
	const char *sApplication = GetApplicationPath();
	const char cDisk = (sApplication && sApplication[0] && sApplication[1] == ':') ? sApplication[0] : 'C';
	snprintf(sOut, APPLICATION_MAX_PATH, "%c:\\AppData\\%s\\%s", cDisk, sApplicationName, sFile);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Where the value with this name is in Values, -1 if there is none. Names are compared with case.
int AppSettings::Find(const char *sName) const
{
	for(int iValue = 0; iValue < this->iCount; iValue++)
	{
		if(strcmp(this->Values[iValue].sName, sName) == 0)
		{
			return iValue;
		}
	}
	return -1;
}

//The value with this name, or iDefault if it was never set: an application does not have to check if it runs for the first time.
int AppSettings::Get(const char *sName, int iDefault) const
{
	const char *sText = this->GetText(sName, NULL);
	if(!sText)
	{
		return iDefault;
	}
	return (*sText == '-') ? -atoi(sText + 1) : atoi(sText);
}

//Changes a value, or adds it if it is new. Only in memory, Save() writes it to the disk.
void AppSettings::Set(const char *sName, int iValue)
{
	char sText[16];
	snprintf(sText, sizeof(sText), "%d", iValue);
	this->SetText(sName, sText);
}

//The same for a text.
const char *AppSettings::GetText(const char *sName, const char *sDefault) const
{
	const int iValue = this->Find(sName);
	return (iValue >= 0) ? this->Values[iValue].sText : sDefault;
}

void AppSettings::SetText(const char *sName, const char *sText)
{
	int iIndex = this->Find(sName);
	if(iIndex < 0)
	{
		if(this->iCount == APPSETTINGS_MAX_VALUES || strlen(sName) >= APPSETTINGS_NAME_SIZE)
		{
			return;
		}
		iIndex = this->iCount++;
		strcpy(this->Values[iIndex].sName, sName);
	}
	char *sOut = this->Values[iIndex].sText;
	int iLength = 0;
	for(; sText[iLength] && sText[iLength] != '\r' && sText[iLength] != '\n' && iLength < APPSETTINGS_TEXT_SIZE - 1; iLength++)
	{
		sOut[iLength] = sText[iLength];
	}
	sOut[iLength] = '\0';
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Reads the lines "name: value" of the file. Lines without a colon and those that start with # are skipped.
void AppSettings::Load(void)
{
	File Input(this->sPath, FILE_READ);
	if(!Input.IsOpen())
	{
		return;
	}
	char *sText = new char[APPSETTINGS_MAX_FILE + 1];
	const uint uRead = Input.Read(sText, APPSETTINGS_MAX_FILE);
	sText[(uRead == FILE_ERROR) ? 0 : uRead] = '\0';

	for(char *pLine = sText; *pLine;)
	{
		char *pEnd = pLine;
		char *pColon = NULL;
		while(*pEnd && *pEnd != '\n')
		{
			pColon = (*pEnd == ':' && !pColon) ? pEnd : pColon;
			pEnd++;
		}
		char *pNext = *pEnd ? pEnd + 1 : pEnd;
		if(pEnd > pLine && pEnd[-1] == '\r')
		{
			pEnd--;
		}
		*pEnd = '\0';
		if(pColon && *pLine != '#')
		{
			*pColon = '\0';
			char *pValue = pColon + 1;
			while(*pValue == ' ')
			{
				pValue++;
			}
			this->SetText(pLine, pValue);
		}
		pLine = pNext;
	}
	delete [] sText;
}

//Writes all values, first to a temporary file: if the disk is full or the power goes out, the old file is still there.
bool AppSettings::Save(void)
{
	SYSFILEINFO Info;
	if(!FileSystem::GetFileInfo(this->sDirectory, &Info))
	{
		FileSystem::CreateDirectory(this->sDirectory);
	}

	char sTemporary[APPLICATION_MAX_PATH];
	if(!FileSystem::MakeTemporary(this->sPath, sTemporary))
	{
		return false;
	}
	bool bWritten;
	{
		File Output(sTemporary, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE);
		bWritten = Output.IsOpen();
		for(int iValue = 0; bWritten && iValue < this->iCount; iValue++)
		{
			char sLine[APPSETTINGS_NAME_SIZE + APPSETTINGS_TEXT_SIZE + 8];
			snprintf(sLine, sizeof(sLine), "%s: %s\r\n", this->Values[iValue].sName, this->Values[iValue].sText);
			bWritten = Output.Write(sLine, strlen(sLine)) == strlen(sLine);
		}
	}
	if(bWritten && FileSystem::Replace(sTemporary, this->sPath))
	{
		return true;
	}
	FileSystem::DeleteFile(sTemporary);
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
