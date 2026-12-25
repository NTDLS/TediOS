////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SHELL_C_
#define _SHELL_C_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The command prompt. Reads the commands that the user types and executes them. A command that the shell does not know
        itself is started as a process, from the current directory or a directory in PATH.

    At the start it runs the applications of System\Startup.yaml, of the disk that TediOS started from. That is the CD, the USB stick or the hard disk, so the CD can
        start the installer. Without one there, C: is used. "shell nostartup" does not, which is what Cmd starts in its form: that happened already when
        TediOS started.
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

#define DESKTOP_APPLICATION	"Desktop.bxe"
#define DESKTOP_WAIT		200		//Milliseconds between two looks if there is a desktop.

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
    printf("\t Where       : Displays which file a command would start.\n");
    printf("\t Path        : Displays or sets a search path for executable files.\n");

    printf("\t Start       : Starts a process with its own console.\n");
    printf("\t Switch      : Switches to the console of a process, Alt+F1 comes back.\n");
    printf("\t Ps          : Lists running processes.\n");
    printf("\t Libs        : Lists the libraries in memory, and how many processes share each.\n");
    printf("\t Drivers     : Lists the drivers in System\\Drivers, and which of them are used.\n");
    printf("\t Kill        : Terminates a process tree.\n");
    printf("\t Wait        : Waits until a process has ended, CTRL+C stops waiting.\n");

    printf("\t Reboot      : Reboots the system.\n");
    printf("\t Exit        : Safely ends your session.\n");

    //printf("\t @Crash      : Crashes the shell, to test that the kernel survives.\n");
    //printf("\t @Crash2     : Calculates for a moment, so it runs on another CPU, then crashes the shell.\n");

    printf("\nFor batch files, .bat: Call, Goto, If, For, Setlocal, Endlocal, Shift, Pause, Rem, Exit /B.\n");
    printf("a & b runs both, a && b runs b if a worked, and a || b if it did not.\n");

    printf("Anything else starts the application or batch file with that name in the current directory or in PATH.\n");
    printf("%%NAME%% is replaced by the value of the variable.\n");
    printf("Tab completes a name, again for the next one, and Shift+Tab goes back.\n");
    printf("Names can have * and ?, like *.txt, for Dir, Type, Copy, Move and Del.\n");
    printf("command > file writes the text of a command to a file, >> adds it, < file gives it one, and one | other gives it to the other one.\n");
    printf("For that: More displays it page by page, Find displays the lines with a text, Sort sorts the lines.");
}


////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

CommandShell::CommandShell(void)
{
	this->bRaw = false;
	this->bEcho = false;
	this->iResult = 0;
	this->iErrorLevel = 0;
	this->pBatch = NULL;
	memset(&this->Loops, 0, sizeof(this->Loops));
}

//Where Install puts the applications, then those on the CD and the boot disk, and Startup.yaml can put others before them. First those of the disk that TediOS
//	started from, when that is not one of these.
void CommandShell::SetDefaultPath(void)
{
	char sPath[8];
	if(GetEnv("PATH", sPath, sizeof(sPath)))
	{
		return;
	}
	char sDisks[sizeof(DEFAULT_DISKS) + 1] = "";
	const char cBoot = FileSystem::GetBootDisk();
	if(cBoot && IndexOf(DEFAULT_DISKS, cBoot) < 0)
	{
		sDisks[0] = cBoot;
		sDisks[1] = '\0';
	}
	strcat(sDisks, DEFAULT_DISKS);
	char sDefault[(sizeof(DEFAULT_PATH) + 1) * (sizeof(DEFAULT_DISKS) + 1)] = "";
	for(const char *sDisk = sDisks; *sDisk; sDisk++)
	{
		const uint uLength = strlen(sDefault);
		snprintf(sDefault + uLength, sizeof(sDefault) - uLength, "%s" DEFAULT_PATH, uLength ? ";" : "", *sDisk, *sDisk, *sDisk);
	}
	SetEnv("PATH", sDefault);
}

int CommandShell::Run(void)
{
	this->SetDefaultPath();
	this->bRaw = strnicmp(GetArguments(), RAW_COMMAND, strlen(RAW_COMMAND)) == 0;
	if(this->bRaw)
	{
		char *sCommand = DuplicateText(GetArguments() + strlen(RAW_COMMAND));
		if(!sCommand)
		{
			printf("There is not enough memory for the command.\n");
			return EXIT_FAILED;
		}
		(void)this->ExecuteCommand(sCommand);
		free(sCommand);
		StartLine();
		return this->iResult;
	}
	if(strnicmp(GetArguments(), ONE_COMMAND, strlen(ONE_COMMAND)) == 0)
	{
		(void)this->Execute(GetArguments() + strlen(ONE_COMMAND));
		StartLine();
		return this->iResult;
	}

	if(strcmpi(GetArguments(), STARTUP_FORMS) == 0)
	{
		this->RunStartupFile(true);
		return 0;
	}

	StartLine();
	if(strcmpi(GetArguments(), NO_STARTUP_FILE) != 0)
	{
		this->RunStartupFile(false);
	}

	while(true)
	{
		StartLine();
		this->Files.PrintPrompt();
		char *sLine = Keyboard::GetLine(NULL, Completion::OnTab, &this->Completer);
		if(sLine)
		{
			const bool bExit = this->Execute(sLine) == FLOW_EXIT;
			free(sLine);
			printf("\n");
			if(bExit)
			{
				return this->iResult;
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
//The entries of System\Startup.yaml:

//What an entry starts: an application, or a batch file. False if there is no such file.
static bool FindStartupApplication(const StartupEntry *pEntry, char *sOut, bool *pBatch)
{
	//FindApplication() takes a path with any extension.
	const int iDot = LastIndexOf(pEntry->sApplication, '.');
	*pBatch = iDot >= 0 && strcmpi(pEntry->sApplication + iDot, BATCH_EXTENSION) == 0;
	if(!*pBatch && FindApplication(pEntry->sApplication, sOut))
	{
		return true;
	}
	*pBatch = ::FindBatchFile(pEntry->sApplication, sOut);
	return *pBatch;
}

//Applications with forms wait for the desktop, except the desktop itself.
static bool NeedsDesktop(const char *sPath)
{
	return strcmpi(sPath + LastIndexOf(sPath, '\\') + 1, DESKTOP_APPLICATION) != 0 && IsFormApplication(sPath);
}

//Starts what is enabled, in the order of the file. This shell waits for the desktop, so another one starts what needs it: with bForms, this is that one.
void CommandShell::RunStartupFile(bool bForms)
{
	StartupFile *pFile = new StartupFile(); //Too large for the stack.
	char sWhy[STARTUPFILE_WHY_SIZE];
	if(!pFile->Load(sWhy))
	{
		StartLine();
		printf("Nothing was started: %s\n", sWhy);
		delete pFile;
		return;
	}
	if(pFile->SearchPath()[0] && !bForms)
	{
		TextBuffer Path;
		char *sOld = GetEnv("PATH");
		Path.Add(pFile->SearchPath());
		Path.Add((sOld && *sOld) ? ";" : "");
		Path.Add(sOld ? sOld : "");
		free(sOld);
		if(!SetEnv("PATH", Path.Text()))
		{
			StartLine();
			printf("The path of %s is too long.", pFile->Path());
		}
	}

	bool bOtherShell = bForms;
	while(bForms && !Desktop::IsRunning())
	{
		if(!Sleep(DESKTOP_WAIT))
		{
			delete pFile;
			return; //CTRL+C.
		}
	}
	char *sHere = DuplicateText(GetCurrentDirectory());
	for(uint uEntry = 0; uEntry < pFile->Count(); uEntry++)
	{
		const StartupEntry *pEntry = pFile->Entry(uEntry);
		char sPath[APPLICATION_MAX_PATH];
		bool bBatch;
		if(!pEntry->bEnabled)
		{
			continue;
		}
		if(pEntry->sDirectory[0] && !SetCurrentDirectory(pEntry->sDirectory))
		{
			StartLine();
			printf("%s: there is no directory %s.", pEntry->sName, pEntry->sDirectory);
			continue;
		}
		this->Files.RefreshDirectory();
		if(!FindStartupApplication(pEntry, sPath, &bBatch))
		{
			if(!bForms)
			{
				StartLine();
				printf("%s: there is no application %s.", pEntry->sName, pEntry->sApplication);
			}
		}
		else if((!bBatch && NeedsDesktop(sPath)) == bForms)
		{
			this->RunStartupEntry(pEntry, sPath, bBatch);
		}
		else if(!bOtherShell)
		{
			uint uId;
			bOtherShell = true;
			(void)::StartApplication(GetApplicationPath(), STARTUP_FORMS, &uId);
		}
		if(sHere && *sHere)
		{
			(void)SetCurrentDirectory(sHere);
		}
		this->Files.RefreshDirectory();
	}
	free(sHere);
	delete pFile;
}

void CommandShell::RunStartupEntry(const StartupEntry *pEntry, const char *sPath, bool bBatch)
{
	uint uResult = PROCESS_EXITED;
	uint uId = 0;
	if(pEntry->bWait && bBatch)
	{
		(void)this->RunBatchFile(sPath, sPath, pEntry->Arguments());
	}
	else if(pEntry->bWait)
	{
		uResult = ::RunApplication(sPath, pEntry->Arguments(), &this->iResult);
	}
	else if(bBatch)
	{
		//In a shell of its own: "/C "C:\Tools\Backup.bat" arguments".
		TextBuffer Command;
		Command.Add(ONE_COMMAND "\"");
		Command.Add(sPath);
		Command.Add("\" ");
		Command.Add(pEntry->Arguments());
		uResult = ::StartApplication(GetApplicationPath(), Command.Text(), &uId);
	}
	else{
		uResult = ::StartApplication(sPath, pEntry->Arguments(), &uId);
	}
	Keyboard::KillCommand(false); //CTRL+C in an application does not keep the desktop from starting.
	if(uResult != PROCESS_EXITED)
	{
		StartLine();
		printf("%s: %s %s.", pEntry->sName, sPath, StartErrorText(uResult));
	}
	else if(uId)
	{
		StartLine();
		printf("%s: started as process %u.", pEntry->sName, uId);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Set, Set NAME, Set NAME=value.
void CommandShell::SetCommand(const char *sArguments)
{
	if(sArguments[0] == '\0')
	{
		uint uIndex = 0;
		for(; char *sVariable = GetEnvAt(uIndex); uIndex++)
		{
			StartLine();
			Console::PutS(sVariable);
			free(sVariable);
		}
		if(!uIndex)
		{
			StartLine();
			printf("There are no variables.");
		}
		return;
	}

	//Set "NAME=value", with everything between the quotes.
	if(sArguments[0] == '"')
	{
		char *sInner = DuplicateText(sArguments + 1);
		if(sInner)
		{
			const int iQuote = LastIndexOf(sInner, '"');
			sInner[(iQuote >= 0) ? iQuote : (int)strlen(sInner)] = '\0';
			this->SetCommand((sInner[0] == '"') ? "" : sInner);
			free(sInner);
		}
		return;
	}
	if(sArguments[0] == '/')
	{
		StartLine();
		printf("Set has no options here.");
		this->iResult = 1;
		return;
	}

	char sName[ENV_MAX_NAME];
	const int iEquals = IndexOf(sArguments, '=');
	const int iNameLength = (iEquals >= 0) ? iEquals : (int)strlen(sArguments);
	if(iNameLength >= ENV_MAX_NAME)
	{
		StartLine();
		printf("The name is too long.");
		this->iResult = 1;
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
		char *sValue = GetEnv(sName);
		StartLine();
		if(sValue)
		{
			printf("%s=", sName);
			Console::PutS(sValue);
			free(sValue);
		}
		else{
			printf("There is no variable %s.", sName);
			this->iResult = 1;
		}
		return;
	}

	if(!SetEnv(sName, sArguments + iEquals + 1))
	{
		StartLine();
		printf("That could not be set: a name has only letters, digits and _, and all variables together can have %d characters.",
			ENV_MAX_SIZE);
		this->iResult = 1;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Path, Path directories, Path ; to clear it.
void CommandShell::PathCommand(const char *sArguments)
{
	if(sArguments[0] == '\0')
	{
		char *sPath = GetEnv("PATH");
		StartLine();
		if(sPath)
		{
			printf("PATH=");
			Console::PutS(sPath);
			free(sPath);
		}
		else{
			printf("There is no PATH, applications are only found in the current directory.");
		}
		return;
	}

	if(!SetEnv("PATH", (strcmp(sArguments, ";") == 0) ? "" : sArguments))
	{
		StartLine();
		printf("The PATH is too long.");
		this->iResult = 1;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//What each name would start. A batch file uses it to see if something is there.
void CommandShell::WhereCommand(const char *sArguments)
{
	char sName[APPLICATION_MAX_PATH];
	char sPath[APPLICATION_MAX_PATH];
	uint uNames = 0;
	while(NextArgument(&sArguments, sName, sizeof(sName)))
	{
		uNames++;
		StartLine();
		if(IsShellCommand(sName))
		{
			printf("%s is a command of the shell.", sName);
		}
		else if(FindApplication(sName, sPath) || ::FindBatchFile(sName, sPath))
		{
			Console::PutS(sPath);
		}
		else{
			printf("There is no application %s.", sName);
			this->iResult = 1;
		}
	}
	if(!uNames)
	{
		StartLine();
		printf("Usage: Where <name>");
		this->iResult = 1;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void CommandShell::PauseCommand(void)
{
	StartLine();
	printf("Press any key to continue . . . ");
	if(!IsOutputPiped()) //Nobody would see that it waits.
	{
		(void)Keyboard::GetKey();
	}
	printf("\n");
}

//Exit [code] ends the shell, and Exit /B [code] only the batch file, or the label that was called.
uint CommandShell::ExitCommand(const char *sArguments)
{
	const bool bBatch = strnicmp(sArguments, "/B", 2) == 0;
	sArguments += bBatch ? 2 : 0;
	while(*sArguments == ' ')
	{
		sArguments++;
	}
	if(*sArguments)
	{
		this->iErrorLevel = atoi(sArguments);
	}
	this->iResult = this->iErrorLevel;
	return (bBatch && this->pBatch) ? FLOW_RETURN : FLOW_EXIT;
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

	StartLine();
	printf("   Id  Parent  State    Cpu  Thr      Time     Memory  Application\n");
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

	StartLine();
	printf("  Processes     Shared  Each process  Address       Library\n");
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

//"drivers": the drivers that the kernel can load.
static void ListDriversCommand(void)
{
	static DRIVERLISTITEM Items[64];
	static const char *const sKinds[] = { "", "network", "sound", "mouse" };
	static const char *const sStates[] = { "not needed", "started", "failed", "not valid" };
	const uint uCount = ListDrivers(Items, 64);

	StartLine();
	printf("%-22s %-8s %-10s  %s\n", "Driver", "Kind", "State", "For");
	for(uint uDriver = 0; uDriver < uCount && uDriver < 64; uDriver++)
	{
		const DRIVERLISTITEM *pItem = &Items[uDriver];
		printf("%-22s %-8s %-10s  %s\n", pItem->sName, sKinds[(pItem->uKind < sizeof(sKinds) / sizeof(sKinds[0])) ? pItem->uKind : 0],
			sStates[pItem->uState % (sizeof(sStates) / sizeof(sStates[0]))], pItem->sTitle);
	}
	if(uCount > 64)
	{
		printf("And %u more.\n", uCount - 64);
	}
	printf("%u drivers.", uCount);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void KillCommand(const char *sArguments)
{
	const uint uId = ReadId(sArguments);
	if(uId == 0)
	{
		StartLine();
		printf("Usage: Kill <processId>");
	}
	else if(KillProcess(uId))
	{
		StartResult(" - ");
		printf("Process %u terminated.", uId);
	}
	else{
		StartLine();
		printf("Invalid process %u.", uId);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void SwitchCommand(const char *sArguments)
{
	const uint uId = ReadId(sArguments);
	if(uId == 0)
	{
		StartLine();
		printf("Usage: Switch <processId>.");
	}
	else if(!ShowProcess(uId))
	{
		StartLine();
		printf("Invalid process %u.", uId);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void WaitCommand(const char *sArguments)
{
	const uint uId = ReadId(sArguments);
	if(uId == 0)
	{
		StartLine();
		printf("Usage: Wait <processId>");
		return;
	}

	Keyboard::KillCommand(false);
	int iExitCode = 0;
	switch(WaitProcess(uId, WAIT_FOREVER, &iExitCode))
	{
		case PROCESS_EXITED:
			StartLine();
			printf("Process %u exited with code %d.", uId, iExitCode);
			break;
		case PROCESS_CRASHED:
			StartLine();
			printf("Process %u has terminated unexpectedly.", uId);
			break;
		case PROCESS_KILLED:
			StartLine();
			printf("Process %u has been killed.", uId);
			break;
		case PROCESS_RUNNING:
			StartLine();
			printf("Stopped waiting, process %u is still running.", uId);
			break;
		default:
			StartLine();
			printf("Invalid process %u.", uId);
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

//The same for a command that can have a : right behind it: "goto:eof".
static bool IsWithColon(const char *sLine, const char *sCommand, const char **sArguments)
{
	const uint uLength = strlen(sCommand);
	if(strnicmp(sLine, sCommand, uLength) == 0 && sLine[uLength] == ':')
	{
		*sArguments = sLine + uLength;
		return true;
	}
	return IsCommand(sLine, sCommand, sArguments);
}

//"echo text", or "echo.text": then there is a text, also when it is empty. sText is all of it, with its spaces.
static bool IsEcho(const char *sLine, const char **sText)
{
	if(strnicmp(sLine, "Echo", 4) != 0 || !(sLine[4] == '\0' || IndexOf(" .:(", sLine[4]) >= 0))
	{
		return false;
	}
	*sText = sLine + (sLine[4] ? 5 : 4);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static const char *const gNames[] = { "Now", "Date", "Time", "Memory", "@Crash", "@Crash2", "prints", "@CreateFiles", "Ver", "Cls", "Reboot", "TickCount", "Exit",
		"Setlocal", "Endlocal", "Shift", "Pause", "Where", "Set", "Path", "Libs", "Ps", "Kill", "Switch", "Wait", "Start", "Help" };
static const char *const gOtherNames[] = { "Goto", "Call", "Echo", "If", "For", "Rem" };	//What can follow them is different.

const char *CommandShell::CommandName(uint uIndex)
{
	const uint uNames = sizeof(gNames) / sizeof(gNames[0]);
	const uint uOther = sizeof(gOtherNames) / sizeof(gOtherNames[0]);
	return (uIndex < uNames) ? gNames[uIndex] : (uIndex < uNames + uOther) ? gOtherNames[uIndex - uNames] : FileCommands::CommandName(uIndex - uNames - uOther);
}

bool CommandShell::IsShellCommand(const char *sCommand)
{
	const char *sArguments;
	for(uint uName = 0; uName < sizeof(gNames) / sizeof(gNames[0]); uName++)
	{
		if(IsCommand(sCommand, gNames[uName], &sArguments))
		{
			return true;
		}
	}
	return IsWithColon(sCommand, "Goto", &sArguments) || IsWithColon(sCommand, "Call", &sArguments) || IsEcho(sCommand, &sArguments) || FileCommands::IsCommand(sCommand);
}

//Displays the text as it was typed, also the quotes.
void CommandShell::EchoCommand(const char *sText)
{
	StartLine();
	Console::PutS(sText);
	if(this->bRaw || this->pBatch)
	{
		printf("\n"); //Otherwise the prompt starts a new line.
	}
}

//"echo on", "echo off", and "echo" alone.
void CommandShell::EchoState(const char *sText)
{
	if(sText[0])
	{
		this->bEcho = strcmpi(sText, "ON") == 0;
	}
	else{
		this->EchoCommand(this->bEcho ? "Echo is on." : "Echo is off.");
	}
}

uint CommandShell::ExecuteCommand(char *sCommand)
{
	this->iResult = 0;
	const char *sArguments;
	if(strcmpi(sCommand, "Now") == 0)
	{
		StartResult(" ");
		PrintDate();
		printf(" - ");
		PrintTime();
	}
	else if(strcmpi(sCommand, "Date") == 0)
	{
		StartResult(" ");
		PrintDate();
	}
	else if(strcmpi(sCommand, "Time") == 0)
	{
		StartResult(" ");
		PrintTime();
	}
	else if(strcmpi(sCommand, "Memory") == 0)
	{
		char sSize[64];
		SYSMEMORYINFO SMI;
		GetMemoryInfo(&SMI);

		StartLine();
		printf("Physical Information:\n");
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
		StartLine();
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
				StartLine();
				printf("Failed to create file: %s", FileSystem::LastErrorText());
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
		StartResult(" - ");
		printf("Please wait...\n");
		Reboot();
	}
	else if(strcmpi(sCommand, "TickCount") == 0)
	{
		printf(" is %d", GetTickCount());
	}
	else if(IsCommand(sCommand, "Exit", &sArguments))
	{
		return this->ExitCommand(sArguments);
	}
	else if(IsEcho(sCommand, &sArguments))
	{
		if(sCommand[4] != '.' && sCommand[4] != ':' && sCommand[4] != '(' && (!sArguments[0] || strcmpi(sArguments, "ON") == 0 || strcmpi(sArguments, "OFF") == 0))
		{
			this->EchoState(sArguments);
		}
		else{
			this->EchoCommand(sArguments);
		}
		return FLOW_NEXT;
	}
	else if(IsWithColon(sCommand, "Goto", &sArguments))
	{
		return this->GotoCommand(sArguments);
	}
	else if(IsWithColon(sCommand, "Call", &sArguments))
	{
		return this->CallCommand(sArguments);
	}
	else if(IsCommand(sCommand, "Setlocal", &sArguments) || IsCommand(sCommand, "Endlocal", &sArguments) || IsCommand(sCommand, "Shift", &sArguments))
	{
		if(this->pBatch)
		{
			this->ChangeBatch(sCommand);
		}
		return FLOW_NEXT;
	}
	else if(strcmpi(sCommand, "Pause") == 0)
	{
		this->PauseCommand();
		return FLOW_NEXT;
	}
	else if(IsCommand(sCommand, "Where", &sArguments))
	{
		this->WhereCommand(sArguments);
	}
	else if(IsCommand(sCommand, "Set", &sArguments))
	{
		this->SetCommand(sArguments);
		this->iErrorLevel = this->iResult ? this->iResult : this->iErrorLevel; //When it works, that of the command before it is still there.
		return FLOW_NEXT;
	}
	else if(IsCommand(sCommand, "Path", &sArguments))
	{
		this->PathCommand(sArguments);
	}
	else if(strcmpi(sCommand, "Libs") == 0)
	{
		ListLibrariesCommand();
	}
	else if(strcmpi(sCommand, "Drivers") == 0)
	{
		ListDriversCommand();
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
			StartLine();
			printf("Usage: Start <applicationName> <arguments>");
		}
		else if(!this->Files.RunApplication(sArguments, true, &this->iResult))
		{
			StartResult(" - ");
			printf("[%s] is not an application.", sArguments);
			this->iResult = EXIT_UNKNOWN;
		}
	}
	else if(strcmpi(sCommand, "Help") == 0)
	{
		DisplayHelp();
	}
	else if(this->Files.Execute(sCommand))
	{
		this->iResult = this->Files.Failed() ? 1 : 0;
	}
	else if(!this->Files.RunApplication(sCommand, false, &this->iResult))
	{
		char sPath[APPLICATION_MAX_PATH];
		if(FindBatchFile(sCommand, sPath, &sArguments))
		{
			//Without call, a batch file does not come back to the one that started it.
			char sName[APPLICATION_MAX_PATH];
			const char *sPos = sCommand;
			(void)NextArgument(&sPos, sName, sizeof(sName));
			const uint uFlow = this->RunBatchFile(sPath, sName, sArguments);
			return (uFlow == FLOW_NEXT && this->pBatch) ? FLOW_RETURN : uFlow;
		}
		this->iResult = EXIT_UNKNOWN;
		StartResult(" - ");
		printf("[%s] is an unknown command.", sCommand);
	}
	this->iErrorLevel = this->iResult;
	return FLOW_NEXT;
}

//For setlocal, endlocal and shift.
void CommandShell::ChangeBatch(const char *sCommand)
{
	if(ToUpper(sCommand[0]) == 'E')
	{
		(void)this->pBatch->RestoreVariables();
		this->Files.RefreshDirectory();
	}
	else if(ToUpper(sCommand[1]) == 'H')
	{
		this->pBatch->Shift();
	}
	else{
		this->pBatch->SaveVariables();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
