////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SHELL_C_
#define _SHELL_C_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The command prompt. Reads the commands that the user types and executes them. A command that the shell does not know
        itself is started as a process, from the current directory or a directory in PATH.

    At the start it runs the commands in System\Startup.sh of the disk that TediOS started from, like "path C:\Tools;%PATH%". That is
        the CD, the USB stick or the hard disk, so the CD can start the installer. Without one there, C: is used. "shell nostartup"
        does not, which is what Cmd starts in its window: that happened already when TediOS started.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/OS.H"
#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"

#include "../../../Common/Application/API.h"
#include "FileCommands.h"

#include "CommandShell.h"
#include "Pipeline.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void CommandShell::DisplayHelp(void)
{
    printf("\n");
    printf("Shell commands:\n");
    printf("\t Now         : Displays the current date & time.\n");
    printf("\t Date        : Displays the current date.\n");
    printf("\t Time        : Displays the current time.\n");
    printf("\t TickCount   : Reads the TickCount timer.\n");
    printf("\t Memory      : Displays basic memory information.\n");

    //printf("\t Help       : Displays this help listing.\n");
    printf("\t Ver         : Displays the OS name & version.\n");
    printf("\t Cls         : Clears the screen.\n");

    printf("\t Echo        : Displays a text.\n");
    printf("\t Dir         : Lists files in a directory. /B only the names.\n");
    printf("\t Tree        : Displays the directories in a directory. /F also the files.\n");
    printf("\t Cd          : Changes the current directory.\n");
    printf("\t Md, Rd      : Creates or removes a directory. Rd /S also removes what is in it.\n");
    printf("\t Type        : Displays a file.\n");
    printf("\t Write       : Creates a text file.\n");
    printf("\t Copy        : Copies files. /S also directories, /Y replaces files without a question.\n");
    printf("\t Move        : Moves files or directories.\n");
    printf("\t Ren         : Renames a file or directory.\n");
    printf("\t Del         : Deletes files. /Q without a question.\n");

    printf("\t Set         : Displays, sets, or removes shell environment variables.\n");
    printf("\t Path        : Displays or sets a search path for executable files.\n");

    printf("\t Start       : Starts a process with its own console.\n");
    printf("\t Switch      : Switches to the console of a process, Alt+F1 comes back.\n");
    printf("\t Ps          : Lists running processes.\n");
    printf("\t Libs        : Lists the libraries in memory, and how many processes share each.\n");
    printf("\t Kill        : Terminates a process tree.\n");
    printf("\t Wait        : Waits until a process has ended, CTRL+C stops waiting.\n");

    printf("\t Reboot      : Reboots the system.\n");
    printf("\t Exit        : Safely ends your session.\n");

    //printf("\t @Crash      : Crashes the shell, to test that the kernel survives.\n");
    //printf("\t @Crash2     : Calculates for a moment, so it runs on another CPU, then crashes the shell.\n");

    printf("Anything else starts the application with that name in the current directory or in PATH.\n");
    printf("%%NAME%% is replaced by the value of the variable.\n");
    printf("Names can have * and ?, like *.txt, for Dir, Type, Copy, Move and Del.\n");
    printf("command > file writes the text of a command to a file, >> adds it, < file gives it one, and one | other gives it to the other one.\n");
    printf("For that: More displays it page by page, Find displays the lines with a text, Sort sorts the lines.");
}


////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int CommandShell::Run(void)
{
	//Where Install puts the applications, then those on the CD and the boot disk, until Startup.sh says otherwise. First those of the
	//	disk that TediOS started from, when that is not one of these.
	char sPath[8];
	if(!GetEnv("PATH", sPath, sizeof(sPath)))
	{
		char sDefault[sizeof(DEFAULT_PATH) + 16];
		const char cBoot = FileSystem::GetBootDisk();
		if(cBoot && cBoot != 'C' && cBoot != CD_DISK_LETTER && cBoot != BOOT_DISK_LETTER)
		{
			snprintf(sDefault, sizeof(sDefault), "%c:\\Apps;%s", cBoot, DEFAULT_PATH);
		}
		else{
			strcpy(sDefault, DEFAULT_PATH);
		}
		SetEnv("PATH", sDefault);
	}

	this->bRaw = strnicmp(GetArguments(), RAW_COMMAND, strlen(RAW_COMMAND)) == 0;
	if(this->bRaw)
	{
		char *sCommand = DuplicateText(GetArguments() + strlen(RAW_COMMAND));
		if(!sCommand)
		{
			printf("\nThere is not enough memory for the command.\n");
			return EXIT_FAILED;
		}
		this->iExitCode = 0;
		(void)this->ExecuteCommand(sCommand);
		free(sCommand);
		return this->iExitCode;
	}
	if(strnicmp(GetArguments(), ONE_COMMAND, strlen(ONE_COMMAND)) == 0)
	{
		(void)this->Execute(GetArguments() + strlen(ONE_COMMAND));
		printf("\n");
		return this->iExitCode;
	}

	printf("\n");
	if(strcmpi(GetArguments(), NO_STARTUP_FILE) != 0)
	{
		this->RunStartupFile();
	}

	while(true)
	{
		this->Files.PrintPrompt();
		char *sLine = Keyboard::GetLine();
		if(sLine)
		{
			const bool bExit = !this->Execute(sLine);
			free(sLine);
			printf("\n");
			if(bExit)
			{
				break;
			}
		}
		else if(HasPipeInput())
		{
			break; //The commands came from there, and that was the last one.
		}
	}

	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Where the startup file is: on the disk that TediOS started from, otherwise on C:. False if there is none.
bool CommandShell::FindStartupFile(char *sOut, uint uMaxSize)
{
	const char cBoot = FileSystem::GetBootDisk();
	const char cDisks[2] = { cBoot, 'C' };
	for(uint uTry = 0; uTry < 2; uTry++)
	{
		SYSFILEINFO Info;
		if(cDisks[uTry])
		{
			snprintf(sOut, uMaxSize, "%c:\\%s", cDisks[uTry], STARTUP_FILE);
			if(FileSystem::GetFileInfo(sOut, &Info) && !(Info.uAttributes & FILEATTRIB_DIRECTORY))
			{
				return true;
			}
		}
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Runs each line of the startup file as a command. Empty lines and lines that start with #, REM or :: are skipped.
void CommandShell::RunStartupFile(void)
{
	char sStartup[32];
	SYSFILEINFO Info;
	if(!FindStartupFile(sStartup, sizeof(sStartup)) || !FileSystem::GetFileInfo(sStartup, &Info) || (Info.uAttributes & FILEATTRIB_DIRECTORY) || Info.uSize == 0)
	{
		return;
	}
	if(Info.uSize > STARTUP_MAX_SIZE)
	{
		printf("%s is too large: at most %u KB.\n", sStartup, STARTUP_MAX_SIZE / 1024);
		return;
	}

	char *pText = (char *)calloc(Info.uSize + 1, 1);
	File Input;
	if(!pText || !Input.Open(sStartup, FILE_READ))
	{
		printf("%s could not be read: %s\n", sStartup, FileSystem::LastErrorText());
		if(pText)
		{
			free(pText);
		}
		return;
	}
	const uint uRead = Input.Read(pText, (uint)Info.uSize);
	Input.Close();
	pText[(uRead == FILE_ERROR) ? 0 : uRead] = '\0';

	char *sPos = pText;
	while(*sPos)
	{
		char *sLine = sPos;
		while(*sPos && *sPos != '\n' && *sPos != '\r')
		{
			sPos++;
		}
		const bool bMore = *sPos != '\0';
		*sPos = '\0';
		sPos += bMore ? 1 : 0;
		Trim(sLine);

		const bool bComment = sLine[0] == '#' || (strnicmp(sLine, "REM", 3) == 0 && (sLine[3] == ' ' || sLine[3] == '\0'))
			|| (sLine[0] == ':' && sLine[1] == ':');
		if(sLine[0] && !bComment)
		{
			if(!this->Execute(sLine))
			{
				break;
			}
			printf("\n");
		}
	}
	free(pText);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Writes the text with the values to sOut, or only returns its length if that is NULL.
static uint WriteExpanded(const char *sIn, char *sOut)
{
	uint uOut = 0;
	while(*sIn)
	{
		uint uName = 0;
		if(*sIn == '%' && sIn[1] != '%')
		{
			for(uName = 1; uName < ENV_MAX_NAME && sIn[uName] && sIn[uName] != '%'; uName++) { }
			uName = (uName < ENV_MAX_NAME && sIn[uName] == '%') ? uName - 1 : 0;
		}
		if(!uName)
		{
			//Just a character. "%%" is one %.
			if(sOut)
			{
				sOut[uOut] = *sIn;
			}
			uOut++;
			sIn += (*sIn == '%' && sIn[1] == '%') ? 2 : 1;
			continue;
		}

		char sName[ENV_MAX_NAME];
		char sValue[ENV_MAX_SIZE];
		memcpy(sName, sIn + 1, uName);
		sName[uName] = '\0';
		if(GetEnv(sName, sValue, sizeof(sValue)))
		{
			const uint uValue = strlen(sValue);
			if(sOut)
			{
				memcpy(sOut + uOut, sValue, uValue);
			}
			uOut += uValue;
		}
		sIn += uName + 2;
	}
	if(sOut)
	{
		sOut[uOut] = '\0';
	}
	return uOut;
}

char *CommandShell::ExpandVariables(const char *sIn)
{
	char *sOut = (char *)malloc(WriteExpanded(sIn, NULL) + 1);
	if(sOut)
	{
		(void)WriteExpanded(sIn, sOut);
	}
	return sOut;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Set, Set NAME, Set NAME=value.
void CommandShell::SetCommand(const char *sArguments)
{
	char sText[ENV_MAX_SIZE];

	if(sArguments[0] == '\0')
	{
		bool bAny = false;
		for(uint uIndex = 0; GetEnvAt(uIndex, sText, sizeof(sText)); uIndex++)
		{
			printf("\n");
			Console::PutS(sText);
			bAny = true;
		}
		if(!bAny)
		{
			printf("\nThere are no variables.");
		}
		return;
	}

	char sName[ENV_MAX_NAME];
	const int iEquals = IndexOf(sArguments, '=');
	const int iNameLength = (iEquals >= 0) ? iEquals : (int)strlen(sArguments);
	if(iNameLength >= ENV_MAX_NAME)
	{
		printf("\nThe name is too long.");
		return;
	}
	memcpy(sName, sArguments, iNameLength);
	sName[iNameLength] = '\0';
	Trim(sName);

	if(iEquals < 0)
	{
		for(char *sChar = sName; *sChar; sChar++)
		{
			*sChar = ToUpper(*sChar); //As the names are kept.
		}
		if(GetEnv(sName, sText, sizeof(sText)))
		{
			printf("\n%s=", sName);
			Console::PutS(sText);
		}
		else{
			printf("\nThere is no variable %s.", sName);
		}
		return;
	}

	if(!SetEnv(sName, sArguments + iEquals + 1))
	{
		printf("\nThat could not be set: a name has only letters, digits and _, and all variables together can have %d characters.",
			ENV_MAX_SIZE);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Path, Path directories, Path ; to clear it.
void CommandShell::PathCommand(const char *sArguments)
{
	if(sArguments[0] == '\0')
	{
		char sPath[ENV_MAX_SIZE];
		if(GetEnv("PATH", sPath, sizeof(sPath)))
		{
			printf("\nPATH=");
			Console::PutS(sPath);
		}
		else{
			printf("\nThere is no PATH, applications are only found in the current directory.");
		}
		return;
	}

	if(!SetEnv("PATH", (strcmp(sArguments, ";") == 0) ? "" : sArguments))
	{
		printf("\nThe PATH is too long.");
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The id after a command, 0 if it is not a number.
static uint ReadId(const char *sArguments)
{
	for(const char *sChar = sArguments; *sChar; sChar++)
	{
		if(*sChar < '0' || *sChar > '9')
		{
			return 0;
		}
	}
	return (uint)atoi(sArguments);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//printf() only pads numbers.
static void PrintPadded(const char *sText, int iWidth, bool bRight)
{
	const int iSpaces = iWidth - (int)strlen(sText);
	if(!bRight)
	{
		printf("%s", sText);
	}
	for(int iSpace = 0; iSpace < iSpaces; iSpace++)
	{
		printf(" ");
	}
	if(bRight)
	{
		printf("%s", sText);
	}
}

static void ListCommand(void)
{
	static const char *sStates[] = { "running", "waiting" };
	static PROCESSINFO Processes[64];
	const uint uCount = ListProcesses(Processes, 64);
	const uint uSelf = GetProcessId();

	//Oldest first: by id.
	const uint uShown = (uCount < 64) ? uCount : 64;
	for(uint uSorted = 1; uSorted < uShown; uSorted++)
	{
		const PROCESSINFO Next = Processes[uSorted];
		uint uAt = uSorted;
		for(; uAt > 0 && Processes[uAt - 1].uId > Next.uId; uAt--)
		{
			Processes[uAt] = Processes[uAt - 1];
		}
		Processes[uAt] = Next;
	}

	printf("\n   Id  Parent  State    Cpu  Thr      Time     Memory  Application\n");
	for(uint uProcess = 0; uProcess < uShown; uProcess++)
	{
		const PROCESSINFO *pInfo = &Processes[uProcess];
		char sMemory[32];
		FriendlySize(sMemory, sizeof(sMemory), pInfo->uMemory, 0);
		printf("%c%4u  %6u  ", (pInfo->uId == uSelf) ? '*' : ' ', pInfo->uId, pInfo->uParentId);
		PrintPadded(sStates[(pInfo->uState <= PROCESSSTATE_WAITING) ? pInfo->uState : 0], 8, false);
		if(pInfo->uState == PROCESSSTATE_RUNNING)
		{
			printf("%4u", pInfo->uCpu);
		}
		else{
			printf("   -");
		}
		printf("  %3u", pInfo->uThreads);
		printf(" %5u.%02u s  ", pInfo->uCpuTime / 1000, (pInfo->uCpuTime % 1000) / 10);
		PrintPadded(sMemory, 9, true);
		printf("  %s\n", pInfo->sPath);
	}
	if(uCount > 64)
	{
		printf("And %u more.\n", uCount - 64);
	}
	printf("* is this shell.");
}

//"libs": the libraries in memory.
static void ListLibrariesCommand(void)
{
	static LIBRARYINFO Infos[64];
	const uint uCount = ListLibraries(Infos, 64);
	uint uShared = 0;
	uint uSaved = 0;

	printf("\n  Processes     Shared  Each process  Address       Library\n");
	for(uint uLibrary = 0; uLibrary < uCount && uLibrary < 64; uLibrary++)
	{
		const LIBRARYINFO *pInfo = &Infos[uLibrary];
		char sShared[32];
		char sPrivate[32];
		FriendlySize(sShared, sizeof(sShared), pInfo->uSharedBytes, 0);
		FriendlySize(sPrivate, sizeof(sPrivate),pInfo->uPrivateBytes, 0);
		printf("  %9u  ", pInfo->uProcesses);
		PrintPadded(sShared, 9, true);
		PrintPadded(sPrivate, 14, true);
		printf("  %p  %s\n", (void *)pInfo->uAddress, pInfo->sName);
		uShared += pInfo->uSharedBytes;
		uSaved += pInfo->uSharedBytes * (pInfo->uProcesses - 1);
	}
	if(uCount > 64)
	{
		printf("And %u more.\n", uCount - 64);
	}

	char sShared[32];
	char sSaved[32];
	FriendlySize(sShared, sizeof(sShared), uShared, 0);
	FriendlySize(sSaved, sizeof(sSaved), uSaved, 0);
	printf("%s is shared. Without that, the processes would need %s more.", sShared, sSaved);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void KillCommand(const char *sArguments)
{
	const uint uId = ReadId(sArguments);
	if(uId == 0)
	{
		printf("\nUsage: Kill <processId>");
	}
	else if(KillProcess(uId))
	{
		printf(" - Process %u terminated.", uId);
	}
	else{
		printf("\nInvalid process %u.", uId);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void SwitchCommand(const char *sArguments)
{
	const uint uId = ReadId(sArguments);
	if(uId == 0)
	{
		printf("\nUsage: Switch <processId>.");
	}
	else if(!ShowProcess(uId))
	{
	    printf("\nInvalid process %u.", uId);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void WaitCommand(const char *sArguments)
{
	const uint uId = ReadId(sArguments);
	if(uId == 0)
	{
	    printf("\nUsage: Wait <processId>");
		return;
	}

	Keyboard::KillCommand(false);
	int iExitCode = 0;
	switch(WaitProcess(uId, WAIT_FOREVER, &iExitCode))
	{
		case PROCESS_EXITED:
			printf("\nProcess %u exited with code %d.", uId, iExitCode);
			break;
		case PROCESS_CRASHED:
			printf("\nProcess %u has terminated unexpectedly.", uId);
			break;
		case PROCESS_KILLED:
			printf("\nProcess %u has been killed.", uId);
			break;
		case PROCESS_RUNNING:
			printf("\nStopped waiting, process %u is still running.", uId);
			break;
		default:
            printf("\nInvalid process %u.", uId);
			break;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Is it this built-in command, followed by a space or nothing? Then sArguments is set to what follows.
static bool IsCommand(const char *sLine, const char *sCommand, const char **sArguments)
{
	const int iLength = strlen(sCommand);
	if(strnicmp(sLine, sCommand, iLength) != 0 || (sLine[iLength] != ' ' && sLine[iLength] != '\0'))
	{
		return false;
	}
	*sArguments = sLine + iLength;
	while(**sArguments == ' ')
	{
		(*sArguments)++;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool CommandShell::IsShellCommand(const char *sCommand)
{
	static const char *sNames[] = { "Now", "Date", "Time", "Memory", "@Crash", "@Crash2", "prints", "@CreateFiles", "Ver", "Cls", "Reboot", "TickCount", "Exit",
		"Set", "Path", "Libs", "Ps", "Kill", "Switch", "Wait", "Start", "Help", "Echo", "Echo." };
	const char *sArguments;
	for(uint uName = 0; uName < sizeof(sNames) / sizeof(sNames[0]); uName++)
	{
		if(IsCommand(sCommand, sNames[uName], &sArguments))
		{
			return true;
		}
	}
	return FileCommands::IsCommand(sCommand);
}

//Displays the text as it was typed, also the quotes.
void CommandShell::EchoCommand(const char *sText)
{
	printf("\n");
	Console::PutS(sText);
	if(this->bRaw)
	{
		printf("\n"); //Without a text, this is an empty line.
	}
}

//Returns false for Exit.
bool CommandShell::Execute(const char *sLine)
{
	this->iExitCode = 0;
	if(Pipeline::IsNeeded(sLine))
	{
		Pipeline *pPipeline = new Pipeline(&this->Files); //Too large for the stack.
		this->iExitCode = pPipeline ? pPipeline->Run(sLine) : EXIT_FAILED;
		delete pPipeline;
		return true;
	}
	char *sCommand = ExpandVariables(sLine);
	if(!sCommand)
	{
		printf("\nThere is not enough memory for the command.");
		this->iExitCode = EXIT_FAILED;
		return true;
	}
	const bool bResult = Trim(sCommand) == 0 || this->ExecuteCommand(sCommand);
	free(sCommand);
	return bResult;
}

bool CommandShell::ExecuteCommand(char *sCommand)
{
	const char *sArguments;
	if(strcmpi(sCommand, "Now") == 0)
	{
		printf(" ");
		PrintDate();
		printf(" - ");
		PrintTime();
	}
	else if(strcmpi(sCommand, "Date") == 0)
	{
		Console::PutCh(' ');
		PrintDate();
	}
	else if(strcmpi(sCommand, "Time") == 0)
	{
		Console::PutCh(' ');
		PrintTime();
	}
	else if(strcmpi(sCommand, "Memory") == 0)
	{
		char sSize[64];
		SYSMEMORYINFO SMI;
		GetMemoryInfo(&SMI);

		printf("\nPhysical Information:\n");
		printf("\tBase:            %s\n", FriendlySize(sSize, sizeof(sSize), SMI.Physical.uBase, 2));
		printf("\tShadow:          %s\n", FriendlySize(sSize, sizeof(sSize), SMI.Physical.uShadow, 2));
		printf("\tExtended:        %s\n", FriendlySize(sSize, sizeof(sSize), SMI.Physical.uExtended, 2));
		printf("\tTotal:           %s\n", FriendlySize(sSize, sizeof(sSize), SMI.Physical.uTotal, 2));
		printf("\tUnreserved:      %s\n", FriendlySize(sSize, sizeof(sSize), SMI.Physical.uUnreserved, 2));

		printf("\nManager Information:\n");
		printf("\tTotal Pages:     %u\n", SMI.uPageCount);
		printf("\tManager Pages:   %u\n", SMI.uManagerPages);
		printf("\tAllocated Pages: %u\n", SMI.uUsedPages);
		printf("\tPage Size:       %s\n", FriendlySize(sSize, sizeof(sSize), SMI.uPageSize, 2));

		printf("\nStatus Information:\n");
		printf("\tTotal:           %s\n", FriendlySize(sSize, sizeof(sSize), SMI.Status.uBytesTotal, 2));
		printf("\tUsed:            %s\n", FriendlySize(sSize, sizeof(sSize), SMI.Status.uBytesUsed, 2));
		printf("\tFree:            %s\n", FriendlySize(sSize, sizeof(sSize), SMI.Status.uBytesFree, 2));
	}
	else if(strcmpi(sCommand, "@Crash") == 0)
	{
		//Not allowed in user mode, the kernel should end the shell and restart it.
		__asm__ __volatile__ ("cli");
	}
	else if(strcmpi(sCommand, "@Crash2") == 0)
	{
		//A process that calculates moves to an idle CPU. Its crash must be reported with the right address.
		const uint uStart = GetTickCount();
		while(GetTickCount() - uStart < 500);
		*(volatile uint *)0x12345678 = 0;
	}
	else if(strcmpi(sCommand, "prints") == 0)
	{
		ATADisks::Debug();
	}
	else if(strcmpi(sCommand, "@CreateFiles") == 0)
	{
		printf("\n");
		char sFileName[255];
		for(uint uFile = 0; uFile < 300; uFile++)
		{
			snprintf(sFileName, sizeof(sFileName), "C:\\Test_File_%d.txt", uFile);
			File Output;
			if(Output.Open(sFileName, FILE_WRITE | FILE_CREATE))
			{
				Output.Close();
				printf("Files: %u\r", uFile);
			}
			else {
				printf("\nFailed to create file: %s", FileSystem::LastErrorText());
				break;
			}
		}
	}
	else if(strcmpi(sCommand, "Ver") == 0)
	{
		Console::SetColor(BLUE, BLACK);
		printf(" %s", OS_NAME);
		Console::SetColor(GREEN, BLACK);
		printf(" %s\n", OS_VERSION);
		Console::SetColor(WHITE, BLACK);
	}
	else if(strcmpi(sCommand, "Cls") == 0)
	{
		Console::Clear();
	}
	else if(strcmpi(sCommand, "Reboot") == 0)
	{
		printf(" - Please wait...\n");
		Reboot();
	}
	else if(strcmpi(sCommand, "TickCount") == 0)
	{
		printf(" is %d", GetTickCount());
	}
	else if(strcmpi(sCommand, "Exit") == 0)
	{
		return false;
	}
	else if(IsCommand(sCommand, "Echo", &sArguments) || IsCommand(sCommand, "Echo.", &sArguments)) //"echo." is an empty line, as in DOS.
	{
		this->EchoCommand(sArguments);
	}
	else if(IsCommand(sCommand, "Set", &sArguments))
	{
		this->SetCommand(sArguments);
	}
	else if(IsCommand(sCommand, "Path", &sArguments))
	{
		this->PathCommand(sArguments);
	}
	else if(strcmpi(sCommand, "Libs") == 0)
	{
		ListLibrariesCommand();
	}
	else if(strcmpi(sCommand, "Ps") == 0)
	{
		ListCommand();
	}
	else if(IsCommand(sCommand, "Kill", &sArguments))
	{
		KillCommand(sArguments);
	}
	else if(IsCommand(sCommand, "Switch", &sArguments))
	{
		SwitchCommand(sArguments);
	}
	else if(IsCommand(sCommand, "Wait", &sArguments))
	{
		WaitCommand(sArguments);
	}
	else if(IsCommand(sCommand, "Start", &sArguments))
	{
		if(sArguments[0] == '\0')
		{
		    printf("\nUsage: Start <applicationName> <arguments>");
		}
		else if(!this->Files.RunApplication(sArguments, true, &this->iExitCode))
		{
			printf(" - [%s] is not an application.", sArguments);
		}
	}
	else if(strcmpi(sCommand, "Help") == 0)
	{
		DisplayHelp();
	}
	else if(this->Files.Execute(sCommand))
	{
		this->iExitCode = this->Files.Failed() ? 1 : 0;
	}
	else if(!this->Files.RunApplication(sCommand, false, &this->iExitCode))
	{
		this->iExitCode = EXIT_UNKNOWN;
		printf(" - [%s] is an unknown command.", sCommand);
	}

	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
