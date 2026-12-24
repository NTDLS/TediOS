////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_APPLICATIONS_CPP_
#define _API_APPLICATIONS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Applications.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../STDLib.H"
#include "../../String.H"
#include "../../sprintf.H"
#include "../../Elf.h"
#include "Applications.h"
#include "FileSystem.h"
#include "File.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define WINDOWS_LIBRARY	"FORMS.BXL"	//Every application with windows uses it.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint RunApplication(const char *sPath, const char *sArguments, int *pExitCode, uint uInputId)
{
	int iExitCode = 0;
	const uint uResult = SysCall(SYS_PROCESS_RUN, (uintptr_t)sPath, (uintptr_t)sArguments, (uintptr_t)&iExitCode, uInputId);
	if(pExitCode)
	{
		*pExitCode = iExitCode;
	}
	return uResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint StartApplication(const char *sPath, const char *sArguments, uint *pId)
{
	return SysCall(SYS_PROCESS_START, (uintptr_t)sPath, (uintptr_t)sArguments, (uintptr_t)pId);
}

uint WaitProcess(uint uId, uint uTimeout, int *pExitCode)
{
	return SysCall(SYS_PROCESS_WAIT, uId, uTimeout, (uintptr_t)pExitCode);
}

bool KillProcess(uint uId)
{
	return SysCall(SYS_PROCESS_KILL, uId) != 0;
}

bool ShowProcess(uint uId)
{
	return SysCall(SYS_PROCESS_SHOW, uId) != 0;
}

uint ListProcesses(PROCESSINFO *pOut, uint uMaxCount)
{
	return SysCall(SYS_PROCESS_LIST, (uintptr_t)pOut, uMaxCount);
}

uint GetProcessId(void)
{
	return SysCall(SYS_PROCESS_GETID);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const char *StartErrorText(uint uResult)
{
	static char sText[96];
	char sLibrary[LIBRARY_NAME_SIZE];
	SysCall(SYS_LIBRARY_GETFAILED, (uintptr_t)sLibrary, sizeof(sLibrary));
	switch(uResult)
	{
		case PROCESS_FILE_ERROR:
			snprintf(sText, sizeof(sText), "could not be read: %s", FileSystem::LastErrorText());
			return sText;
		case PROCESS_INVALID:
			return "is not an application, or it is damaged";
		case PROCESS_WRONG_VERSION:
			return "was built for another version of TediOS";
		case PROCESS_NO_MEMORY:
			return "needs more memory than there is";
		case PROCESS_NO_LIBRARY:
			snprintf(sText, sizeof(sText), "needs the library %s, which is missing", sLibrary);
			return sText;
		case PROCESS_WRONG_LIBRARY:
			snprintf(sText, sizeof(sText), "needs another version of the library %s", sLibrary);
			return sText;
		default:
			return "could not be started";
	}
}

uint ListLibraries(LIBRARYINFO *pOut, uint uMaxCount)
{
	return SysCall(SYS_LIBRARY_LIST, (uintptr_t)pOut, uMaxCount);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool ReadAt(File *pInput, ui64 uPosition, void *pOut, uint uBytes)
{
	return pInput->Seek(uPosition) && pInput->Read(pOut, uBytes) == uBytes;
}

//Finds a segment of an application, and with ELFSEGMENT_LOAD the one that has an address.
static bool FindSegment(File *pInput, const ELFHEADER *pHeader, uint uType, ui64 uAddress, ELFSEGMENT *pOut)
{
	for(uint uSegment = 0; uSegment < pHeader->uSegments; uSegment++)
	{
		if(!ReadAt(pInput, pHeader->uSegmentOffset + (uSegment * sizeof(ELFSEGMENT)), pOut, sizeof(ELFSEGMENT)))
		{
			return false;
		}
		if(pOut->uType == uType && (uType != ELFSEGMENT_LOAD || uAddress - pOut->uAddress < pOut->uFileBytes))
		{
			return true;
		}
	}
	return false;
}

bool IsWindowApplication(const char *sPath)
{
	File Input;
	ELFHEADER Header;
	ELFSEGMENT Dynamic;
	if(!Input.Open(sPath, FILE_READ) || !ReadAt(&Input, 0, &Header, sizeof(Header)) || memcmp(Header.Magic, (void *)ELF_MAGIC, sizeof(Header.Magic)) != 0
		|| Header.uType != ELFTYPE_APPLICATION || !FindSegment(&Input, &Header, ELFSEGMENT_DYNAMIC, 0, &Dynamic))
	{
		return false;
	}

	//The names of the libraries are in the strings, and where those are comes after the libraries.
	ui64 uNames[BINARY_MAX_LIBRARIES];
	uint uCount = 0;
	ui64 uStrings = 0;
	ELFDYNAMIC Entry;
	for(ui64 uPlace = 0; uPlace < Dynamic.uFileBytes && ReadAt(&Input, Dynamic.uOffset + uPlace, &Entry, sizeof(Entry)) && Entry.uType != ELFDYNAMIC_END;
		uPlace += sizeof(Entry))
	{
		if(Entry.uType == ELFDYNAMIC_LIBRARY && uCount < BINARY_MAX_LIBRARIES)
		{
			uNames[uCount++] = Entry.uValue;
		}
		else if(Entry.uType == ELFDYNAMIC_STRINGS)
		{
			uStrings = Entry.uValue;
		}
	}
	ELFSEGMENT Strings;
	if(!FindSegment(&Input, &Header, ELFSEGMENT_LOAD, uStrings, &Strings))
	{
		return false;
	}
	for(uint uName = 0; uName < uCount; uName++)
	{
		char sName[sizeof(WINDOWS_LIBRARY)];
		if(ReadAt(&Input, Strings.uOffset + (uStrings - Strings.uAddress) + uNames[uName], sName, sizeof(sName))
			&& memcmp(sName, (void *)WINDOWS_LIBRARY, sizeof(sName)) == 0)
		{
			return true;
		}
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const char *GetArguments(void)
{
	static char sArguments[APPLICATION_MAX_ARGUMENTS];
	SysCall(SYS_PROCESS_GETARGUMENTS, (uintptr_t)sArguments, sizeof(sArguments));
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

const char *GetApplicationPath(void)
{
	static char sPath[APPLICATION_MAX_PATH];
	SysCall(SYS_PROCESS_GETPATH, (uintptr_t)sPath, sizeof(sPath));
	return sPath;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const char *GetCurrentDirectory(void)
{
	static char sDirectory[APPLICATION_MAX_PATH];
	SysCall(SYS_PROCESS_GETDIRECTORY, (uintptr_t)sDirectory, sizeof(sDirectory));
	return sDirectory;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SetCurrentDirectory(const char *sPath)
{
	return SysCall(SYS_PROCESS_SETDIRECTORY, (uintptr_t)sPath) != 0;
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

//Is it a file that exists? Adds APPLICATION_EXTENSION (".BXE") first if the name has no extension.
static bool IsApplicationFile(char *sPath)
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
		if(strlen(sPath) + strlen(APPLICATION_EXTENSION) >= APPLICATION_MAX_PATH)
		{
			return false;
		}
		strcat(sPath, APPLICATION_EXTENSION);
	}

	SYSFILEINFO Info;
	return FileSystem::GetFileInfo(sPath, &Info) && !(Info.uAttributes & FILEATTRIB_DIRECTORY);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FindApplication(const char *sName, char *sOut)
{
	if(sName[0] == '\0' || !FullPath(sName, sOut))
	{
		return false;
	}
	if(IsApplicationFile(sOut))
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

	const char *sDirectory = sPath;
	while(*sDirectory)
	{
		int iLength = 0;
		while(sDirectory[iLength] && sDirectory[iLength] != ';')
		{
			iLength++;
		}

		//The directory must be complete, like "C:\Programs". Others are skipped.
		if(iLength >= 3 && sDirectory[1] == ':' && sDirectory[2] == '\\' && iLength + 1 + (int)strlen(sName) < APPLICATION_MAX_PATH)
		{
			int iOut = iLength;
			memcpy(sOut, sDirectory, iLength);
			if(sOut[iOut - 1] != '\\')
			{
				sOut[iOut++] = '\\';
			}
			strcpy(sOut + iOut, sName);
			if(IsApplicationFile(sOut))
			{
				return true;
			}
		}

		sDirectory += iLength + ((sDirectory[iLength] == ';') ? 1 : 0);
		while(*sDirectory == ' ')
		{
			sDirectory++;
		}
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FindSystemFile(const char *sName, char *sOut)
{
	SYSFILEINFO Info;
	const char *sApplication = GetApplicationPath();
	int iSlashes = 0;
	for(int iChar = (int)strlen(sApplication) - 1; iChar >= 0; iChar--)
	{
		if(sApplication[iChar] == '\\' && ++iSlashes == 2)
		{
			if(iChar + 1 + strlen(sName) < APPLICATION_MAX_PATH)
			{
				memcpy(sOut, sApplication, iChar + 1);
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
	for(uint uDisk = 0; uDisk < sizeof(cDisks) && strlen(sName) + 3 < APPLICATION_MAX_PATH; uDisk++)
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

bool FindInstalledApplication(const char *sName, char *sOut)
{
	if(FindApplication(sName, sOut))
	{
		return true;
	}
	if(IndexOf(sName, '\\') >= 0 || IndexOf(sName, ':') >= 0)
	{
		return false;
	}
	char sPath[APPLICATION_MAX_PATH];
	strcpy(sPath, GetApplicationPath());
	char *sEnd = sPath + LastIndexOf(sPath, '\\') + 1;
	snprintf(sEnd, sizeof(sPath) - (sEnd - sPath), "%s", sName);
	return FindApplication(sPath, sOut);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FullPath(const char *sPath, char *sOut)
{
	const char *sDirectory = GetCurrentDirectory();
	uint uLength;

	//Start with the drive, and the current directory unless the path starts at the root.
	if(sPath[0] != '\0' && sPath[1] == ':')
	{
		sOut[0] = ToUpper(sPath[0]);
		sOut[1] = ':';
		sOut[2] = '\0';
		sPath += 2;
	}
	else if(sDirectory[0] == '\0')
	{
		strcpy(sOut, "C:");
	}
	else{
		strcpy(sOut, sDirectory);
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
			if(uLength + 1 + uPart >= APPLICATION_MAX_PATH)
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
