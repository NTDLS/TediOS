////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The start and the end of a process, its environment, and signals. TediOS has no signals: a process can only raise() them itself, and CTRL+C is a
        SIGINT once the process looks for it.
    There is no fork(), and no execve(). system(), spawnv() and RunApplication() start another process.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Platform.h"
#include <malloc.h>
#include <process.h>
#include <pwd.h>
#include <stdio.h>
#include <sys/wait.h>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The arguments as the shell splits them: at spaces, and what is in double quotes stays together. The first one is the file of the application.
static char **GetArgumentList(int *pCount)
{
	const char *sArguments = GetArguments();
	char cNone;
	int iCount = 1;
	const char *sNext = sArguments;
	while(NextArgument(&sNext, &cNone, sizeof(cNone)))
	{
		iCount++;
	}
	char **psList = (char **)calloc(iCount + 1, sizeof(char *));
	if(!psList || !(psList[0] = strdup(GetApplicationPath())))
	{
		_exit(127);
	}
	sNext = sArguments;
	for(int iWord = 1; iWord < iCount; iWord++)
	{
		if(!(psList[iWord] = TakeArgument(&sNext)))
		{
			_exit(127);
		}
	}
	*pCount = iCount;
	return psList;
}

//The environment of the process as C has it: a list of "NAME=value".
static void LoadEnvironment(void)
{
	uint uCount = 0;
	while(char *sVariable = GetEnvAt(uCount))
	{
		free(sVariable);
		uCount++;
	}
	char **psList = (char **)calloc(uCount + 1, sizeof(char *));
	for(uint uIndex = 0; psList && uIndex < uCount; uIndex++)
	{
		psList[uIndex] = GetEnvAt(uIndex);
	}
	if(psList)
	{
		environ = psList;
	}
}

//Gives the kernel the environment that setenv() and the others have changed: another process gets a copy of what the kernel has.
static void SaveEnvironment(void)
{
	uint uIndex = 0;
	while(char *sVariable = GetEnvAt(uIndex))
	{
		char *sEquals = strchr(sVariable, '=');
		if(sEquals)
		{
			*sEquals = '\0';
		}
		if(getenv(sVariable) || !SetEnv(sVariable, ""))
		{
			uIndex++; //Otherwise the next one has this index now.
		}
		free(sVariable);
	}
	for(char **ps = environ; ps && *ps; ps++)
	{
		char sName[ENV_MAX_NAME];
		const char *sEquals = strchr(*ps, '=');
		if(sEquals && (size_t)(sEquals - *ps) < sizeof(sName) && !Newlib::IsOwnTimeZone(*ps))
		{
			memcpy(sName, *ps, sEquals - *ps);
			sName[sEquals - *ps] = '\0';
			SetEnv(sName, sEquals + 1);
		}
	}
}

//After Enter, the cursor is still behind the command. The applications of TediOS start with an empty line, but those with a main() do not know that.
static void StartOnNewLine(void)
{
	SYSSCREENINFO Info;
	SysCall(SYS_SCREEN_GETINFO, (uintptr_t)&Info);
	if(Info.uX > 0 && isatty(STDOUT_FILENO))
	{
		SysCall(SYS_SCREEN_PUTS, (uintptr_t)"\n");
	}
}

//The text of an application with forms is for whoever reads it while it runs, like Visual Dev. Otherwise it would come when the buffer is full.
static void WriteWholeLines(void)
{
	const char *sPath = GetApplicationPath();
	if(!isatty(STDOUT_FILENO) && sPath && IsFormApplication(sPath))
	{
		setvbuf(stdout, NULL, _IOLBF, BUFSIZ);
	}
}

//Application\Start.cpp calls this before main().
extern "C" char **StartNewlib(int *pCount)
{
	LoadEnvironment();
	Newlib::SetTimeZone();
	StartOnNewLine();
	WriteWholeLines();
	return GetArgumentList(pCount);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void _exit(int iCode)
{
	Newlib::CloseFiles();
	SysCall(SYS_EXIT, iCode);
	for(;;);
}

pid_t getpid(void)
{
	return GetProcessId();
}

//What a signal does without a handler. For another process, every signal that can end one ends it.
int kill(pid_t iProcess, int iSignal)
{
	const bool bThis = iProcess == 0 || iProcess == getpid();
	if(iSignal < 0 || iSignal >= NSIG)
	{
		return Newlib::Fail(EINVAL);
	}
	if(!bThis)
	{
		if(iSignal == 0)
		{
			return (WaitProcess(iProcess, 0, NULL) == PROCESS_NOT_FOUND) ? Newlib::Fail(ESRCH) : 0;
		}
		return KillProcess(iProcess) ? 0 : Newlib::Fail(ESRCH);
	}
	char sReason[64];
	switch(iSignal)
	{
		case 0:
		case SIGCHLD:
		case SIGCONT:
		case SIGURG:
		case SIGWINCH:
			return 0;
		case SIGABRT:
			SysCall(SYS_ABORT, (uintptr_t)"abort() was called");
			break;
		case SIGILL:
		case SIGFPE:
		case SIGSEGV:
		case SIGBUS:
			siprintf(sReason, "It raised the signal %d", iSignal);
			SysCall(SYS_ABORT, (uintptr_t)sReason);
			break;
		default:
			_exit(128 + iSignal);
	}
	return 0;
}

bool Newlib::CheckBreak(void)
{
	if(!SysCall(SYS_KBD_GETBREAK))
	{
		return false;
	}
	raise(SIGINT); //Without a handler, this ends the process. The key stays pressed then, for the process that started this one.
	SysCall(SYS_KBD_SETBREAK, false);
	errno = EINTR;
	return true;
}

//As elsewhere, and other than with signal(), the handler stays for the next one, unless SA_RESETHAND says otherwise.
static struct sigaction gActions[NSIG];

static void CallAction(int iSignal)
{
	const struct sigaction Action = gActions[iSignal]; //The handler may set another one.
	signal(iSignal, (Action.sa_flags & SA_RESETHAND) ? SIG_DFL : CallAction);
	if(Action.sa_flags & SA_SIGINFO)
	{
		siginfo_t Info;
		memset(&Info, 0, sizeof(Info));
		Info.si_signo = iSignal;
		Info.si_code = SI_USER;
		Info.si_pid = getpid();
		Action.sa_sigaction(iSignal, &Info, NULL);
	}
	else{
		Action.sa_handler(iSignal);
	}
}

int sigaction(int iSignal, const struct sigaction *pNew, struct sigaction *pOld)
{
	if(iSignal <= 0 || iSignal >= NSIG || iSignal == SIGKILL || iSignal == SIGSTOP)
	{
		return Newlib::Fail(EINVAL);
	}
	void (*Previous)(int) = signal(iSignal, SIG_DFL);
	signal(iSignal, Previous);
	if(pOld)
	{
		memset(pOld, 0, sizeof(*pOld));
		if(Previous == CallAction)
		{
			*pOld = gActions[iSignal];
		}
		else{
			pOld->sa_handler = Previous;
		}
	}
	if(pNew)
	{
		const bool bHandler = pNew->sa_handler != SIG_DFL && pNew->sa_handler != SIG_IGN;
		gActions[iSignal] = *pNew;
		signal(iSignal, bHandler ? CallAction : pNew->sa_handler);
	}
	return 0;
}

//A handler always runs on the stack of the thread.
int sigaltstack(const stack_t *__restrict, stack_t *__restrict pOld)
{
	if(pOld)
	{
		memset(pOld, 0, sizeof(*pOld));
		pOld->ss_flags = SS_DISABLE;
	}
	return 0;
}

//Nothing sends a signal from outside, so there is nothing to keep back.
int sigprocmask(int, const sigset_t *, sigset_t *pOld)
{
	if(pOld)
	{
		sigemptyset(pOld);
	}
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Runs a command as the shell does, and returns its exit code in the way of wait().
int system(const char *sCommand)
{
	char sShell[APPLICATION_MAX_PATH];
	const bool bShell = FindInstalledApplication("SHELL", sShell);
	if(!sCommand)
	{
		return bShell;
	}
	if(!bShell)
	{
		return Newlib::Fail(ENOENT);
	}
	const size_t uSize = strlen(sCommand) + 4;
	char *sArguments = (char *)malloc(uSize);
	if(!sArguments)
	{
		return Newlib::Fail(ENOMEM);
	}
	sniprintf(sArguments, uSize, "/C %s", sCommand);
	SaveEnvironment();
	int iExitCode = 0;
	const uint uResult = RunApplication(sShell, sArguments, &iExitCode);
	free(sArguments);
	switch(uResult)
	{
		case PROCESS_LONG_ARGUMENTS:
			return Newlib::Fail(E2BIG);
		case PROCESS_EXITED:
			return (iExitCode & 0xFF) << 8;
		case PROCESS_CRASHED:
			return SIGABRT;
		case PROCESS_KILLED:
			return SIGKILL;
		default:
			return 127 << 8; //It did not start.
	}
}

//Runs the application at sPath, a complete path, and returns what process.h says.
static int SpawnApplication(int iMode, const char *sPath, char *const *psArguments)
{
	if(iMode != P_WAIT)
	{
		return Newlib::Fail(EINVAL);
	}
	uint uCount = 0;
	while(psArguments[0] && psArguments[uCount + 1])
	{
		uCount++;
	}
	char *sArguments = JoinArguments(uCount, psArguments + 1);
	if(!sArguments)
	{
		return Newlib::Fail(ENOMEM);
	}
	SaveEnvironment();
	fflush(stdout);
	int iExitCode = 0;
	const uint uResult = RunApplication(sPath, sArguments, &iExitCode);
	free(sArguments);
	switch(uResult)
	{
		case PROCESS_EXITED:
			return iExitCode & 0xFF;
		case PROCESS_LONG_ARGUMENTS:
			return Newlib::Fail(E2BIG);
		case PROCESS_NO_MEMORY:
			return Newlib::Fail(ENOMEM);
		case PROCESS_CRASHED:
			return 128 + SIGABRT;
		case PROCESS_KILLED:
			return 128 + SIGKILL;
		default:
			return Newlib::Fail(ENOEXEC);
	}
}

int spawnv(int iMode, const char *sPath, char *const *psArguments)
{
	char sFullPath[APPLICATION_MAX_PATH];
	return Newlib::GetPath(sPath, sFullPath) ? SpawnApplication(iMode, sFullPath, psArguments) : -1;
}

int spawnvp(int iMode, const char *sName, char *const *psArguments)
{
	char sPath[APPLICATION_MAX_PATH];
	return FindInstalledApplication(sName, sPath) ? SpawnApplication(iMode, sPath, psArguments) : Newlib::Fail(ENOENT);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

long sysconf(int iName)
{
	SYSMEMORYINFO Memory;
	switch(iName)
	{
		case _SC_ARG_MAX:
			return ARG_MAX;
		case _SC_CLK_TCK:
			return CLOCKS_PER_SEC;
		case _SC_OPEN_MAX:
			return OPEN_MAX;
		case _SC_PAGESIZE:
			return MEMORY_PAGE_SIZE;
		case _SC_NPROCESSORS_CONF:
		case _SC_NPROCESSORS_ONLN:
			return GetCpuCount();
		case _SC_PHYS_PAGES:
			SysCall(SYS_MEM_GETINFO, (uintptr_t)&Memory);
			return Memory.Status.uBytesTotal / MEMORY_PAGE_SIZE;
		default:
			return Newlib::Fail(EINVAL);
	}
}

int getpagesize(void)
{
	return MEMORY_PAGE_SIZE;
}

int gethostname(char *sOut, size_t uSize)
{
	return (snprintf(sOut, uSize, "TediOS") < (int)uSize) ? 0 : Newlib::Fail(ENAMETOOLONG);
}

int getdtablesize(void)
{
	return OPEN_MAX;
}

//Random numbers that nobody can guess. At most 256 bytes, as elsewhere.
int getentropy(void *pOut, size_t uBytes)
{
	if(uBytes > 256)
	{
		return Newlib::Fail(EIO);
	}
	SysCall(SYS_RANDOM_GET, (uintptr_t)pOut, uBytes);
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//There is one user, who may do everything.

uid_t getuid(void)		{ return 0; }
uid_t geteuid(void)		{ return 0; }
gid_t getgid(void)		{ return 0; }
gid_t getegid(void)		{ return 0; }
int issetugid(void)		{ return 0; }

extern "C" char *secure_getenv(const char *sName)
{
	return getenv(sName);
}

static struct passwd gUser = { (char *)"user", (char *)"", 0, 0, (char *)"", (char *)"", (char *)"C:\\", (char *)"SHELL" };

char *getlogin(void)
{
	return gUser.pw_name;
}

struct passwd *getpwuid(uid_t iUser)
{
	return (iUser == gUser.pw_uid) ? &gUser : NULL;
}

struct passwd *getpwnam(const char *sName)
{
	return (strcmp(sName, gUser.pw_name) == 0) ? &gUser : NULL;
}
