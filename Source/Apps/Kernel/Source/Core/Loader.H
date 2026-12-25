////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _LOADER_H_
#define _LOADER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Loads and runs applications. Every application runs in a process of its own: its own address space, a thread with its own
        kernel stack, and what it has open.

    A process can run another one (SYS_PROCESS_RUN): that one shares its console, and the first one waits until it
        ended, then frees it. Or it can start one (SYS_PROCESS_START): that one runs at the same time on a console of its
        own, and the "Reaper" thread frees it when it ended.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"
#include "../../../../Common/SysCall.H"

#include "Images.h"
#include "Scheduler.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Two locks: "the processes" (a KLOCK in Loader.cpp) is for the list, the threads in it, how a process ends, uDesktop, and
//	pForeground of the consoles. Lock (a MUTEX) is for the page tables of the process, uHeapEnd, uStackStart, its directory and its variables.
//	What is not listed there does not change while its threads run.
typedef struct _tag_Process {
	uint uId;							//0 for the kernel.
	uint uParentId;
	struct _tag_Process *pParent;		//Only while it waits for this one, NULL for a started process.
	struct _tag_Process *pNext;			//All processes, newest first.
	MUTEX Lock;
	struct _tag_Input *pInput;			//See Pipes.h, NULL for none. Does not change while it runs.
	struct _tag_Virtual_Console *pConsole; //See Consoles.h. NULL for the kernel, which has the one of the shell.
	uint uDesktop;						//See "Desktop/Desktops.h", 0 if it is on none. From the process that started it.
	bool bStarted;						//With SYS_PROCESS_START: nobody waits to free it, the reaper does.
	PAGEENTRY *pDirectory;					//Its address space, see Paging.H.
	uintptr_t uHeapEnd;
	uintptr_t uStackStart;				//The lowest address of the stack of the first thread, see Paging_GrowStack().
	uint uFormBytes;			//Of the pixels of its forms, see Desktops.cpp.
	APPLICATIONIMAGE *pImage;			//The application, with its libraries. NULL for the kernel.
	char sFailedLibrary[LIBRARY_NAME_SIZE];	//See SYS_LIBRARY_GETFAILED.
	char sPath[APPLICATION_MAX_PATH];
	char *sArguments;					//Allocated.
	char sDirectory[APPLICATION_MAX_PATH];	//A process starts in the directory of the one that started it.
	char *sEnvironment;					//Allocated: "NAME=value" with a null after each, and an empty one at the end. NULL without variables.
	uint uEnvironment;					//Its bytes.
	uint uResult;						//PROCESSRESULT, once it ended.
	int iExitCode;
	volatile bool bExited;
	volatile bool bKilled;				//It ends on its way back to the process, see EndIfKilled().
	volatile bool bBreakAsKey;			//CTRL+C is a key for it, see SYS_KBD_BREAKASKEY.
	uint uWaiters;						//In SYS_PROCESS_WAIT. It is not freed until they are done.
	WAITQUEUE Exited;					//The parent waits here, and SYS_PROCESS_WAIT.
	bool bEnding;						//A thread ended the whole process, so uResult is set.
	THREAD *pThreads;					//All of its threads, newest first. Each is freed by SYS_THREAD_WAIT, or with it.
	volatile uint uLiveThreads;			//Those that did not end yet. It has ended when none is left.
	WAITQUEUE ThreadEnded;				//SYS_THREAD_WAIT waits here.
	volatile bool bDebugged;			//See Debugging.h.
	WAITQUEUE Resumed;					//Its threads wait here while a debugger has stopped it.
} PROCESS;

PROCESS *CurrentProcess(void);			//The kernel process for the threads of the kernel.
uint CurrentProcessId(void);			//Files and sockets belong to it.

extern KLOCK gProcessLock;				//The lock of the processes, only for Loader.cpp and Debugging.cpp. The caller of these two has it:
PROCESS *FindProcess(uint uId);			//NULL if there is none.
void Kill(PROCESS *pProcess);			//And the processes that it runs. Each thread ends on its way back to the process.
void ReleaseProcess(PROCESS *pProcess);	//Without the lock: after uWaiters++, it can be freed again.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//All of these return a PROCESSRESULT, see "Common/SysCall.H".

//Checks if a file is an application that can run. Returns PROCESS_EXITED if it is.
uint CheckApplication(const char *sPath);

//Runs an application in a new process, returns when it exits.
uint RunApplication(const char *sPath, const char *sArguments, int *pExitCode = NULL, uint uInputId = INPUT_OWN);

//Starts an application in a new process on a free console, and returns. See SYS_PROCESS_START, WAIT, KILL and LIST.
bool StartReaper();					//The thread that frees them, after the scheduler.
//	With bHosted, the current process displays that console: see Consoles.h.
//	With pPipe, its text goes there.
uint StartApplication(const char *sPath, const char *sArguments, uint *pId, bool bHosted, const SYSCONSOLESTART *pOptions = NULL,
	struct _tag_Pipe *pPipe = NULL, uint uInputId = INPUT_NONE);
uint WaitProcess(uint uId, uint uTimeout, int *pExitCode);
bool KillProcess(uint uId);
void KillAllProcesses(void);	//All but the shell that the kernel started, for shutting down.
bool AreProcessesRunning(void);	//Those that KillAllProcesses() ends.
void KillDesktopProcesses(uint uDesktop); //The owner of the desktop has ended: so do the processes on it.
bool ShowProcess(uint uId);	//Brings its console to the front. False if there is no such process.
uint ListProcesses(PROCESSINFO *pOut, uint uMaxCount);

//On the way back to the process: ends the thread if SYS_PROCESS_KILL asked for that, or another thread ended the
//	process. Interrupts may be off.
void EndIfKilled(void);


//CTRL+C for the process uActive, on its own console, or if there is none (0) for the one that runs on pConsole.
void BreakConsole(struct _tag_Virtual_Console *pConsole, uint uActive);
bool PassBreakAsKey(struct _tag_Virtual_Console *pConsole);	//False if the process that runs on it does not want CTRL+C as a key, see SYS_KBD_BREAKASKEY.

//The threads of the process, see SYS_THREAD_*.
bool CreateProcessThread(uintptr_t uEntryAddress, uintptr_t uStackAddress, uintptr_t uArgument, uint *pId);
void ExitProcessThread(int iExitCode);	//Does not return.
uint WaitProcessThread(uint uId, uint uTimeout, int *pExitCode);
uint WaitOnAddress(uintptr_t uAddress, uint uExpected, uint uTimeout); //WAITON_*
void WakeAddress(uintptr_t uAddress);

//Copies the arguments of the process.
uint GetProcessArguments(char *sOut, uint uMaxSize);	//Returns the length of all of them.

//The environment variables of the process, see SYS_ENV_GET.
uint GetProcessEnv(const char *sName, char *sOut, uint uMaxSize);
bool SetProcessEnv(const char *sName, const char *sValue);
uint EnumProcessEnv(uint uIndex, char *sOut, uint uMaxSize);

//The file that the process was loaded from.
void GetProcessPath(char *sOut, uint uMaxSize);

//The current directory of the process. Setting it fails if sPath is not a complete path of a directory.
void GetProcessDirectory(char *sOut, uint uMaxSize);
bool SetProcessDirectory(const char *sPath);

//Terminates the process because of an error. Does not return, RunApplication() returns PROCESS_CRASHED.
void CrashProcess(const char *sReason, struct regs *r, uintptr_t uFaultAddress); //The address for a page fault.

//Terminates the process because it asked for it. Does not return, RunApplication() returns PROCESS_EXITED.
void ExitProcess(int iExitCode);

//Adds pages to the heap of the process, see SYS_MEM_GROWHEAP.
uintptr_t GrowProcessHeap(uint uPages);

//Gives the stack of the first thread more pages, after a page fault at uAddress. False if that is not where the stack can grow.
bool GrowProcessStack(uintptr_t uAddress);

//Does the process have access to all of this memory? With bWrite, can it also write there? Not in the code of a library. Memory
//	below the stack that the stack can grow into gets its pages first.
bool IsProcessRange(uintptr_t uAddress, uintptr_t uBytes, bool bWrite);

//The library that the last application that this process wanted to start could not use. Empty if there was none.
void GetFailedLibrary(char *sOut, uint uMaxSize);

extern "C" void StartUserMode(uintptr_t uEntryAddress, uintptr_t uStackAddress, uintptr_t uArgument, uintptr_t uFlags); //Exists in "Start.asm". Does not return.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
