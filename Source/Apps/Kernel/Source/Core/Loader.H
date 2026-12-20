////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _LOADER_H_
#define _LOADER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Loads and runs programs. Every program runs in a process of its own: its own address space, a thread with its own
        kernel stack, and what it has open.

    A program can run another one (SYS_PROGRAM_RUN): that one shares its console, and the first one waits until it
        ended, then frees it. Or it can start one (SYS_PROGRAM_START): that one runs at the same time on a console of its
        own, and the "Reaper" thread frees it when it ended.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"
#include "../../../../Common/SysCall.H"

#include "Scheduler.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Process {
	uint uId;							//0 for the kernel.
	uint uParentId;
	struct _tag_Process *pParent;		//Only while it waits for this one, NULL for a started program.
	struct _tag_Process *pNext;			//All programs, newest first.
	uint uConsole;						//See Consoles.h, 0 for the one of the shell.
	uint uDesktop;						//See "Desktop/Desktops.h", 0 if it is on none. From the program that started it.
	bool bStarted;						//With SYS_PROGRAM_START: nobody waits to free it, the reaper does.
	PAGEENTRY *pDirectory;					//Its address space, see Paging.H.
	uintptr_t uHeapEnd;
	uint uWindowBytes;			//Of the pixels of its windows, see Desktops.cpp.
	uintptr_t uEntryAddress;
	uintptr_t uImageEndAddress;
	char sPath[PROGRAM_MAX_PATH];
	char sArguments[PROGRAM_MAX_ARGUMENTS];
	char sFolder[PROGRAM_MAX_PATH];		//A program starts in the folder of the one that started it.
	char sEnvironment[ENV_MAX_SIZE];	//"NAME=value" with a null after each, and an empty one at the end.
	uint uResult;						//PROGRAMRESULT, once it ended.
	int iExitCode;
	volatile bool bExited;
	volatile bool bKilled;				//It ends on its way back to the program, see EndIfKilled().
	uint uWaiters;						//In SYS_PROGRAM_WAIT. It is not freed until they are done.
	WAITQUEUE Exited;					//The parent waits here, and SYS_PROGRAM_WAIT.
	bool bEnding;						//A thread ended the whole program, so uResult is set.
	THREAD *pThreads;					//All of its threads, newest first. Each is freed by SYS_THREAD_WAIT, or with it.
	uint uLiveThreads;					//Those that did not end yet. It has ended when none is left.
	WAITQUEUE ThreadEnded;				//SYS_THREAD_WAIT waits here.
} PROCESS;

PROCESS *CurrentProcess(void);			//The kernel process for the threads of the kernel.
uint CurrentProcessId(void);			//Files and sockets belong to it.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//All of these return a PROGRAMRESULT, see "Common/SysCall.H".

//Checks if a file is a program that can run. Returns PROGRAM_EXITED if it is.
uint CheckProgram(const char *sPath);

//Runs a program in a new process, returns when it ends.
uint RunProgram(const char *sPath, const char *sArguments, int *pExitCode = NULL);

//Starts a program in a new process on a free console, and returns. See SYS_PROGRAM_START, WAIT, KILL and LIST.
bool StartReaper(void);					//The thread that frees them, after the scheduler.
//	With bHosted, the current program shows that console: see Consoles.h.
//	With pPipe, its text goes there.
uint StartProgram(const char *sPath, const char *sArguments, uint *pId, bool bHosted, const SYSCONSOLESTART *pOptions = NULL,
	struct _tag_Pipe *pPipe = NULL);
uint WaitProgram(uint uId, uint uTimeout, int *pExitCode);
bool KillProgram(uint uId);
void KillAllPrograms(void);	//All but the shell that the kernel started, for shutting down.
bool AreProgramsRunning(void);	//Those that KillAllPrograms() ends.
void KillDesktopPrograms(uint uDesktop); //The owner of the desktop has ended: so do the programs on it.
bool ShowProgram(uint uId);	//Brings its console to the front. False if there is no such program.
uint ListPrograms(PROGRAMINFO *pOut, uint uMaxCount);

//On the way back to the program: ends the thread if SYS_PROGRAM_KILL asked for that, or another thread ended the
//	program. Interrupts may be off.
void EndIfKilled(void);

//Interrupts the waits of every thread of a program that allow it, for CTRL+C. pProcess can be NULL.
void InterruptProgram(PROCESS *pProcess);
PROCESS *FindProcess(uint uId);	//NULL if no program has that id.

//The threads of the running program, see SYS_THREAD_*.
bool CreateProgramThread(uintptr_t uEntryAddress, uintptr_t uStackAddress, uintptr_t uArgument, uint *pId);
void ExitProgramThread(int iExitCode);	//Does not return.
uint WaitProgramThread(uint uId, uint uTimeout, int *pExitCode);
uint WaitOnAddress(uintptr_t uAddress, uint uExpected, uint uTimeout); //WAITON_*
void WakeAddress(uintptr_t uAddress);

//Copies the arguments of the running program.
void GetProgramArguments(char *sOut, uint uMaxSize);

//The environment variables of the running program, see SYS_ENV_GET.
bool GetProgramEnv(const char *sName, char *sOut, uint uMaxSize);
bool SetProgramEnv(const char *sName, const char *sValue);
bool EnumProgramEnv(uint uIndex, char *sOut, uint uMaxSize);

//The file that the running program was loaded from.
void GetProgramPath(char *sOut, uint uMaxSize);

//The current folder of the running program. Setting it fails if sPath is not a complete path of a folder.
void GetProgramFolder(char *sOut, uint uMaxSize);
bool SetProgramFolder(const char *sPath);

//Ends the running program because of an error. Does not return, RunProgram() returns PROGRAM_CRASHED.
void CrashProgram(const char *sReason, struct regs *r, uintptr_t uFaultAddress); //The address for a page fault.

//Ends the running program because it asked for it. Does not return, RunProgram() returns PROGRAM_EXITED.
void ExitProgram(int iExitCode);

//Adds pages to the heap of the running program, see SYS_MEM_GROWHEAP.
uintptr_t GrowProgramHeap(uint uPages);

//Does the running program have access to all of this memory?
bool IsProgramRange(uintptr_t uAddress, uintptr_t uBytes);

extern "C" void StartUserMode(uintptr_t uEntryAddress, uintptr_t uStackAddress, uintptr_t uArgument); //Exists in "Start.asm". Does not return.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
