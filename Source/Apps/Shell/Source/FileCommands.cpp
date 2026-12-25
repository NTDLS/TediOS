////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CFILES_CPP_
#define _CFILES_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The shell commands for files and directories: Dir, Tree, Cd, Md, Rd, Type, Write, Copy, Move, Ren and Del. Also starts applications.

    The kernel only understands complete paths, so this keeps track of the current directory.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"

#include "../../../Common/Application/API.h"
#include "FileCommands.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define DIR_ENTRIES_PER_CALL	16
#define TREE_MAX_PREFIX			256		//The lines in front of a name. Deeper directories are left out.

#define OPTION(cLetter)			(1u << ((cLetter) - 'A'))

typedef struct _tag_File_Command {
	const char *sName;
	uint uMinWords;
	uint uMaxWords;
	uint uOptions;				//OPTION() of each that it knows. Without any, a word like "/x" is a path.
	void (FileCommands::*pRun)(void);
	const char *sUsage;
} FILECOMMAND;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

FileCommands::FileCommands(void)
{
	strcpy(this->sDirectory, GetCurrentDirectory());	//Of the shell or application that started this one.
	this->bFailed = false;
	this->bAll = false;
	this->uOptions = 0;
	this->uWords = 0;
	this->CheckDirectory();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Makes sure that the current directory still exists, the disk could have been formatted. Otherwise it is the first hard disk, or without one the
//	disk or CD that TediOS started from, also while the disc is out. It is empty if there is nothing.
void FileCommands::CheckDirectory(void)
{
	SYSFILEINFO Info;
	if(this->sDirectory[0] != '\0' && FileSystem::GetFileInfo(this->sDirectory, &Info) && (Info.uAttributes & FILEATTRIB_DIRECTORY))
	{
		return;
	}

	SYSSFSDISKINFO Disk;
	if((this->sDirectory[0] != '\0' && FileSystem::GetDisk(this->sDirectory, &Disk)) || FileSystem::GetDisk("\\", &Disk))
	{
		snprintf(this->sDirectory, sizeof(this->sDirectory), "%c:\\", Disk.cIdentifier);
		SetCurrentDirectory(this->sDirectory); //Applications start in it.
	}
	else if(FileSystem::GetBootDisk())
	{
		snprintf(this->sDirectory, sizeof(this->sDirectory), "%c:\\", FileSystem::GetBootDisk());
		SetCurrentDirectory(this->sDirectory);
	}
	else{
		this->sDirectory[0] = '\0';
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void StartLine(void)
{
	StartResult("\n");
}

void StartResult(const char *sBetween)
{
	ushort uX, uY;
	Console::GetXY(&uX, &uY);
	if(uX > 0)
	{
		Console::PutS(sBetween);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileCommands::RefreshDirectory(void)
{
	snprintf(this->sDirectory, sizeof(this->sDirectory), "%s", GetCurrentDirectory());
}

void FileCommands::PrintPrompt(void)
{
	this->CheckDirectory();
	Console::PutS(this->sDirectory);
	Console::PutS("> ");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Makes a complete path out of what the user typed, see FullPath() in API.h.
bool FileCommands::FullPath(const char *sPath, char *sOut)
{
	if(!::FullPath(sPath, sOut))
	{
		this->Fail("The path is too long.");
		return false;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Copies the next word of the command to sOut, with the same rules as for the arguments of an application.
bool FileCommands::NextWord(const char **sText, char *sOut)
{
	sOut[0] = '\0';
	return NextArgument(sText, sOut, MAX_PATH_SIZE) && sOut[0];
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileCommands::PrintError(const char *sPath)
{
	this->bFailed = true;
	StartLine();
	printf("%s: ", FileSystem::LastErrorText());
	Console::PutS(sPath);
}

void FileCommands::PrintError(const FILEOPERATION *pOperation)
{
	this->bFailed = true;
	if(pOperation->uError == SFSERROR_CANCELED)
	{
		StartLine();
		printf("Canceled.");
		return;
	}
	StartLine();
	printf("%s: ", FileSystem::ErrorText(pOperation->uError));
	Console::PutS(pOperation->sPath);
}

//Something else than the file system does not allow it.
void FileCommands::Fail(const char *sText, const char *sPath)
{
	this->bFailed = true;
	StartLine();
	printf("%s", sText);
	Console::PutS(sPath);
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

//Asks a question. Without anybody to see it, the answer is no. A is yes for the rest of the command.
bool FileCommands::Confirm(const char *sQuestion, const char *sPath, bool bMore)
{
	if(this->bAll)
	{
		return true;
	}
	if(IsOutputPiped())
	{
		this->Fail("Not done, because nobody can answer the question for it: ", sPath);
		return false;
	}
	StartLine();
	printf("%s ", sQuestion);
	Console::PutS(sPath);
	Console::PutS(bMore ? "? (Yes, No, All) " : "? (Y/N) ");
	const char cKey = Keyboard::GetAnswer(bMore ? "YNA" : "YN"); //0 for CTRL+C.
	this->bAll = this->bAll || cKey == 'A';
	return cKey == 'Y' || cKey == 'A';
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static const FILECOMMAND gFileCommands[] = {
	{ "Dir", 0, 1, OPTION('B'), &FileCommands::List, "Dir [directory or *.txt] [/B only the names]" },
	{ "Tree", 0, 1, OPTION('F'), &FileCommands::Tree, "Tree [directory] [/F also the files]" },
	{ "Cd", 0, 1, OPTION('D'), &FileCommands::ChangeDirectory, "Cd [directory] [/D means nothing here: this also goes to another disk]" },
	{ "Md", 1, MAX_WORDS, 0, &FileCommands::MakeDirectory, "Md <directory>" },
	{ "Rd", 1, 1, OPTION('S') | OPTION('Q'), &FileCommands::RemoveDirectory, "Rd <directory> [/S with everything in it] [/Q no question]" },
	{ "Type", 1, MAX_WORDS, 0, &FileCommands::Type, "Type <files>" },
	{ "Write", 1, 1, OPTION('Y'), &FileCommands::Write, "Write <file> [/Y no question]" },
	{ "Copy", 2, 2, OPTION('S') | OPTION('Y'), &FileCommands::CopyCommand, "Copy <from> <to> [/S also directories] [/Y no questions]" },
	{ "Move", 2, 2, 0, &FileCommands::MoveCommand, "Move <from> <to>" },
	{ "Ren", 2, 2, 0, &FileCommands::Rename, "Ren <name> <new name>" },
	{ "Del", 1, MAX_WORDS, OPTION('Q'), &FileCommands::Delete, "Del <files> [/Q no question]" }
};

//The command at the start of a line, NULL if it is not one of these. "D:", "cd.." and "cd\" are Cd.
static const FILECOMMAND *FindCommand(const char *sCommand)
{
	uint uLength = 0;
	while(sCommand[uLength] && sCommand[uLength] != ' ' && sCommand[uLength] != '\t')
	{
		uLength++;
	}
	const bool bDrive = uLength == 2 && sCommand[1] == ':';
	const bool bCd = uLength > 2 && strnicmp(sCommand, "Cd", 2) == 0 && (sCommand[2] == '.' || sCommand[2] == '\\' || sCommand[2] == '/');
	for(uint uCommand = 0; uCommand < sizeof(gFileCommands) / sizeof(gFileCommands[0]); uCommand++)
	{
		const FILECOMMAND *pCommand = &gFileCommands[uCommand];
		if((strlen(pCommand->sName) == uLength && strnicmp(pCommand->sName, sCommand, uLength) == 0)
			|| ((bDrive || bCd) && strcmp(pCommand->sName, "Cd") == 0))
		{
			return pCommand;
		}
	}
	return NULL;
}

const char *FileCommands::CommandName(uint uIndex)
{
	return (uIndex < sizeof(gFileCommands) / sizeof(gFileCommands[0])) ? gFileCommands[uIndex].sName : NULL;
}

bool FileCommands::IsCommand(const char *sCommand)
{
	return FindCommand(sCommand) != NULL;
}

//Splits what follows the name into words and options. Returns false after an error.
bool FileCommands::ReadWords(const char *sPos, uint uKnown)
{
	char sWord[MAX_PATH_SIZE];
	uint uUsed = 0;
	this->uWords = 0;
	this->uOptions = 0;
	for(;;)
	{
		while(*sPos == ' ' || *sPos == '\t')
		{
			sPos++;
		}
		if(!*sPos)
		{
			return true;
		}
		const bool bOption = uKnown && *sPos == '/';	//Not after a quote.
		(void)this->NextWord(&sPos, sWord);
		if(bOption && sWord[1] && !sWord[2])
		{
			const char cLetter = ToUpper(sWord[1]);
			const uint uOption = (cLetter >= 'A' && cLetter <= 'Z') ? OPTION(cLetter) : 0;
			if(!(uKnown & uOption))
			{
				this->Fail("There is no option ", sWord);
				return false;
			}
			this->uOptions |= uOption;
			continue;
		}
		const uint uLength = strlen(sWord) + 1;
		if(this->uWords == MAX_WORDS || uUsed + uLength > sizeof(this->sText))
		{
			this->Fail("These are too many names.");
			return false;
		}
		this->pWords[this->uWords++] = this->sText + uUsed;
		strcpy(this->sText + uUsed, sWord);
		uUsed += uLength;
	}
}

//Returns false if this is not a command for files or directories.
bool FileCommands::Execute(const char *sCommand)
{
	const FILECOMMAND *pCommand = FindCommand(sCommand);
	this->bFailed = false;
	this->bAll = false;
	if(!pCommand)
	{
		return false;
	}

	if(sCommand[1] == ':')
	{
		char sRoot[4] = { sCommand[0], ':', '\\', '\0' };
		if(this->ReadWords(sRoot, 0))
		{
			this->ChangeDirectory();
		}
		return true;
	}
	if(!this->ReadWords(sCommand + strlen(pCommand->sName), pCommand->uOptions))
	{
		return true;
	}
	if(this->uWords < pCommand->uMinWords || this->uWords > pCommand->uMaxWords)
	{
		this->Fail("Usage: ", pCommand->sUsage);
		StartLine();
		printf("Place a name that contains spaces between quotes.");
		return true;
	}
	this->bAll = (this->uOptions & (OPTION('Y') | OPTION('Q'))) != 0;
	Keyboard::KillCommand(false);
	(this->*pCommand->pRun)();
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
	Finds the application in the first word of a command: in the current directory or a directory in PATH, or in another directory if there
		is a path. The extension is optional. sArguments becomes what follows. False if there is no such file.
*/
bool FileCommands::FindInCommand(const char *sCommand, char *sPath, const char **sArguments)
{
	char sName[MAX_PATH_SIZE];
	if(!this->NextWord(&sCommand, sName) || !FindApplication(sName, sPath) || strcmpi(sPath + LastIndexOf(sPath, '.'), BATCH_EXTENSION) == 0)
	{
		return false; //A batch file is not an application, also with its whole name.
	}
	while(*sCommand == ' ' || *sCommand == '\t')
	{
		sCommand++;
	}
	*sArguments = sCommand;
	return true;
}

//Why it did not start. Nothing if it did: the kernel has already displayed why it crashed.
void FileCommands::PrintStartError(const char *sPath, uint uResult)
{
	switch(uResult)
	{
		case PROCESS_EXITED:
		case PROCESS_CRASHED:
		case PROCESS_KILLED:
			break;
		case PROCESS_FILE_ERROR:
			this->PrintError(sPath);
			break;
		case PROCESS_WRONG_VERSION:
		case PROCESS_WRONG_LIBRARY:
			StartLine();
			printf("%s %s. Run Install from the CD or the USB stick to update the applications.", sPath, StartErrorText(uResult));
			break;
		default:
			StartLine();
			printf("%s %s.", sPath, StartErrorText(uResult));
			break;
	}
}

/*
	Runs an application, see FindInCommand(). Returns false if there is no such file.

	With bStart, it runs at the same time on a console of its own, and this returns at once.
*/
bool FileCommands::RunApplication(const char *sCommand, bool bStart, int *pExitCode)
{
	char sPath[APPLICATION_MAX_PATH];
	const char *sArguments;
	if(!this->FindInCommand(sCommand, sPath, &sArguments))
	{
		return false;
	}

	//On a desktop, an application with windows runs next to this one, like when Desktop starts it: the prompt comes back.
	SYSDESKTOPINFO Info;
	const bool bWindows = IsWindowApplication(sPath) && Desktop::GetInfo(&Info);
	bStart = bStart || bWindows;

	uint uId = 0;
	const uint uResult = bStart ? ::StartApplication(sPath, sArguments, &uId) : ::RunApplication(sPath, sArguments, pExitCode);
	if(uResult != PROCESS_EXITED)
	{
		*pExitCode = EXIT_FAILED;
		this->PrintStartError(sPath, uResult);
	}
	else if(bStart && !bWindows)
	{
		StartLine();
		printf("Started process with PID %u. Switch %u, Alt+F1 to switch back.", uId, uId);
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Dir: a directory, or the files in it that match a pattern.
void FileCommands::List(void)
{
	char sPath[MAX_PATH_SIZE];
	char sPattern[MAX_PATH_SIZE];
	if(!this->FullPath(this->uWords ? this->pWords[0] : "", sPath))
	{
		return;
	}
	sPattern[0] = '\0';
	if(FileSystem::HasPattern(sPath))
	{
		const int iSlash = LastIndexOf(sPath, '\\');
		strcpy(sPattern, sPath + iSlash + 1);
		sPath[iSlash + (iSlash == 2 ? 1 : 0)] = '\0'; //"C:\" keeps it.
	}
	const bool bNames = (this->uOptions & OPTION('B')) != 0;

	SYSFILEINFO *pInfo = (SYSFILEINFO *)calloc(sizeof(SYSFILEINFO), DIR_ENTRIES_PER_CALL);
	if(!pInfo)
	{
		return;
	}

	uint uPosition = 0;
	uint uFiles = 0;
	uint uDirectories = 0;
	ui64 uBytes = 0;
	uint uCount;
	char sSize[64];
	char sTime[PREFERENCES_TEXT_SIZE];
	const Preferences Prefs;
	const uint uTimeWidth = Prefs.FileTimeWidth();
	bool bCancel = false;

	StartLine();

	while(!bCancel && (uCount = FileSystem::ReadDirectory(sPath, &uPosition, pInfo, DIR_ENTRIES_PER_CALL)) != 0)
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
			if(sPattern[0] && !FileSystem::MatchesPattern(pFile->sName, sPattern))
			{
				continue;
			}
			if(bNames)
			{
				Console::PutS(pFile->sName);
				Console::PutCh('\n');
				continue;
			}

			Prefs.FormatFileTime(&pFile->Modified, sTime, sizeof(sTime));
			Console::PutS(sTime);
			for(uint uLength = strlen(sTime); uLength < uTimeWidth; uLength++)
			{
				Console::PutCh(' ');
			}

			if(pFile->uAttributes & FILEATTRIB_DIRECTORY)
			{
				strcpy(sSize, "<DIR>");
				uDirectories++;
			}
			else{
				snprintf(sSize, sizeof(sSize), "%llu", pFile->uSize);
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
	if(bNames)
	{
		return;
	}

	printf("\nFiles: %u (%s)", uFiles, FriendlySize(sSize, sizeof(sSize), uBytes, 2));
	printf(", Directories: %u", uDirectories);
	ui64 uFree;
	if(FileSystem::GetFreeSpace(sPath, &uFree))
	{
		printf(", Free: %s", FriendlySize(sSize, sizeof(sSize),uFree, 2));
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Prints what is in the directory sPath, with the lines sPrefix in front of it. Both are longer on the way down.
void FileCommands::PrintTree(char *sPath, char *sPrefix, uint *pDirectories, uint *pFiles)
{
	const bool bPiped = IsOutputPiped(); //Lines that every editor can display.
	const bool bFiles = (this->uOptions & OPTION('F')) != 0;
	const uint uPath = strlen(sPath);
	const uint uPrefix = strlen(sPrefix);
	const bool bSlash = sPath[uPath - 1] != '\\';
	if(uPath + 3 > MAX_PATH_SIZE || uPrefix + 8 > TREE_MAX_PREFIX)
	{
		return;
	}
	strcat(sPath, bSlash ? "\\*" : "*");
	uint uCount;
	SYSFILEINFO *pItems = FileSystem::ListMatches(sPath, &uCount);
	sPath[uPath] = '\0';
	if(!pItems)
	{
		this->PrintError(sPath);
		printf("\n");
		return;
	}

	uint uLeft = 0;
	for(uint uItem = 0; uItem < uCount; uItem++)
	{
		uLeft += (bFiles || (pItems[uItem].uAttributes & FILEATTRIB_DIRECTORY)) ? 1 : 0;
	}
	//The files first, so that they are next to the name of their directory.
	for(uint uRound = bFiles ? 0 : 1; uRound < 2; uRound++)
	{
		for(uint uItem = 0; uItem < uCount && !Keyboard::KillCommand(); uItem++)
		{
			const SYSFILEINFO *pItem = &pItems[uItem];
			const bool bDirectory = (pItem->uAttributes & FILEATTRIB_DIRECTORY) != 0;
			if(bDirectory != (uRound == 1))
			{
				continue;
			}
			const bool bLast = --uLeft == 0;
			Console::PutS(sPrefix);
			Console::PutS(bPiped ? (bLast ? "`-- " : "|-- ") : (bLast ? "\xC0\xC4\xC4 " : "\xC3\xC4\xC4 "));
			Console::PutS(pItem->sName);
			Console::PutCh('\n');
			(*(bDirectory ? pDirectories : pFiles))++;
			if(bDirectory && uPath + 1 + strlen(pItem->sName) < MAX_PATH_SIZE)
			{
				strcat(sPath, bSlash ? "\\" : "");
				strcat(sPath, pItem->sName);
				strcat(sPrefix, bLast ? "    " : bPiped ? "|   " : "\xB3   ");
				this->PrintTree(sPath, sPrefix, pDirectories, pFiles);
				sPath[uPath] = '\0';
				sPrefix[uPrefix] = '\0';
			}
		}
	}
	free(pItems);
}

void FileCommands::Tree(void)
{
	char sPath[MAX_PATH_SIZE];
	char sPrefix[TREE_MAX_PREFIX];
	SYSFILEINFO Info;
	uint uDirectories = 0;
	uint uFiles = 0;
	if(!this->FullPath(this->uWords ? this->pWords[0] : "", sPath))
	{
		return;
	}
	if(!FileSystem::GetFileInfo(sPath, &Info))
	{
		this->PrintError(sPath);
		return;
	}
	sPrefix[0] = '\0';
	StartLine();
	Console::PutS(sPath);
	printf("\n");
	this->PrintTree(sPath, sPrefix, &uDirectories, &uFiles);
	printf("\nDirectories: %u", uDirectories);
	if(this->uOptions & OPTION('F'))
	{
		printf(", Files: %u", uFiles);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileCommands::ChangeDirectory(void)
{
	char sPath[MAX_PATH_SIZE];
	SYSFILEINFO Info;
	if(!this->uWords)
	{
		StartLine();
		Console::PutS(this->sDirectory);
		return;
	}
	if(!this->FullPath(this->pWords[0], sPath))
	{
		return;
	}
	if(!FileSystem::GetFileInfo(sPath, &Info))
	{
		this->PrintError(sPath);
	}
	else if(!(Info.uAttributes & FILEATTRIB_DIRECTORY))
	{
		this->Fail("That is not a directory: ", sPath);
	}
	else{
		SetCurrentDirectory(sPath); //Applications start in it.
		this->RefreshDirectory();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileCommands::MakeDirectory(void)
{
	char sPath[MAX_PATH_SIZE];
	for(uint uWord = 0; uWord < this->uWords && this->FullPath(this->pWords[uWord], sPath); uWord++)
	{
		//First those that it is in, which can be there already. The last one gives the error.
		for(char *sChar = sPath + 3; *sChar; sChar++)
		{
			SYSFILEINFO Info;
			if(*sChar == '\\')
			{
				*sChar = '\0';
				if(!FileSystem::GetFileInfo(sPath, &Info))
				{
					(void)FileSystem::CreateDirectory(sPath);
				}
				*sChar = '\\';
			}
		}
		if(!FileSystem::CreateDirectory(sPath))
		{
			this->PrintError(sPath);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileCommands::RemoveDirectory(void)
{
	char sPath[MAX_PATH_SIZE];
	SYSFILEINFO Info;
	if(!this->FullPath(this->pWords[0], sPath))
	{
		return;
	}
	if(!(this->uOptions & OPTION('S')))
	{
		if(!FileSystem::DeleteDirectory(sPath))
		{
			this->PrintError(sPath);
		}
		return;
	}

	if(strlen(sPath) <= 3)
	{
		this->Fail("Use Format to delete everything on a disk: ", sPath);
		return;
	}
	if(!FileSystem::GetFileInfo(sPath, &Info))
	{
		this->PrintError(sPath);
		return;
	}
	if(!(Info.uAttributes & FILEATTRIB_DIRECTORY))
	{
		this->Fail("That is not a directory: ", sPath);
		return;
	}
	if(!this->Confirm("Delete everything in", sPath, false))
	{
		return;
	}
	FILEOPERATION Operation;
	StartOperation(&Operation);
	if(!FileSystem::DeleteTree(sPath, &Operation))
	{
		this->PrintError(&Operation);
	}
	this->CheckDirectory(); //The current directory may have been in it.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Everything that a word stands for: the file itself, or all that match a pattern. sPath gets the complete path, which ends with the pattern.
//	Release it with free(). NULL after an error, also when nothing matches.
SYSFILEINFO *FileCommands::FindFiles(const char *sWord, char *sPath, uint *pCount)
{
	if(!this->FullPath(sWord, sPath))
	{
		return NULL;
	}
	if(!FileSystem::HasPattern(sPath))
	{
		SYSFILEINFO *pInfo = (SYSFILEINFO *)malloc(sizeof(SYSFILEINFO));
		*pCount = 1;
		if(pInfo && !FileSystem::GetFileInfo(sPath, pInfo))
		{
			this->PrintError(sPath);
			free(pInfo);
			return NULL;
		}
		return pInfo;
	}
	SYSFILEINFO *pItems = FileSystem::ListMatches(sPath, pCount);
	if(!pItems)
	{
		this->PrintError(sPath);
	}
	else if(!*pCount)
	{
		this->Fail("No file matches ", sPath);
		free(pItems);
		return NULL;
	}
	return pItems;
}

//Puts a name in the place of the last part of a path. False if it gets too long.
bool FileCommands::SetName(char *sPath, const char *sName)
{
	const uint uStart = LastIndexOf(sPath, '\\') + 1;
	if(uStart + strlen(sName) >= MAX_PATH_SIZE)
	{
		this->Fail("The path is too long.");
		return false;
	}
	strcpy(sPath + uStart, sName);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileCommands::Delete(void)
{
	char sPath[MAX_PATH_SIZE];
	for(uint uWord = 0; uWord < this->uWords && !Keyboard::KillCommand(); uWord++)
	{
		uint uCount;
		SYSFILEINFO *pItems = this->FindFiles(this->pWords[uWord], sPath, &uCount);
		if(!pItems)
		{
			continue;
		}
		const bool bPattern = FileSystem::HasPattern(sPath);
		uint uFiles = 0;
		for(uint uItem = 0; uItem < uCount; uItem++)
		{
			uFiles += (pItems[uItem].uAttributes & FILEATTRIB_DIRECTORY) ? 0 : 1;
		}
		char sQuestion[64];
		snprintf(sQuestion, sizeof(sQuestion), "Delete %u files,", uFiles);
		uint uDeleted = 0;
		if(bPattern && !uFiles)
		{
			this->Fail("Only directories match, see Rd: ", sPath);
		}
		else if(!bPattern || uFiles < 2 || this->Confirm(sQuestion, sPath, false))
		{
			for(uint uItem = 0; uItem < uCount && !Keyboard::KillCommand(); uItem++)
			{
				if((bPattern && (pItems[uItem].uAttributes & FILEATTRIB_DIRECTORY)) || (bPattern && !this->SetName(sPath, pItems[uItem].sName)))
				{
					continue;
				}
				if(FileSystem::DeleteFile(sPath))
				{
					uDeleted++;
				}
				else{
					this->PrintError(sPath);
				}
			}
		}
		if(bPattern && uDeleted)
		{
			StartLine();
			printf("%u file%s deleted.", uDeleted, uDeleted == 1 ? "" : "s");
		}
		free(pItems);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Prints one file. False if the command should stop.
bool FileCommands::PrintFile(const char *sPath)
{
	File Input(sPath, FILE_READ);
	if(!Input.IsOpen())
	{
		this->PrintError(sPath);
		return true;
	}

	char sText[4097];
	uint uBytes;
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
	return !Keyboard::KillCommand();
}

void FileCommands::Type(void)
{
	char sPath[MAX_PATH_SIZE];
	bool bFirst = true;
	for(uint uWord = 0; uWord < this->uWords && !Keyboard::KillCommand(); uWord++)
	{
		uint uCount;
		SYSFILEINFO *pItems = this->FindFiles(this->pWords[uWord], sPath, &uCount);
		if(!pItems)
		{
			continue;
		}
		if(bFirst)
		{
			StartLine();
			bFirst = false;
		}
		const bool bPattern = FileSystem::HasPattern(sPath);
		for(uint uItem = 0; uItem < uCount; uItem++)
		{
			if((bPattern && ((pItems[uItem].uAttributes & FILEATTRIB_DIRECTORY) || !this->SetName(sPath, pItems[uItem].sName))))
			{
				continue;
			}
			if(!this->PrintFile(sPath))
			{
				break;
			}
		}
		free(pItems);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Asks before replacing a file.
bool FileCommands::MayReplace(const char *sPath)
{
	SYSFILEINFO Info;
	return !FileSystem::GetFileInfo(sPath, &Info) || (Info.uAttributes & FILEATTRIB_DIRECTORY) || this->Confirm("Overwrite", sPath, true);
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

//Write: also from the input, as in "dir | write list.txt".
void FileCommands::Write(void)
{
	char sPath[MAX_PATH_SIZE];
	File Output;
	if(!this->FullPath(this->pWords[0], sPath) || !this->CreateFile(sPath, &Output))
	{
		return;
	}

	const bool bInput = HasPipeInput();
	if(!bInput)
	{
		StartLine();
		printf("Type the text, and an empty line or Ctrl+C to stop.\n");
	}

	uint uLength;
	char *sLine;
	while((sLine = Keyboard::GetLine(&uLength)) != NULL && (uLength > 0 || bInput))
	{
		if(!bInput)
		{
			printf("\n");
		}
		if((uLength && Output.Write(sLine, uLength) != uLength) || Output.Write("\r\n", 2) != 2)
		{
			this->PrintError(sPath);
			break;
		}
		free(sLine);
	}
	free(sLine); //After an error, or the empty line.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//If the target of a copy or a move is a directory, the name stays the same in it. False if the path gets too long.
bool FileCommands::AddNameToDirectory(const char *sSource, char *sTarget)
{
	SYSFILEINFO Info;
	if(!FileSystem::GetFileInfo(sTarget, &Info) || !(Info.uAttributes & FILEATTRIB_DIRECTORY))
	{
		return true;
	}
	const char *sName = sSource + LastIndexOf(sSource, '\\') + 1;
	const uint uLength = strlen(sTarget);
	if(uLength + 1 + strlen(sName) >= MAX_PATH_SIZE)
	{
		this->Fail("The path is too long.");
		return false;
	}
	if(sTarget[uLength - 1] != '\\')
	{
		strcat(sTarget, "\\");
	}
	strcat(sTarget, sName);
	return true;
}

//Renames or moves a file or directory, also to another disk. False if it failed.
bool FileCommands::Move(const char *sSource, const char *sTarget)
{
	FILEOPERATION Operation;
	StartOperation(&Operation);
	if(!FileSystem::Move(sSource, sTarget, &Operation))
	{
		this->PrintError(&Operation);
		return false;
	}
	return true;
}

//Copies a file, or a directory with everything in it. False if it was not copied.
bool FileCommands::Copy(const char *sSource, const char *sTarget, bool bDirectory)
{
	SYSFILEINFO Info;
	if(strcmpi(sSource, sTarget) == 0)
	{
		this->Fail("A file can not be copied to itself: ", sSource);
		return false;
	}
	if(bDirectory ? (FileSystem::GetFileInfo(sTarget, &Info) && !this->Confirm("Add to it, and replace files in", sTarget, true)) : !this->MayReplace(sTarget))
	{
		return false;
	}
	FILEOPERATION Operation;
	StartOperation(&Operation);
	if(!(bDirectory ? FileSystem::CopyTree(sSource, sTarget, &Operation) : FileSystem::CopyFile(sSource, sTarget, &Operation)))
	{
		this->PrintError(&Operation);
		return false;
	}
	return true;
}

//Copy and Move: one file or directory, or all that match a pattern into a directory.
void FileCommands::CopyOrMove(bool bMove)
{
	char sSource[MAX_PATH_SIZE];
	char sTarget[MAX_PATH_SIZE];
	char sTo[MAX_PATH_SIZE];
	SYSFILEINFO Info;
	uint uCount;
	if(!this->FullPath(this->pWords[1], sTarget))
	{
		return;
	}
	SYSFILEINFO *pItems = this->FindFiles(this->pWords[0], sSource, &uCount);
	if(!pItems)
	{
		return;
	}
	const bool bPattern = FileSystem::HasPattern(sSource);
	const bool bDirectories = bMove || (this->uOptions & OPTION('S'));
	if(bPattern && (!FileSystem::GetFileInfo(sTarget, &Info) || !(Info.uAttributes & FILEATTRIB_DIRECTORY)))
	{
		this->Fail("Several files need a directory that exists: ", sTarget);
		free(pItems);
		return;
	}
	uint uDone = 0;
	uint uLeftOut = 0;
	for(uint uItem = 0; uItem < uCount && !Keyboard::KillCommand(); uItem++)
	{
		const bool bDirectory = (pItems[uItem].uAttributes & FILEATTRIB_DIRECTORY) != 0;
		if(bDirectory && !bDirectories)
		{
			uLeftOut++;
			continue;
		}
		strcpy(sTo, sTarget);
		if((bPattern && !this->SetName(sSource, pItems[uItem].sName)) || !this->AddNameToDirectory(sSource, sTo))
		{
			break;
		}
		uDone += (bMove ? this->Move(sSource, sTo) : this->Copy(sSource, sTo, bDirectory)) ? 1 : 0;
	}
	free(pItems);
	if(bPattern && uDone)
	{
		StartLine();
		printf("%u %s.", uDone, bMove ? "moved" : "copied");
	}
	if(uLeftOut)
	{
		if(!bPattern)
		{
			this->Fail("That is a directory. Copy /S copies it with everything in it.");
		}
		else{
			StartLine();
			printf("%u director%s left out, use /S for those too.", uLeftOut, uLeftOut == 1 ? "y" : "ies");
		}
	}
	this->CheckDirectory(); //The current directory may have been moved.
}

void FileCommands::CopyCommand(void)
{
	this->CopyOrMove(false);
}

void FileCommands::MoveCommand(void)
{
	this->CopyOrMove(true);
}

//Only a new name, in the same directory, like the Ren of Windows.
void FileCommands::Rename(void)
{
	char sPath[MAX_PATH_SIZE];
	char sTarget[MAX_PATH_SIZE];
	const char *sName = this->pWords[1];
	if(IndexOf(sName, '\\') >= 0 || IndexOf(sName, '/') >= 0 || IndexOf(sName, ':') >= 0)
	{
		this->Fail("Ren only changes the name, use Move to move it to another directory.");
		return;
	}
	if(!this->FullPath(this->pWords[0], sPath))
	{
		return;
	}
	strcpy(sTarget, sPath);
	if(this->SetName(sTarget, sName))
	{
		(void)this->Move(sPath, sTarget);
		this->CheckDirectory();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
