////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CFILES_CPP_
#define _CFILES_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The shell commands for files and folders: Dir, Cd, Md, Rd, Type, Write, Copy and Del. Also starts programs.

    The kernel only understands complete paths, so this keeps track of the current folder.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"

#include "../../../Common/Program/API.h"
#include "FileCommands.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define DIR_ENTRIES_PER_CALL	16

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

FileCommands::FileCommands(void)
{
	this->sFolder[0] = '\0';
	this->CheckFolder();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Makes sure that the current folder still exists, the disk could have been formatted. It is empty if there are no disks.
void FileCommands::CheckFolder(void)
{
	SYSFILEINFO Info;
	if(this->sFolder[0] != '\0' && FileSystem::GetFileInfo(this->sFolder, &Info) && (Info.uAttributes & FILEATTRIB_FOLDER))
	{
		return;
	}

	SYSSFSDISKINFO Disk;
	if((this->sFolder[0] != '\0' && FileSystem::GetDisk(this->sFolder, &Disk)) || FileSystem::GetDisk("\\", &Disk))
	{
		snprintf(this->sFolder, sizeof(this->sFolder), "%c:\\", Disk.cIdentifier);
		SetCurrentFolder(this->sFolder); //Programs start in it.
	}
	else{
		this->sFolder[0] = '\0';
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileCommands::PrintPrompt(void)
{
	this->CheckFolder();
	Console::PutS(this->sFolder);
	Console::PutS("> ");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Makes a complete path out of what the user typed, see FullPath() in API.h.
bool FileCommands::FullPath(const char *sPath, char *sOut)
{
	if(!::FullPath(sPath, sOut))
	{
		printf("\nThe path is too long.");
		return false;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Copies the next word of the command to sOut. A word with spaces can be placed between quotes.
bool FileCommands::NextWord(const char **sText, char *sOut)
{
	const char *sPos = *sText;
	uint uLength = 0;

	while(*sPos == ' ' || *sPos == '\t')
	{
		sPos++;
	}

	const bool bQuoted = (*sPos == '"');
	if(bQuoted)
	{
		sPos++;
	}

	while(*sPos != '\0' && (bQuoted ? *sPos != '"' : (*sPos != ' ' && *sPos != '\t')))
	{
		if(uLength < MAX_PATH_SIZE - 1)
		{
			sOut[uLength++] = *sPos;
		}
		sPos++;
	}
	sOut[uLength] = '\0';

	if(bQuoted && *sPos == '"')
	{
		sPos++;
	}

	*sText = sPos;
	return uLength > 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileCommands::PrintError(const char *sPath)
{
	printf("\n%s: ", FileSystem::LastErrorText());
	Console::PutS(sPath);
}

static void PrintError(const FILEOPERATION *pOperation)
{
	if(pOperation->uError == SFSERROR_CANCELED)
	{
		printf("\nCanceled.");
		return;
	}
	printf("\n%s: ", FileSystem::ErrorText(pOperation->uError));
	Console::PutS(pOperation->sPath);
}

static bool ContinueUntilKilled(FILEOPERATION *pOperation)
{
	return !Keyboard::KillCommand();
}

//For copying and moving, CTRL+C stops it.
static void StartOperation(FILEOPERATION *pOperation)
{
	memset(pOperation, 0, sizeof(FILEOPERATION));
	pOperation->OnProgress = ContinueUntilKilled;
	Keyboard::KillCommand(false);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FileCommands::Confirm(const char *sQuestion, const char *sPath)
{
	printf("\n%s ", sQuestion);
	Console::PutS(sPath);
	Console::PutS("? (Y/N) ");

	while(true)
	{
		char cKey = ToUpper(Keyboard::GetKey());
		if(cKey == 'Y' || cKey == 'N')
		{
			Console::PutCh(cKey);
			return cKey == 'Y';
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Returns false if this is not a command for files or folders.
bool FileCommands::Execute(const char *sCommand)
{
	char sName[MAX_PATH_SIZE];
	char sArg1[MAX_PATH_SIZE];
	char sArg2[MAX_PATH_SIZE];
	const char *sPos = sCommand;

	this->NextWord(&sPos, sName);

	//Allow "cd.." and "cd\".
	if(strnicmp(sName, "cd", 2) == 0 && (sName[2] == '.' || sName[2] == '\\' || sName[2] == '/'))
	{
		sName[2] = '\0';
		sPos = sCommand + 2;
	}

	const bool bIsDrive = (sName[0] != '\0' && sName[1] == ':' && sName[2] == '\0');
	const bool bIsDir = (strcmpi(sName, "Dir") == 0);
	const bool bIsCd = (strcmpi(sName, "Cd") == 0);
	const bool bIsRen = (strcmpi(sName, "Ren") == 0);
	const bool bIsMove = (strcmpi(sName, "Move") == 0) || bIsRen;
	const bool bIsCopy = (strcmpi(sName, "Copy") == 0) || bIsMove; //Both take two names.
	void (FileCommands::*pCommand)(const char *sPath) = NULL;

	if(bIsDir)								pCommand = &FileCommands::List;
	else if(bIsCd || bIsDrive)				pCommand = &FileCommands::ChangeFolder;
	else if(strcmpi(sName, "Md") == 0)		pCommand = &FileCommands::MakeFolder;
	else if(strcmpi(sName, "Rd") == 0)		pCommand = &FileCommands::RemoveFolder;
	else if(strcmpi(sName, "Type") == 0)	pCommand = &FileCommands::Type;
	else if(strcmpi(sName, "Write") == 0)	pCommand = &FileCommands::Write;
	else if(strcmpi(sName, "Del") == 0)		pCommand = &FileCommands::Delete;
	else if(!bIsCopy)
	{
		return false;
	}

	const bool bHasArg1 = this->NextWord(&sPos, sArg1);
	const bool bHasArg2 = this->NextWord(&sPos, sArg2);
	char sPath[MAX_PATH_SIZE];

	if(bIsDrive)
	{
		strcat(sName, "\\");
		strcpy(sArg1, sName);
	}
	else if(bIsCd && !bHasArg1)
	{
		printf("\n%s", this->sFolder);
		return true;
	}
	else if((!bHasArg1 && !bIsDir) || bHasArg2 != bIsCopy)
	{
		printf("\nInvalid number of names. Place a name that contains spaces between quotes.");
		return true;
	}

	if(this->FullPath(sArg1, sPath))
	{
		if(bIsCopy)
		{
			char sTarget[MAX_PATH_SIZE];
			if(bIsRen)
			{
				//Only a new name, in the same folder, like the Ren of Windows.
				if(IndexOf(sArg2, '\\') >= 0 || IndexOf(sArg2, '/') >= 0 || IndexOf(sArg2, ':') >= 0)
				{
					printf("\nRen only changes the name, use Move to move it to another folder.");
					return true;
				}
				strcpy(sTarget, sPath);
				sTarget[LastIndexOf(sTarget, '\\') + 1] = '\0';
				if(strlen(sTarget) + strlen(sArg2) >= MAX_PATH_SIZE)
				{
					printf("\nThe path is too long.");
					return true;
				}
				strcat(sTarget, sArg2);
				this->Move(sPath, sTarget);
			}
			else if(this->FullPath(sArg2, sTarget))
			{
				if(bIsMove)
				{
					this->Move(sPath, sTarget);
				}
				else{
					this->Copy(sPath, sTarget);
				}
			}
		}
		else{
			(this->*pCommand)(sPath);
		}
	}

	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
	Runs a program from the current folder or a folder in PATH, or from another folder if the command contains a path.
		The extension is optional. Returns false if there is no such file. See FindProgram() in API.h.

	With bStart, it runs at the same time on a console of its own, and this returns at once.
*/
bool FileCommands::RunProgram(const char *sCommand, bool bStart, int *pExitCode)
{
	char sName[MAX_PATH_SIZE];
	char sPath[PROGRAM_MAX_PATH];
	const char *sArguments = sCommand;

	if(!this->NextWord(&sArguments, sName) || !FindProgram(sName, sPath))
	{
		return false;
	}

	while(*sArguments == ' ' || *sArguments == '\t')
	{
		sArguments++;
	}

	//On a desktop, a program with windows runs next to this one, like when Desktop starts it: the prompt comes back.
	SYSDESKTOPINFO Info;
	const bool bWindows = IsWindowProgram(sPath) && Desktop::GetInfo(&Info);
	bStart = bStart || bWindows;

	uint uId = 0;
	const uint uResult = bStart ? ::StartProgram(sPath, sArguments, &uId) : ::RunProgram(sPath, sArguments, pExitCode);
	if(uResult != PROGRAM_EXITED)
	{
		*pExitCode = EXIT_FAILED;
	}
	switch(uResult)
	{
		case PROGRAM_EXITED:
			if(bStart && !bWindows)
			{
				printf("\nStarted program %u. Switch %u shows it, Alt+F1 comes back here.", uId, uId);
			}
			break;
		case PROGRAM_CRASHED: //The kernel has already shown why.
		case PROGRAM_KILLED:
			break;
		case PROGRAM_FILE_ERROR:
			this->PrintError(sPath);
			break;
		case PROGRAM_WRONG_VERSION:
			printf("\nThis program was built for another version of TediOS. Run Install from the CD or the USB stick to update the programs.");
			break;
		case PROGRAM_NO_MEMORY:
			printf("\nThere is not enough memory to run this program.");
			break;

		default:
			printf("\nThis file is not a program: ");
			Console::PutS(sPath);
			break;
	}

	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Prints a number with zeros in front, to the width of two digits.
static void PrintTwoDigits(uint uValue)
{
	printf("%s%u", uValue < 10 ? "0" : "", uValue);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileCommands::List(const char *sPath)
{
	SYSFILEINFO *pInfo = (SYSFILEINFO *)calloc(sizeof(SYSFILEINFO), DIR_ENTRIES_PER_CALL);
	if(!pInfo)
	{
		return;
	}

	uint uPosition = 0;
	uint uFiles = 0;
	uint uFolders = 0;
	uint uBytes = 0;
	uint uCount;
	char sSize[64];
	bool bCancel = false;

	Keyboard::KillCommand(false);
	printf("\n");

	while(!bCancel && (uCount = FileSystem::ReadFolder(sPath, &uPosition, pInfo, DIR_ENTRIES_PER_CALL)) != 0)
	{
		if(uCount == FILE_ERROR)
		{
			this->PrintError(sPath);
			free(pInfo);
			return;
		}

		for(uint uIndex = 0; uIndex < uCount && !(bCancel = Keyboard::KillCommand()); uIndex++)
		{
			SYSFILEINFO *pFile = &pInfo[uIndex];

			printf("%u-", pFile->Modified.uYear);
			PrintTwoDigits(pFile->Modified.uMonth);
			Console::PutCh('-');
			PrintTwoDigits(pFile->Modified.uDay);
			Console::PutCh(' ');
			PrintTwoDigits(pFile->Modified.uHour);
			Console::PutCh(':');
			PrintTwoDigits(pFile->Modified.uMinute);

			if(pFile->uAttributes & FILEATTRIB_FOLDER)
			{
				strcpy(sSize, "<DIR>");
				uFolders++;
			}
			else{
				snprintf(sSize, sizeof(sSize), "%u", pFile->uSize);
				uFiles++;
				uBytes += pFile->uSize;
			}
			for(uint uLength = strlen(sSize); uLength < 12; uLength++)
			{
				Console::PutCh(' ');
			}
			printf("%s  ", sSize);
			Console::PutS(pFile->sName);
			Console::PutCh('\n');
		}
	}

	free(pInfo);

	printf("\nFiles: %u (%s)", uFiles, FriendlySize(uBytes, sSize, sizeof(sSize), 2));
	printf(", Folders: %u", uFolders);
	uint uFree;
	if(FileSystem::GetFreeSpace(sPath, &uFree))
	{
		printf(", Free: %s", FriendlySize(uFree, sSize, sizeof(sSize), 2));
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileCommands::ChangeFolder(const char *sPath)
{
	SYSFILEINFO Info;
	if(!FileSystem::GetFileInfo(sPath, &Info))
	{
		this->PrintError(sPath);
	}
	else if(!(Info.uAttributes & FILEATTRIB_FOLDER))
	{
		printf("\nThat is not a folder: ");
		Console::PutS(sPath);
	}
	else{
		strcpy(this->sFolder, sPath);
		SetCurrentFolder(this->sFolder); //Programs start in it.
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileCommands::MakeFolder(const char *sPath)
{
	if(!FileSystem::CreateFolder(sPath))
	{
		this->PrintError(sPath);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileCommands::RemoveFolder(const char *sPath)
{
	if(!FileSystem::DeleteFolder(sPath))
	{
		this->PrintError(sPath);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileCommands::Delete(const char *sPath)
{
	if(!FileSystem::DeleteFile(sPath))
	{
		this->PrintError(sPath);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileCommands::Type(const char *sPath)
{
	File Input(sPath, FILE_READ);
	if(!Input.IsOpen())
	{
		this->PrintError(sPath);
		return;
	}

	char sText[513];
	uint uBytes;

	Keyboard::KillCommand(false);
	printf("\n");

	while((uBytes = Input.Read(sText, sizeof(sText) - 1)) != 0 && !Keyboard::KillCommand())
	{
		if(uBytes == FILE_ERROR)
		{
			this->PrintError(sPath);
			break;
		}

		//The file does not have to be text.
		for(uint uIndex = 0; uIndex < uBytes; uIndex++)
		{
			if(sText[uIndex] == '\0' || sText[uIndex] == '\b')
			{
				sText[uIndex] = '.';
			}
		}
		sText[uBytes] = '\0';
		Console::PutS(sText);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Asks before replacing a file.
bool FileCommands::MayReplace(const char *sPath)
{
	SYSFILEINFO Info;
	return !FileSystem::GetFileInfo(sPath, &Info) || (Info.uAttributes & FILEATTRIB_FOLDER) || this->Confirm("Overwrite", sPath);
}

//Returns false if it failed or was canceled.
bool FileCommands::CreateFile(const char *sPath, File *pFile)
{
	if(!this->MayReplace(sPath))
	{
		return false;
	}

	if(!pFile->Open(sPath, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE))
	{
		this->PrintError(sPath);
		return false;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileCommands::Write(const char *sPath)
{
	File Output;
	if(!this->CreateFile(sPath, &Output))
	{
		return;
	}

	char sLine[515];
	int iLength = 0;

	printf("\nType the text, and an empty line or Ctrl+C to stop.\n");

	while(Keyboard::GetText(sLine, sizeof(sLine) - 3, &iLength) && iLength > 0)
	{
		printf("\n");
		strcpy(sLine + iLength, "\r\n");
		if(Output.Write(sLine, iLength + 2) != (uint)iLength + 2)
		{
			this->PrintError(sPath);
			break;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Renames or moves a file or folder, also to another disk. Moving to a folder keeps the name.
void FileCommands::Move(const char *sSource, char *sTarget)
{
	SYSFILEINFO Info;
	if(FileSystem::GetFileInfo(sTarget, &Info) && (Info.uAttributes & FILEATTRIB_FOLDER))
	{
		const char *sName = sSource + LastIndexOf(sSource, '\\') + 1;
		uint uLength = strlen(sTarget);
		if(uLength + 1 + strlen(sName) >= MAX_PATH_SIZE)
		{
			printf("\nThe path is too long.");
			return;
		}
		if(sTarget[uLength - 1] != '\\')
		{
			strcat(sTarget, "\\");
		}
		strcat(sTarget, sName);
	}

	FILEOPERATION Operation;
	StartOperation(&Operation);
	if(!FileSystem::Move(sSource, sTarget, &Operation))
	{
		::PrintError(&Operation);
	}
	this->CheckFolder(); //The current folder may have been moved.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileCommands::Copy(const char *sSource, char *sTarget)
{
	//Copying to a folder keeps the name.
	SYSFILEINFO Info;
	if(FileSystem::GetFileInfo(sTarget, &Info) && (Info.uAttributes & FILEATTRIB_FOLDER))
	{
		const char *sName = sSource + LastIndexOf(sSource, '\\') + 1;
		uint uLength = strlen(sTarget);
		if(uLength + 1 + strlen(sName) >= MAX_PATH_SIZE)
		{
			printf("\nThe path is too long.");
			return;
		}
		if(sTarget[uLength - 1] != '\\')
		{
			strcat(sTarget, "\\");
		}
		strcat(sTarget, sName);
	}

	if(strcmpi(sSource, sTarget) == 0)
	{
		printf("\nA file can not be copied to itself.");
		return;
	}

	if(!FileSystem::GetFileInfo(sSource, &Info))
	{
		this->PrintError(sSource);
		return;
	}
	if(!this->MayReplace(sTarget))
	{
		return;
	}
	FILEOPERATION Operation;
	StartOperation(&Operation);
	if(!FileSystem::CopyFile(sSource, sTarget, &Operation))
	{
		::PrintError(&Operation);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
