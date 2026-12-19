////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SHELL_C_
#define _SHELL_C_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The command prompt. Reads the commands that the user types and executes them. A command that the shell does not know
        itself is started as a program, from the current folder or a folder in PATH.

    At the start it runs the commands in C:\System\AUTOEXEC.BAT, like "path C:\Tools;%PATH%". "shell nostartup" does not,
        which is what Cmd starts in its window: that happened already when TediOS started.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/OS.H"
#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"

#include "../../../Common/Program/API.h"
#include "FileCommands.h"

#include "CommandShell.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void CommandShell::DisplayHelp(void)
{
    printf("\n");
    printf("Available commands:\n");
    printf("\t Now         : Displays the current date & time.\n");
    printf("\t Date        : Displays the current date.\n");
    printf("\t Time        : Displays the current time.\n");
    printf("\t TickCount   : Reads the TickCount timer.\n");
    printf("\t Memory      : Displays basic memory information.\n");

    //printf("\t Help       : Displays this help listing.\n");
    printf("\t Ver         : Displays the OS name & version.\n");
    printf("\t Cls         : Clears the screen.\n");

    printf("\t Dir         : Lists the files in a folder.\n");
    printf("\t Cd          : Changes the current folder.\n");
    printf("\t Md, Rd      : Creates or removes a folder.\n");
    printf("\t Type        : Displays a file.\n");
    printf("\t Write       : Creates a text file.\n");
    printf("\t Copy        : Copies a file.\n");
    printf("\t Move        : Moves or renames a file or folder, on the same disk.\n");
    printf("\t Ren         : Renames a file or folder.\n");
    printf("\t Del         : Deletes a file.\n");

    printf("\t Set         : Lists, shows or changes variables: Set, Set NAME, Set NAME=value.\n");
    printf("\t Path        : Shows or sets the folders with programs: Path C:\\Tools;%%PATH%%.\n");

    printf("\t Start       : Starts a program on its own console and shows its Id: Start Program Arguments.\n");
    printf("\t Switch      : Shows the console of a program, Alt+F1 comes back: Switch Id.\n");
    printf("\t Ps          : Lists the programs that run.\n");
    printf("\t Kill        : Ends a program and those that it runs: Kill Id.\n");
    printf("\t Wait        : Waits until a program has ended, CTRL+C stops waiting: Wait Id.\n");

    printf("\t @Crash      : Crashes the shell, to test that the kernel survives.\n");
    printf("\t @Crash2     : Calculates for a moment, so it runs on another CPU, then crashes the shell.\n");

    printf("\t Reboot      : Reboots the computer.\n");
    printf("\t Exit        : Safely ends your session.\n");

    printf("Anything else starts the program with that name in the current folder or in PATH.\n");
    printf("%%NAME%% is replaced by the value of the variable. %s runs at the start.\n", STARTUP_FILE);
}


////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int CommandShell::Run(void)
{
	char sLine[CONSOLE_CMD_SIZE + 1];
	int iLength = 0;

	//Where Install puts the programs, then those on the CD and the boot disk, until AUTOEXEC.BAT says otherwise.
	char sPath[8];
	if(!GetEnv("PATH", sPath, sizeof(sPath)))
	{
		SetEnv("PATH", DEFAULT_PATH);
	}

	printf("\n");
	if(strcmpi(GetArguments(), NO_STARTUP_FILE) != 0)
	{
		this->RunStartupFile();
	}

	while(true)
	{
		this->Files.PrintPrompt();
		if(Keyboard::GetText(sLine, CONSOLE_CMD_SIZE, &iLength))
		{
			const bool bExit = !this->Execute(sLine);
			printf("\n");
			if(bExit)
			{
				break;
			}
		}
	}

	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Runs each line of the startup file as a command. Empty lines and lines that start with REM or :: are skipped.
void CommandShell::RunStartupFile(void)
{
	SYSFILEINFO Info;
	if(!FileSystem::GetFileInfo(STARTUP_FILE, &Info) || (Info.uAttributes & FILEATTRIB_FOLDER) || Info.uSize == 0)
	{
		return;
	}

	char *pText = (char *)calloc(Info.uSize + 1, 1);
	File Input;
	if(!pText || !Input.Open(STARTUP_FILE, FILE_READ))
	{
		printf("%s could not be read: %s\n", STARTUP_FILE, FileSystem::LastErrorText());
		if(pText)
		{
			free(pText);
		}
		return;
	}
	const uint uRead = Input.Read(pText, Info.uSize);
	Input.Close();
	pText[(uRead == FILE_ERROR) ? 0 : uRead] = '\0';

	char sLine[CONSOLE_CMD_SIZE + 1];
	const char *sPos = pText;
	while(*sPos)
	{
		int iLength = 0;
		while(sPos[iLength] && sPos[iLength] != '\n' && sPos[iLength] != '\r')
		{
			iLength++;
		}
		const int iCopy = (iLength < CONSOLE_CMD_SIZE) ? iLength : CONSOLE_CMD_SIZE;
		memcpy(sLine, sPos, iCopy);
		sLine[iCopy] = '\0';
		Trim(sLine);

		const bool bComment = (strnicmp(sLine, "REM", 3) == 0 && (sLine[3] == ' ' || sLine[3] == '\0'))
			|| (sLine[0] == ':' && sLine[1] == ':');
		if(sLine[0] && !bComment)
		{
			if(!this->Execute(sLine))
			{
				break;
			}
			printf("\n");
		}

		sPos += iLength;
		while(*sPos == '\n' || *sPos == '\r')
		{
			sPos++;
		}
	}
	free(pText);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Replaces %NAME% with the value of the variable, and %% with %. A variable that does not exist becomes nothing.
static void ExpandVariables(const char *sIn, char *sOut, int iMaxSize)
{
	int iOut = 0;
	while(*sIn && iOut < iMaxSize - 1)
	{
		if(*sIn != '%')
		{
			sOut[iOut++] = *sIn++;
			continue;
		}
		if(sIn[1] == '%')
		{
			sOut[iOut++] = '%';
			sIn += 2;
			continue;
		}

		const int iEnd = IndexOf(sIn + 1, '%');
		if(iEnd <= 0 || iEnd >= ENV_MAX_NAME)
		{
			sOut[iOut++] = *sIn++; //Not a variable.
			continue;
		}

		char sName[ENV_MAX_NAME];
		char sValue[ENV_MAX_SIZE];
		memcpy(sName, sIn + 1, iEnd);
		sName[iEnd] = '\0';
		if(GetEnv(sName, sValue, sizeof(sValue)))
		{
			for(const char *sChar = sValue; *sChar && iOut < iMaxSize - 1; sChar++)
			{
				sOut[iOut++] = *sChar;
			}
		}
		sIn += iEnd + 2;
	}
	sOut[iOut] = '\0';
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
//Path, Path folders, Path ; to clear it.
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
			printf("\nThere is no PATH, programs are only found in the current folder.");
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
	static const char *sStates[] = { "running", "waiting", "ended" };
	static PROGRAMINFO Programs[64];
	const uint uCount = ListPrograms(Programs, 64);
	const uint uSelf = GetProgramId();

	//Oldest first: by id.
	const uint uShown = (uCount < 64) ? uCount : 64;
	for(uint uSorted = 1; uSorted < uShown; uSorted++)
	{
		const PROGRAMINFO Next = Programs[uSorted];
		uint uAt = uSorted;
		for(; uAt > 0 && Programs[uAt - 1].uId > Next.uId; uAt--)
		{
			Programs[uAt] = Programs[uAt - 1];
		}
		Programs[uAt] = Next;
	}

	bool bEnded = false;
	printf("\n   Id  Parent  State    Cpu  Thr      Time     Memory  Program\n");
	for(uint uProgram = 0; uProgram < uShown; uProgram++)
	{
		const PROGRAMINFO *pInfo = &Programs[uProgram];
		bEnded = bEnded || pInfo->uState == PROGRAMSTATE_ENDED;
		char sMemory[32];
		FriendlySize(pInfo->uMemory, sMemory, sizeof(sMemory), 0);
		printf("%c%4u  %6u  ", (pInfo->uId == uSelf) ? '*' : ' ', pInfo->uId, pInfo->uParentId);
		PrintPadded(sStates[(pInfo->uState <= PROGRAMSTATE_ENDED) ? pInfo->uState : 0], 8, false);
		if(pInfo->uState == PROGRAMSTATE_RUNNING)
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
	if(bEnded)
	{
		printf(" An ended program keeps its text until Switch Id shows it, Kill Id throws it away.");
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void KillCommand(const char *sArguments)
{
	const uint uId = ReadId(sArguments);
	bool bEnded = false; //Then only its text is thrown away.
	static PROGRAMINFO Programs[64];
	const uint uCount = ListPrograms(Programs, 64);
	for(uint uProgram = 0; uProgram < uCount && uProgram < 64; uProgram++)
	{
		bEnded = bEnded || (Programs[uProgram].uId == uId && Programs[uProgram].uState == PROGRAMSTATE_ENDED);
	}

	if(uId == 0)
	{
		printf("\nWhich program? Kill Id, see Ps.");
	}
	else if(KillProgram(uId))
	{
		printf(bEnded ? " - The text of program %u is thrown away." : " - Program %u ends.", uId);
	}
	else{
		printf("\nThere is no program %u, see Ps.", uId);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void SwitchCommand(const char *sArguments)
{
	const uint uId = ReadId(sArguments);
	if(uId == 0)
	{
		printf("\nWhich program? Switch Id, see Ps.");
	}
	else if(!ShowProgram(uId))
	{
		printf("\nThere is no program %u, see Ps.", uId);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void WaitCommand(const char *sArguments)
{
	const uint uId = ReadId(sArguments);
	if(uId == 0)
	{
		printf("\nWhich program? Wait Id, see Ps.");
		return;
	}

	Keyboard::KillCommand(false);
	int iExitCode = 0;
	switch(WaitProgram(uId, WAIT_FOREVER, &iExitCode))
	{
		case PROGRAM_EXITED:
			printf("\nProgram %u has ended, exit code %d.", uId, iExitCode);
			break;
		case PROGRAM_CRASHED:
			printf("\nProgram %u has crashed.", uId);
			break;
		case PROGRAM_KILLED:
			printf("\nProgram %u has been killed.", uId);
			break;
		case PROGRAM_RUNNING:
			printf("\nStopped waiting, program %u is still running.", uId);
			break;
		default:
			printf("\nThere is no program %u, see Ps.", uId);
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
//Returns false for Exit.
bool CommandShell::Execute(const char *sLine)
{
	char sCommand[CONSOLE_CMD_SIZE + 1];
	const char *sArguments;
	ExpandVariables(sLine, sCommand, sizeof(sCommand));
	if(Trim(sCommand) == 0)
	{
		return true;
	}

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
		printf("\tBase:            %s\n", FriendlySize(SMI.Physical.uBase, sSize, sizeof(sSize), 2));
		printf("\tShadow:          %s\n", FriendlySize(SMI.Physical.uShadow, sSize, sizeof(sSize), 2));
		printf("\tExtended:        %s\n", FriendlySize(SMI.Physical.uExtended, sSize, sizeof(sSize), 2));
		printf("\tTotal:           %s\n", FriendlySize(SMI.Physical.uTotal, sSize, sizeof(sSize), 2));
		printf("\tUnreserved:      %s\n", FriendlySize(SMI.Physical.uUnreserved, sSize, sizeof(sSize), 2));

		printf("\nManager Information:\n");
		printf("\tTotal Pages:     %u\n", SMI.uPageCount);
		printf("\tManager Pages:   %u\n", SMI.uManagerPages);
		printf("\tAllocated Pages: %u\n", SMI.uUsedPages);
		printf("\tPage Size:       %s\n", FriendlySize(SMI.uPageSize, sSize, sizeof(sSize), 2));

		printf("\nStatus Information:\n");
		printf("\tTotal:           %s\n", FriendlySize(SMI.Status.uBytesTotal, sSize, sizeof(sSize), 2));
		printf("\tUsed:            %s\n", FriendlySize(SMI.Status.uBytesUsed, sSize, sizeof(sSize), 2));
		printf("\tFree:            %s\n", FriendlySize(SMI.Status.uBytesFree, sSize, sizeof(sSize), 2));
	}
	else if(strcmpi(sCommand, "@Crash") == 0)
	{
		//Not allowed in user mode, the kernel should end the shell and restart it.
		__asm__ __volatile__ ("cli");
	}
	else if(strcmpi(sCommand, "@Crash2") == 0)
	{
		//A program that calculates moves to an idle CPU. Its crash must be reported with the right address.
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
	else if(IsCommand(sCommand, "Set", &sArguments))
	{
		this->SetCommand(sArguments);
	}
	else if(IsCommand(sCommand, "Path", &sArguments))
	{
		this->PathCommand(sArguments);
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
			printf("\nWhich program? Start Program Arguments.");
		}
		else if(!this->Files.RunProgram(sArguments, true))
		{
			printf(" - [%s] is not a program.", sArguments);
		}
	}
	else if(strcmpi(sCommand, "Help") == 0)
	{
		DisplayHelp();
	}
	else if(!this->Files.Execute(sCommand) && !this->Files.RunProgram(sCommand, false))
	{
		printf(" - [%s] is an unknown command.", sCommand);
	}

	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
