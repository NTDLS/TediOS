////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_PROGRAMS_CPP_
#define _API_PROGRAMS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Programs.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../STDLib.H"
#include "../../String.H"
#include "../../sprintf.H"
#include "Programs.h"
#include "FileSystem.h"
#include "File.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint RunProgram(const char *sPath, const char *sArguments, int *pExitCode)
{
	int iExitCode = 0;
	const uint uResult = SysCall(SYS_PROGRAM_RUN, (uintptr_t)sPath, (uintptr_t)sArguments, (uintptr_t)&iExitCode);
	if(pExitCode)
	{
		*pExitCode = iExitCode;
	}
	return uResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint StartProgram(const char *sPath, const char *sArguments, uint *pId)
{
	return SysCall(SYS_PROGRAM_START, (uintptr_t)sPath, (uintptr_t)sArguments, (uintptr_t)pId);
}

uint WaitProgram(uint uId, uint uTimeout, int *pExitCode)
{
	return SysCall(SYS_PROGRAM_WAIT, uId, uTimeout, (uintptr_t)pExitCode);
}

bool KillProgram(uint uId)
{
	return SysCall(SYS_PROGRAM_KILL, uId) != 0;
}

bool ShowProgram(uint uId)
{
	return SysCall(SYS_PROGRAM_SHOW, uId) != 0;
}

uint ListPrograms(PROGRAMINFO *pOut, uint uMaxCount)
{
	return SysCall(SYS_PROGRAM_LIST, (uintptr_t)pOut, uMaxCount);
}

uint GetProgramId(void)
{
	return SysCall(SYS_PROGRAM_GETID);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool IsWindowProgram(const char *sPath)
{
	PROGRAMHEADER Header;
	File Input;
	return Input.Open(sPath, FILE_READ) && Input.Read(&Header, sizeof(Header)) == sizeof(Header)
		&& Header.uMagic == PROGRAM_MAGIC && (Header.uFlags & PROGRAMFLAG_WINDOWS);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const char *GetArguments(void)
{
	static char sArguments[PROGRAM_MAX_ARGUMENTS];
	SysCall(SYS_PROGRAM_GETARGUMENTS, (uintptr_t)sArguments, sizeof(sArguments));
	return sArguments;
}

bool NextArgument(const char **sArguments, char *sOut, uint uMaxSize)
{
	const char *sPos = *sArguments;
	while(*sPos == ' ')
	{
		sPos++;
	}
	if(*sPos == '\0')
	{
		return false;
	}

	uint uLength = 0;
	bool bQuotes = false;
	for(; *sPos != '\0' && (bQuotes || *sPos != ' '); sPos++)
	{
		if(*sPos == '"')
		{
			bQuotes = !bQuotes;
		}
		else if(uLength < uMaxSize - 1)
		{
			sOut[uLength++] = *sPos;
		}
	}
	sOut[uLength] = '\0';
	*sArguments = sPos;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const char *GetProgramPath(void)
{
	static char sPath[PROGRAM_MAX_PATH];
	SysCall(SYS_PROGRAM_GETPATH, (uintptr_t)sPath, sizeof(sPath));
	return sPath;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const char *GetCurrentFolder(void)
{
	static char sFolder[PROGRAM_MAX_PATH];
	SysCall(SYS_PROGRAM_GETFOLDER, (uintptr_t)sFolder, sizeof(sFolder));
	return sFolder;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SetCurrentFolder(const char *sPath)
{
	return SysCall(SYS_PROGRAM_SETFOLDER, (uintptr_t)sPath) != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool GetEnv(const char *sName, char *sOut, uint uMaxSize)
{
	return SysCall(SYS_ENV_GET, (uintptr_t)sName, (uintptr_t)sOut, uMaxSize) != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SetEnv(const char *sName, const char *sValue)
{
	return SysCall(SYS_ENV_SET, (uintptr_t)sName, (uintptr_t)sValue) != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool GetEnvAt(uint uIndex, char *sOut, uint uMaxSize)
{
	return SysCall(SYS_ENV_ENUM, uIndex, (uintptr_t)sOut, uMaxSize) != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Is it a file that exists? Adds PROGRAM_EXTENSION (".BXE") first if the name has no extension.
static bool IsProgramFile(char *sPath)
{
	int iSlash = -1;
	int iDot = -1;
	for(int iChar = 0; sPath[iChar]; iChar++)
	{
		iSlash = (sPath[iChar] == '\\') ? iChar : iSlash;
		iDot = (sPath[iChar] == '.') ? iChar : iDot;
	}
	if(iDot < iSlash)
	{
		if(strlen(sPath) + strlen(PROGRAM_EXTENSION) >= PROGRAM_MAX_PATH)
		{
			return false;
		}
		strcat(sPath, PROGRAM_EXTENSION);
	}

	SYSFILEINFO Info;
	return FileSystem::GetFileInfo(sPath, &Info) && !(Info.uAttributes & FILEATTRIB_FOLDER);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FindProgram(const char *sName, char *sOut)
{
	if(sName[0] == '\0' || !FullPath(sName, sOut))
	{
		return false;
	}
	if(IsProgramFile(sOut))
	{
		return true;
	}

	//Only a name without a path is looked for in PATH.
	for(const char *sChar = sName; *sChar; sChar++)
	{
		if(*sChar == '\\' || *sChar == '/' || *sChar == ':')
		{
			return false;
		}
	}

	char sPath[ENV_MAX_SIZE];
	if(!GetEnv("PATH", sPath, sizeof(sPath)))
	{
		return false;
	}

	const char *sFolder = sPath;
	while(*sFolder)
	{
		int iLength = 0;
		while(sFolder[iLength] && sFolder[iLength] != ';')
		{
			iLength++;
		}

		//The directory must be complete, like "C:\Programs". Others are skipped.
		if(iLength >= 3 && sFolder[1] == ':' && sFolder[2] == '\\' && iLength + 1 + (int)strlen(sName) < PROGRAM_MAX_PATH)
		{
			int iOut = iLength;
			memcpy(sOut, sFolder, iLength);
			if(sOut[iOut - 1] != '\\')
			{
				sOut[iOut++] = '\\';
			}
			strcpy(sOut + iOut, sName);
			if(IsProgramFile(sOut))
			{
				return true;
			}
		}

		sFolder += iLength + ((sFolder[iLength] == ';') ? 1 : 0);
		while(*sFolder == ' ')
		{
			sFolder++;
		}
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FindSystemFile(const char *sName, char *sOut)
{
	SYSFILEINFO Info;
	const char *sProgram = GetProgramPath();
	int iSlashes = 0;
	for(int iChar = (int)strlen(sProgram) - 1; iChar >= 0; iChar--)
	{
		if(sProgram[iChar] == '\\' && ++iSlashes == 2)
		{
			if(iChar + 1 + strlen(sName) < PROGRAM_MAX_PATH)
			{
				memcpy(sOut, sProgram, iChar + 1);
				strcpy(sOut + iChar + 1, sName);
				if(FileSystem::GetFileInfo(sOut, &Info))
				{
					return true;
				}
			}
			break;
		}
	}

	const char cDisks[] = { 'C', CD_DISK_LETTER, BOOT_DISK_LETTER };
	for(uint uDisk = 0; uDisk < sizeof(cDisks) && strlen(sName) + 3 < PROGRAM_MAX_PATH; uDisk++)
	{
		sOut[0] = cDisks[uDisk];
		strcpy(sOut + 1, ":\\");
		strcpy(sOut + 3, sName);
		if(FileSystem::GetFileInfo(sOut, &Info))
		{
			return true;
		}
	}
	return false;
}

bool FindInstalledProgram(const char *sName, char *sOut)
{
	if(FindProgram(sName, sOut))
	{
		return true;
	}
	if(IndexOf(sName, '\\') >= 0 || IndexOf(sName, ':') >= 0)
	{
		return false;
	}
	char sPath[PROGRAM_MAX_PATH];
	strcpy(sPath, GetProgramPath());
	char *sEnd = sPath + LastIndexOf(sPath, '\\') + 1;
	snprintf(sEnd, sizeof(sPath) - (sEnd - sPath), "%s", sName);
	return FindProgram(sPath, sOut);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FullPath(const char *sPath, char *sOut)
{
	const char *sFolder = GetCurrentFolder();
	uint uLength;

	//Start with the drive, and the current directory unless the path starts at the root.
	if(sPath[0] != '\0' && sPath[1] == ':')
	{
		sOut[0] = ToUpper(sPath[0]);
		sOut[1] = ':';
		sOut[2] = '\0';
		sPath += 2;
	}
	else if(sFolder[0] == '\0')
	{
		strcpy(sOut, "C:");
	}
	else{
		strcpy(sOut, sFolder);
		if(*sPath == '\\' || *sPath == '/')
		{
			sOut[2] = '\0';
		}
	}

	//Without a separator at the end, so that every part can be added in the same way.
	uLength = strlen(sOut);
	if(sOut[uLength - 1] == '\\')
	{
		sOut[--uLength] = '\0';
	}

	while(*sPath != '\0')
	{
		if(*sPath == '\\' || *sPath == '/')
		{
			sPath++;
			continue;
		}

		uint uPart = 0;
		while(sPath[uPart] != '\0' && sPath[uPart] != '\\' && sPath[uPart] != '/')
		{
			uPart++;
		}

		if(uPart == 2 && sPath[0] == '.' && sPath[1] == '.')
		{
			//Remove the last directory, but never the drive.
			while(uLength > 2 && sOut[--uLength] != '\\');
			sOut[uLength] = '\0';
		}
		else if(!(uPart == 1 && sPath[0] == '.'))
		{
			if(uLength + 1 + uPart >= PROGRAM_MAX_PATH)
			{
				return false;
			}
			sOut[uLength++] = '\\';
			memcpy(sOut + uLength, sPath, uPart);
			uLength += uPart;
			sOut[uLength] = '\0';
		}

		sPath += uPart;
	}

	if(uLength == 2)
	{
		strcpy(sOut + 2, "\\"); //The root directory.
	}

	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
