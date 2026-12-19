////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GAME_GAMEDATA_CPP_
#define _GAME_GAMEDATA_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of GameData.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"
#include "GameData.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define GAMEDATA_MAX_FILE	4096

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Reads what the game saved the last time. The first time there is no file, and it starts empty.
GameData::GameData(const char *sGame)
{
	GetPath(sGame, "", this->sFolder);
	this->sFolder[strlen(this->sFolder) - 1] = '\0'; //Without the last backslash.
	GetPath(sGame, "Settings.yaml", this->sPath);
	this->iCount = 0;
	this->Load();
}

//The complete path of a file in AppData\<game>, on the disk that the program was started from. The file does not have to exist.
void GameData::GetPath(const char *sGame, const char *sFile, char *sOut)
{
	//The disk is the one of the program: "C:" of "C:\Apps\SNAKE.BXE".
	const char *sProgram = GetProgramPath();
	const char cDisk = (sProgram && sProgram[0] && sProgram[1] == ':') ? sProgram[0] : 'C';
	snprintf(sOut, PROGRAM_MAX_PATH, "%c:\\AppData\\%s\\%s", cDisk, sGame, sFile);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Where the value with this name is in Values, -1 if there is none. Names are compared with case.
int GameData::Find(const char *sName) const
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

//The value with this name, or iDefault if it was never set: a game does not have to check if it runs for the first time.
int GameData::Get(const char *sName, int iDefault) const
{
	const int iValue = this->Find(sName);
	return (iValue >= 0) ? this->Values[iValue].iValue : iDefault;
}

//Changes a value, or adds it if it is new. Only in memory, Save() writes it to the disk.
void GameData::Set(const char *sName, int iValue)
{
	int iIndex = this->Find(sName);
	if(iIndex < 0)
	{
		if(this->iCount == GAMEDATA_MAX_VALUES || strlen(sName) >= GAMEDATA_NAME_SIZE)
		{
			return;
		}
		iIndex = this->iCount++;
		strcpy(this->Values[iIndex].sName, sName);
	}
	this->Values[iIndex].iValue = iValue;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Reads the lines "name: value" of the file. Lines without a colon and those that start with # are skipped.
void GameData::Load(void)
{
	File Input(this->sPath, FILE_READ);
	if(!Input.IsOpen())
	{
		return;
	}
	char *sText = new char[GAMEDATA_MAX_FILE + 1];
	const uint uRead = Input.Read(sText, GAMEDATA_MAX_FILE);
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
			this->Set(pLine, (*pValue == '-') ? -atoi(pValue + 1) : atoi(pValue));
		}
		pLine = pNext;
	}
	delete [] sText;
}

//Writes all values, first to a temporary file: if the disk is full or the power goes out, the old file is still there.
bool GameData::Save(void)
{
	SYSFILEINFO Info;
	if(!FileSystem::GetFileInfo(this->sFolder, &Info))
	{
		FileSystem::CreateFolder(this->sFolder);
	}

	char sTemporary[PROGRAM_MAX_PATH];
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
			char sLine[GAMEDATA_NAME_SIZE + 24];
			snprintf(sLine, sizeof(sLine), "%s: %d\r\n", this->Values[iValue].sName, this->Values[iValue].iValue);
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
