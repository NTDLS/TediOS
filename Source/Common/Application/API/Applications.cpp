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
#include "Heap.h"
#include "System.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define FORMS_LIBRARY	"FORMS.BXL"	//Every application with forms uses it.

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
	int iExitCode;
	return SysCall(SYS_PROCESS_WAIT, uId, uTimeout, (uintptr_t)(pExitCode ? pExitCode : &iExitCode));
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
		case PROCESS_LONG_ARGUMENTS:
			snprintf(sText, sizeof(sText), "can not have arguments that are longer than %u KB", PROCESS_MAX_ARGUMENTS / 1024);
			return sText;
		default:
			return "could not be started";
	}
}

uint ListLibraries(LIBRARYINFO *pOut, uint uMaxCount)
{
	return SysCall(SYS_LIBRARY_LIST, (uintptr_t)pOut, uMaxCount);
}

uint ListDrivers(DRIVERLISTITEM *pOut, uint uMaxCount)
{
	return SysCall(SYS_DRIVER_LIST, (uintptr_t)pOut, uMaxCount);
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

bool IsFormApplication(const char *sPath)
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
		char sName[sizeof(FORMS_LIBRARY)];
		if(ReadAt(&Input, Strings.uOffset + (uStrings - Strings.uAddress) + uNames[uName], sName, sizeof(sName))
			&& memcmp(sName, (void *)FORMS_LIBRARY, sizeof(sName)) == 0)
		{
			return true;
		}
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The kernel has them, this is a copy. It is made once, and stays until the process exits.
const char *GetArguments(void)
{
	static char *volatile sArguments = NULL;
	if(!sArguments)
	{
		char cNone;
		const uint uSize = SysCall(SYS_PROCESS_GETARGUMENTS, (uintptr_t)&cNone, sizeof(cNone)) + 1;
		char *sCopy = (char *)malloc(uSize);
		if(!sCopy)
		{
			printf("\nThere is not enough memory for the arguments.\n");
			Exit(1); //Without them, it could do something else than what was asked for.
		}
		SysCall(SYS_PROCESS_GETARGUMENTS, (uintptr_t)sCopy, uSize);
		sArguments = sCopy; //Two threads can both make one, and both are right.
	}
	return sArguments;
}

//What is between two words.
static inline bool IsSpace(char cChar)
{
	return cChar == ' ' || cChar == '\t';
}

//Reads the word at *ppPos, which is not a space, and moves *ppPos past it. Returns its whole length. sOut can be NULL.
static uint ReadArgument(const char **ppPos, char *sOut, uint uMaxSize)
{
	const char *sPos = *ppPos;
	uint uLength = 0;
	bool bQuotes = false;
	for(; *sPos != '\0' && (bQuotes || !IsSpace(*sPos)); sPos++)
	{
		if(*sPos == '"')
		{
			if(!bQuotes || sPos[1] != '"')
			{
				bQuotes = !bQuotes;
				continue;
			}
			sPos++; //The second of two is the character.
		}
		if(sOut && uLength + 1 < uMaxSize)
		{
			sOut[uLength] = *sPos;
		}
		uLength++;
	}
	if(sOut && uMaxSize)
	{
		sOut[(uLength < uMaxSize) ? uLength : uMaxSize - 1] = '\0';
	}
	*ppPos = sPos;
	return uLength;
}

//Moves to the next word. False if there is none.
static bool FindArgument(const char **sArguments)
{
	while(IsSpace(**sArguments))
	{
		(*sArguments)++;
	}
	return **sArguments != '\0';
}

bool NextArgument(const char **sArguments, char *sOut, uint uMaxSize)
{
	if(!FindArgument(sArguments))
	{
		return false;
	}
	(void)ReadArgument(sArguments, sOut, uMaxSize);
	return true;
}

char *TakeArgument(const char **sArguments)
{
	if(!FindArgument(sArguments))
	{
		return NULL;
	}
	const char *sPos = *sArguments;
	const uint uSize = ReadArgument(&sPos, NULL, 0) + 1;
	char *sOut = (char *)malloc(uSize);
	if(sOut)
	{
		(void)ReadArgument(sArguments, sOut, uSize);
	}
	return sOut;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Writes a word as NextArgument() reads it. Returns its length without the null, also with sOut = NULL.
static uint WriteArgument(char *sOut, const char *sWord)
{
	bool bQuotes = *sWord == '\0';
	for(const char *sPos = sWord; *sPos && !bQuotes; sPos++)
	{
		bQuotes = IsSpace(*sPos) || *sPos == '"';
	}
	uint uLength = 0;
	const char *sPos = sWord;
	bool bSecond = false;
	for(uint uQuotes = bQuotes ? 2 : 0; *sPos || uQuotes; uLength++)
	{
		char cChar = '"';
		if(uQuotes == 2 || !*sPos)
		{
			uQuotes--;
		}
		else
		{
			cChar = *sPos;
			bSecond = cChar == '"' && !bSecond;
			sPos += bSecond ? 0 : 1; //A quote is written twice.
		}
		if(sOut)
		{
			sOut[uLength] = cChar;
		}
	}
	if(sOut)
	{
		sOut[uLength] = '\0';
	}
	return uLength;
}

bool AddArgument(char *sArguments, uint uMaxSize, const char *sWord)
{
	uint uLength = strlen(sArguments);
	const uint uSpace = uLength ? 1 : 0;
	if(uLength + uSpace + WriteArgument(NULL, sWord) >= uMaxSize)
	{
		return false;
	}
	if(uSpace)
	{
		sArguments[uLength++] = ' ';
	}
	(void)WriteArgument(sArguments + uLength, sWord);
	return true;
}

char *JoinArguments(uint uCount, const char *const *psWords)
{
	uint uSize = 1;
	for(uint uWord = 0; uWord < uCount; uWord++)
	{
		uSize += WriteArgument(NULL, psWords[uWord]) + 1;
	}
	char *sOut = (char *)malloc(uSize);
	if(!sOut)
	{
		return NULL;
	}
	uint uLength = 0;
	sOut[0] = '\0';
	for(uint uWord = 0; uWord < uCount; uWord++)
	{
		if(uWord)
		{
			sOut[uLength++] = ' ';
		}
		uLength += WriteArgument(sOut + uLength, psWords[uWord]);
	}
	return sOut;
}

bool GetFileArgument(char *sOut)
{
	const char *sPos = GetArguments();
	sOut[0] = '\0';
	if(!FindArgument(&sPos))
	{
		return true;
	}
	if(*sPos == '"')
	{
		return ReadArgument(&sPos, sOut, APPLICATION_MAX_PATH) < APPLICATION_MAX_PATH;
	}
	uint uLength = strlen(sPos);
	while(IsSpace(sPos[uLength - 1]))
	{
		uLength--;
	}
	const uint uCopy = (uLength < APPLICATION_MAX_PATH) ? uLength : APPLICATION_MAX_PATH - 1;
	memcpy(sOut, sPos, uCopy);
	sOut[uCopy] = '\0';
	return uCopy == uLength;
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
	char sReal[APPLICATION_MAX_PATH];
	if(strlen(sPath) >= sizeof(sReal))
	{
		return false;
	}
	strcpy(sReal, sPath);
	FileSystem::RealCase(sReal);
	return SysCall(SYS_PROCESS_SETDIRECTORY, (uintptr_t)sReal) != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool GetEnv(const char *sName, char *sOut, uint uMaxSize)
{
	return SysCall(SYS_ENV_GET, (uintptr_t)sName, (uintptr_t)sOut, uMaxSize) != 0;
}

char *GetEnv(const char *sName)
{
	//Another thread can change it in between.
	uint uSize = 0;
	uint uLength = SysCall(SYS_ENV_GET, (uintptr_t)sName, 0, 0);
	char *sValue = NULL;
	while(uLength >= uSize)
	{
		free(sValue);
		uSize = uLength + 1;
		sValue = uLength ? (char *)malloc(uSize) : NULL;
		if(!sValue)
		{
			return NULL;
		}
		uLength = SysCall(SYS_ENV_GET, (uintptr_t)sName, (uintptr_t)sValue, uSize);
	}
	return sValue;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SetEnv(const char *sName, const char *sValue)
{
	return SysCall(SYS_ENV_SET, (uintptr_t)sName, (uintptr_t)sValue) != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

char *GetEnvAt(uint uIndex)
{
	const uint uLength = SysCall(SYS_ENV_ENUM, uIndex, 0, 0);
	char *sOut = uLength ? (char *)malloc(uLength + 1) : NULL;
	if(sOut)
	{
		sOut[0] = '\0';
		(void)SysCall(SYS_ENV_ENUM, uIndex, (uintptr_t)sOut, uLength + 1);
	}
	return sOut;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Is it a file that exists? Adds the extension first if the name has none.
static bool IsCommandFile(char *sPath, const char *sExtension)
{
	if(LastIndexOf(sPath, '.') < LastIndexOf(sPath, '\\'))
	{
		if(strlen(sPath) + strlen(sExtension) >= APPLICATION_MAX_PATH)
		{
			return false;
		}
		strcat(sPath, sExtension);
	}

	SYSFILEINFO Info;
	return FileSystem::GetFileInfo(sPath, &Info) && !(Info.uAttributes & FILEATTRIB_DIRECTORY);
}

//The file in the first directory of sDirectories, which are separated by ";". sOut has room for APPLICATION_MAX_PATH characters.
static bool FindInDirectories(const char *sDirectories, const char *sName, const char *sExtension, char *sOut)
{
	const char *sDirectory = sDirectories;
	while(*sDirectory)
	{
		uint uLength = 0;
		while(sDirectory[uLength] && sDirectory[uLength] != ';')
		{
			uLength++;
		}

		//The directory must be complete, like "C:\Tools". Others are skipped.
		if(uLength >= 3 && sDirectory[1] == ':' && sDirectory[2] == '\\' && uLength + 1 + strlen(sName) < APPLICATION_MAX_PATH)
		{
			uint uOut = uLength;
			memcpy(sOut, sDirectory, uLength);
			if(sOut[uOut - 1] != '\\')
			{
				sOut[uOut++] = '\\';
			}
			strcpy(sOut + uOut, sName);
			if(IsCommandFile(sOut, sExtension))
			{
				return true;
			}
		}

		sDirectory += uLength + ((sDirectory[uLength] == ';') ? 1 : 0);
		while(*sDirectory == ' ')
		{
			sDirectory++;
		}
	}
	return false;
}

//A path, or a name in the current directory and then in those of PATH.
static bool FindCommandFile(const char *sName, const char *sExtension, char *sOut)
{
	if(sName[0] == '\0' || !FullPath(sName, sOut))
	{
		return false;
	}
	if(IsCommandFile(sOut, sExtension))
	{
		return true;
	}
	if(IndexOf(sName, '\\') >= 0 || IndexOf(sName, '/') >= 0 || IndexOf(sName, ':') >= 0)
	{
		return false;
	}
	char *sPath = GetEnv("PATH");
	const bool bFound = sPath && FindInDirectories(sPath, sName, sExtension, sOut);
	free(sPath);
	return bFound;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A batch file that also runs on Windows has names like "C:\Tools\bin\x86_64-elf-g++.exe". TediOS can not start such a file, but can have the same application: "g++".
//	Returns false if it is not one of those names.
static bool TakeWindowsName(const char *sName, char *sOut)
{
	static const char sWindowsExtension[] = ".exe";
	static const char sTarget[] = "x86_64-elf-";	//In front of the compilers that make files for TediOS on another system.
	for(const char *sChar = sName; *sChar; sChar++)
	{
		sName = (*sChar == '\\' || *sChar == '/' || *sChar == ':') ? sChar + 1 : sName;
	}
	const uint uLength = strlen(sName);
	const uint uExtension = sizeof(sWindowsExtension) - 1;
	if(uLength <= uExtension || uLength >= APPLICATION_MAX_PATH || strcmpi(sName + uLength - uExtension, sWindowsExtension) != 0)
	{
		return false;
	}
	if(strnicmp(sName, sTarget, sizeof(sTarget) - 1) == 0)
	{
		sName += sizeof(sTarget) - 1;
	}
	strcpy(sOut, sName);
	sOut[strlen(sOut) - uExtension] = '\0';
	return true;
}

bool FindApplication(const char *sName, char *sOut)
{
	char sWindows[APPLICATION_MAX_PATH];
	return FindCommandFile(TakeWindowsName(sName, sWindows) ? sWindows : sName, APPLICATION_EXTENSION, sOut);
}

bool FindBatchFile(const char *sName, char *sOut)
{
	return FindCommandFile(sName, BATCH_EXTENSION, sOut) && strcmpi(sOut + LastIndexOf(sOut, '.'), BATCH_EXTENSION) == 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FindSystemFile(const char *sName, char *sOut)
{
	SYSFILEINFO Info;
	const char *sApplication = GetApplicationPath();
	int iSlashes = 0;
	for(int iChar = (int)strlen(sApplication) - 1; iChar >= 0; iChar--)
	{
		if(sApplication[iChar] == '\\' && ++iSlashes >= 2 && iChar + 1 + strlen(sName) < APPLICATION_MAX_PATH)
		{
			memcpy(sOut, sApplication, iChar + 1);
			strcpy(sOut + iChar + 1, sName);
			if(FileSystem::GetFileInfo(sOut, &Info))
			{
				return true;
			}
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
