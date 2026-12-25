////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _LOADER_CPP_
#define _LOADER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Loads and runs applications, each in a process of its own. See Loader.H.

    CreateProcess() loads the application and its libraries, and creates its address space and its first thread. The new thread only drops to user
        mode. A process can make more threads (SYS_THREAD_CREATE), which share all of it.
    When a thread terminates the process (it returns from ApplicationMain(), crashes or is killed), the other threads are marked
        and end on their way back to the process, or when their wait is interrupted: never in the middle of a system
        call. The last thread to end wakes those that wait for the process. Then FreeProcess() closes what the process
        left open and frees all of its memory: in the parent for RunApplication(), in the reaper thread for StartApplication().

    A thread can not free the stack it runs on, which is why someone else frees the process.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/String.H"
#include "../../../../Common/SysCall.H"

#include "Loader.H"
#include "LoadFiles.h"
#include "BSOD.h"
#include "Debugging.h"
#include "ISR.H"
#include "MemoryManager.h"
#include "Paging.H"
#include "Pipes.h"
#include "Processor.h"
#include "Scheduler.h"
#include "System.h"

#include "../Drivers/Consoles.h"
#include "../Drivers/GraphicsScreen.h"
#include "../Drivers/Keyboard.h"
#include "../Drivers/SerialPort.h"
#include "../Drivers/Timer.H"

#include "../FileSystems/Drives.h"
#include "../FileSystems/FileManager.h"

#include "../Network/Network.h"
#include "../Desktop/Desktops.h"
#include "../Desktop/RemoteScreen.h"
#include "../Sound/Mixer.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_LOG_PATH		128		//Longer paths are cut off in the log.
#define MAX_LOG_ARGUMENTS	100		//The same. Those of a compiler are long, and a serial port only sends 11 KB per second.
#define KERNEL_STACK_SIZE	32768	//For the system calls and interrupts of a process.
#define REAPER_STACK_SIZE	16384
#define REAPERS				2
#define MAX_DEATH_TIME		5000	//Milliseconds until a thread that said that it ends has to be dead.

static PROCESS gKernelProcess;		//Id 0, no directory, no variables, console 0. Owns the threads of the kernel.
KLOCK gProcessLock;					//See Loader.H.
static PROCESS *gProcesses;			//Every process, newest first.
static uint gNextId = 1;
static WAITQUEUE gReapQueue;		//A started process exited, or the last one stopped waiting for it.

//SYS_THREAD_WAITON: the address picks a queue, which it can share with others.
#define WAITON_QUEUES		64
static WAITQUEUE gWaitOnQueues[WAITON_QUEUES];

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

PROCESS *CurrentProcess(void)
{
	THREAD *pThread = Scheduler::Current();
	return (pThread && pThread->pProcess) ? pThread->pProcess : &gKernelProcess;
}

uint CurrentProcessId(void)
{
	return CurrentProcess()->uId;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint CheckApplication(const char *sPath)
{
	ELFFILE File;
	uint uResult;
	LOADSET *pSet = LoadFiles::Begin(sPath);
	do {
		MutexGuard Guard(&gStorageLock);
		LoadFiles::Use(pSet);
		uResult = OpenElf(sPath, ELFTYPE_APPLICATION, &File);
		if(uResult == PROCESS_EXITED)
		{
			CloseElf(&File);
		}
		LoadFiles::Use(NULL);
	} while(LoadFiles::Fetch(pSet));
	LoadFiles::End(pSet);
	return uResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Copies a text, cut off to fit.
static void CopyText(char *sOut, const char *sIn, uint uSize)
{
	strncpy(sOut, sIn, uSize - 1);
	sOut[uSize - 1] = '\0';
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The first code of the thread of a new process, in its own address space.
static void ProcessThread(void *pArgument)
{
	const uintptr_t uEntry = Images::Entry(((PROCESS *)pArgument)->pImage);
	const uintptr_t uFlags = Debugging::ThreadStarts(uEntry, PROCESS_LIMIT_ADDRESS, 0, true);
	StartUserMode(uEntry, PROCESS_LIMIT_ADDRESS, 0, uFlags);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//With the lock of the processes, like the next ones. Interrupts the waits of every thread that allow it. pProcess can be NULL.
static void InterruptProcess(PROCESS *pProcess)
{
	if(pProcess)
	{
		for(THREAD *pThread = pProcess->pThreads; pThread; pThread = pThread->pNextInProcess)
		{
			Scheduler::Interrupt(pThread);
		}
	}
}

PROCESS *FindProcess(uint uId)
{
	PROCESS *pProcess = gProcesses;
	while(pProcess && pProcess->uId != uId)
	{
		pProcess = pProcess->pNext;
	}
	return pProcess;
}

//Takes a process that ended off the list: from here on, only the caller has it. The console it was on goes back to the process that ran it.
static void Unlink(PROCESS *pProcess)
{
	for(PROCESS **ppLink = &gProcesses; *ppLink; ppLink = &(*ppLink)->pNext)
	{
		if(*ppLink == pProcess)
		{
			*ppLink = pProcess->pNext;
			break;
		}
	}
	if(pProcess->pConsole->pForeground == pProcess)
	{
		pProcess->pConsole->pForeground = pProcess->pParent;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool PassBreakAsKey(VCONSOLE *pConsole)
{
	const uint uFlags = KLock_Acquire(&gProcessLock);
	const bool bAsKey = pConsole->pForeground && pConsole->pForeground->bBreakAsKey;
	KLock_Release(&gProcessLock, uFlags);
	if(bAsKey)
	{
		KEYPRESS Key;
		memset(&Key, 0, sizeof(Key));
		Key.uKey = KEY_C;
		Key.uModifiers = KEYMOD_CTRL;
		if(pConsole->bHosted)
		{
			(void)Consoles::SendKey(pConsole, &Key);
		}
		else{
			KBD->AddKey(&Key);
		}
	}
	return bAsKey;
}

void BreakConsole(VCONSOLE *pConsole, uint uActive)
{
	if(!uActive && PassBreakAsKey(pConsole))
	{
		return;
	}
	const uint uFlags = KLock_Acquire(&gProcessLock);
	PROCESS *pProcess = uActive ? FindProcess(uActive) : NULL;
	if(pProcess)
	{
		pConsole = pProcess->pConsole;
	}
	else{
		pProcess = pConsole->pForeground;
	}
	pConsole->bBreak = true; //Before the waits end: their threads look at it.
	//For the network, a key or a timeout. The ones that run it are on the same console, so CTRL+C is for them too: the thread that ran it waits for
	//	its end, but others can be waiting for something else.
	for(; pProcess && pProcess->pConsole == pConsole; pProcess = pProcess->pParent)
	{
		InterruptProcess(pProcess);
	}
	KLock_Release(&gProcessLock, uFlags);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Marks it and the processes that it runs. Each thread ends on its way back to the process, or when its wait is
//	interrupted. With the lock of the processes.
void Kill(PROCESS *pProcess)
{
	if(pProcess->bKilled || pProcess->bExited)
	{
		return;
	}
	pProcess->bKilled = true;
	InterruptProcess(pProcess);
	Scheduler::WakeAll(&pProcess->Resumed); //A debugger can have stopped it.
	for(PROCESS *pChild = gProcesses; pChild; pChild = pChild->pNext)
	{
		if(pChild->pParent == pProcess)
		{
			Kill(pChild);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Ends the current thread. The last thread of a process exits the process: its parent or the reaper frees it.
void ExitProcessThread(int iExitCode)
{
	__asm__ __volatile__ ("sti"); //Also when a fault ended it: the code that failed never continues.
	PROCESS *pProcess = CurrentProcess();
	if(pProcess == &gKernelProcess)
	{
		BSOD("The kernel tried to end itself like a process.");
	}
	Scheduler::AbandonAll(); //A process can crash in a system call, see RequireInput() in SysCall.cpp.
	Scheduler::Current()->iExitCode = iExitCode;

	//The process can be freed as soon as this thread is dead, and not before: FreeProcess() waits for that.
	const uint uFlags = KLock_Acquire(&gProcessLock);
	Scheduler::Current()->bEnded = true; //SYS_THREAD_WAIT can have it now.
	if(--pProcess->uLiveThreads == 0)
	{
		if(!pProcess->bEnding)
		{
			pProcess->bEnding = true;
			pProcess->uResult = PROCESS_EXITED;
			pProcess->iExitCode = iExitCode;
		}
		pProcess->bExited = true;
		Debugging::ProcessEnded(pProcess);
		Scheduler::WakeAll(&pProcess->Exited);
		if(pProcess->bStarted)
		{
			Scheduler::WakeAll(&gReapQueue);
		}
	}
	Scheduler::WakeAll(&pProcess->ThreadEnded);
	KLock_Release(&gProcessLock, uFlags);
	Scheduler::ExitThread();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Terminates the process of the current thread: this thread now, the others soon. The first reason counts.
static void EndProcess(uint uResult, int iExitCode)
{
	PROCESS *pProcess = CurrentProcess();
	if(pProcess != &gKernelProcess)
	{
		const uint uFlags = KLock_Acquire(&gProcessLock);
		if(!pProcess->bEnding)
		{
			pProcess->bEnding = true;
			pProcess->uResult = uResult;
			pProcess->iExitCode = iExitCode;
		}
		Kill(pProcess);
		KLock_Release(&gProcessLock, uFlags);
	}
	ExitProcessThread(iExitCode);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void EndIfKilled(void)
{
	PROCESS *pProcess = CurrentProcess();
	if(pProcess->bKilled && pProcess != &gKernelProcess)
	{
		EndProcess(PROCESS_KILLED, -1);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Makes the address space of a new process, with its application and the libraries of that. sFailed is as in Images::Attach(). After an error, FreeMemory()
//	frees what there is.
static uint PrepareMemory(PROCESS *pProcess, char *sFailed)
{
	uint uResult;
	LOADSET *pSet = LoadFiles::Begin(pProcess->sPath);
	do {
		MutexGuard Guard(&gStorageLock);
		LoadFiles::Use(pSet);
		uResult = Images::Attach(pProcess->sPath, &pProcess->pImage, sFailed);
		if(uResult == PROCESS_EXITED && LoadFiles::IsMissing(pSet)) //There can be another library next to the application.
		{
			Images::Release(pProcess->pImage);
			pProcess->pImage = NULL;
			uResult = PROCESS_FILE_ERROR;
		}
		LoadFiles::Use(NULL);
	} while(LoadFiles::Fetch(pSet));
	LoadFiles::End(pSet);
	if(uResult != PROCESS_EXITED)
	{
		return uResult;
	}
	pProcess->pDirectory = Images::Map(pProcess->pImage);
	if(!pProcess->pDirectory)
	{
		{
			MutexGuard Guard(&gStorageLock);
			(void)Images::FreeUnused();
		}
		pProcess->pDirectory = Images::Map(pProcess->pImage);
	}
	return pProcess->pDirectory ? PROCESS_EXITED : PROCESS_NO_MEMORY;
}

static void FreeMemory(PROCESS *pProcess)
{
	if(pProcess->pDirectory)
	{
		Paging_FreeSpace(pProcess->pDirectory);
	}
	if(pProcess->pImage)
	{
		MutexGuard Guard(&gStorageLock); //Another process can be looking for its application or its libraries.
		Images::Release(pProcess->pImage);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The process itself, when nothing else is left of it.
static void FreeRecord(PROCESS *pProcess)
{
	if(pProcess->sEnvironment)
	{
		free(pProcess->sEnvironment);
	}
	free(pProcess->sArguments);
	free(pProcess);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Makes a process with its thread, which does not run yet: see Launch(). pParent is NULL for a started process.
static uint CreateProcess(const char *sPath, const char *sArguments, PROCESS *pParent, VCONSOLE *pConsole, uint uInputId,
	PROCESS **ppOut)
{
	//Both texts belong to the process that asked, copy them while its address space is in use.
	PROCESS *pCreator = CurrentProcess();
	Scheduler::Lock(&pCreator->Lock);
	pCreator->sFailedLibrary[0] = '\0';
	Scheduler::Unlock(&pCreator->Lock);
	const uint uArguments = strlen(sArguments) + 1;
	if(uArguments > PROCESS_MAX_ARGUMENTS)
	{
		return PROCESS_LONG_ARGUMENTS;
	}
	PROCESS *pProcess = (PROCESS *)calloc(1, sizeof(PROCESS));
	if(!pProcess)
	{
		return PROCESS_NO_MEMORY;
	}
	pProcess->sArguments = (char *)malloc(uArguments);
	if(!pProcess->sArguments)
	{
		free(pProcess);
		return PROCESS_NO_MEMORY;
	}
	memcpy(pProcess->sArguments, sArguments, uArguments);
	pProcess->pParent = pParent;
	pProcess->uParentId = pCreator->uId;
	pProcess->bStarted = (pParent == NULL);
	pProcess->pConsole = pConsole;
	CopyText(pProcess->sPath, sPath, APPLICATION_MAX_PATH);
	Scheduler::Lock(&pCreator->Lock);
	strcpy(pProcess->sDirectory, pCreator->sDirectory);
	bool bEnvironment = true;
	if(pCreator->sEnvironment)
	{
		pProcess->sEnvironment = (char *)malloc(pCreator->uEnvironment);
		bEnvironment = pProcess->sEnvironment != NULL;
	}
	if(pProcess->sEnvironment)
	{
		memcpy(pProcess->sEnvironment, pCreator->sEnvironment, pCreator->uEnvironment);
		pProcess->uEnvironment = pCreator->uEnvironment;
	}
	Scheduler::Unlock(&pCreator->Lock);
	if(!bEnvironment)
	{
		FreeRecord(pProcess);
		return PROCESS_NO_MEMORY;
	}
	pProcess->uHeapEnd = PROCESS_HEAP_ADDRESS;
	pProcess->uStackStart = PROCESS_LIMIT_ADDRESS - PROCESS_STACK_SIZE;

	char sFailed[LIBRARY_NAME_SIZE];
	const uint uResult = PrepareMemory(pProcess, sFailed);
	if(uResult != PROCESS_EXITED)
	{
		Scheduler::Lock(&pCreator->Lock);
		strcpy(pCreator->sFailedLibrary, sFailed);
		Scheduler::Unlock(&pCreator->Lock);
		FreeMemory(pProcess);
		FreeRecord(pProcess);
		return uResult;
	}

	pProcess->pThreads = Scheduler::CreateThread("Process", ProcessThread, pProcess, KERNEL_STACK_SIZE,
		pProcess, pProcess->pDirectory, false);
	pProcess->uLiveThreads = 1;
	if(!pProcess->pThreads)
	{
		FreeMemory(pProcess);
		FreeRecord(pProcess);
		return PROCESS_NO_MEMORY;
	}
	pProcess->pInput = Pipes::Attach(uInputId);

	const uint uFlags = KLock_Acquire(&gProcessLock);
	pProcess->uId = gNextId++;
	pProcess->uDesktop = pCreator->uDesktop;	//Now, because the desktop can have closed while the files were read.
	pProcess->bKilled = pParent && pParent->bKilled; //Kill() did not see this one.
	pProcess->pNext = gProcesses;
	gProcesses = pProcess;
	Debugging::ProcessCreated(pProcess);
	pConsole->pForeground = pProcess; //It gets CTRL+C.
	KLock_Release(&gProcessLock, uFlags);

	char sStart[MAX_LOG_ARGUMENTS];
	CopyText(sStart, pProcess->sArguments, sizeof(sStart));
	Serial->Log("Starting %u: %s %s", pProcess->uId, pProcess->sPath, sStart);
	*ppOut = pProcess;
	return PROCESS_EXITED;
}

//Lets a process of CreateProcess() run. A started one can end, and be freed, before this returns.
static void Launch(PROCESS *pProcess)
{
	Scheduler::StartThread(pProcess->pThreads);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The last thread said that the process has ended, but it can still be on its way out, on another CPU. That takes microseconds.
static void WaitForDeath(const THREAD *pThread)
{
	const uint uStart = GetTickCount();
	while(*(const volatile uint *)&pThread->uState != THREAD_DEAD)
	{
		if(GetTickCount() - uStart > MAX_DEATH_TIME)
		{
			BSOD("A process was freed while it could still run.");
		}
		Scheduler::GiveWay(); //It can be ready on this CPU.
		__asm__ __volatile__ ("pause" : : : "memory");
	}
}

//After its last thread ended, and Unlink(): closes what the process left open and frees all of its memory.
static void FreeProcess(PROCESS *pProcess)
{
	for(const THREAD *pThread = pProcess->pThreads; pThread; pThread = pThread->pNextInProcess)
	{
		WaitForDeath(pThread);
	}

	//The process can leave all of these in any state.
	VCONSOLE *pConsole = pProcess->pConsole;
	Consoles::CloseHost(pProcess->uId);
	Pipes::CloseReader(pProcess->uId);
	Pipes::CloseInputs(pProcess->uId);
	Pipes::Detach(pProcess->pInput);
	RemoteScreen::CloseProcess(pProcess->uId);
	Mixer::CloseProcess(pProcess->uId);
	Desktops::CloseProcess(pProcess->uId);
	Consoles::StopGraphics(pConsole);
	pConsole->Text.SetColor(WHITE, BLACK);
	pConsole->Text.ShowCursor();
	SerialPort::CloseAll(pProcess->uId);
	Debugging::CloseProcess(pProcess->uId);
	{
		MutexGuard Guard(&gStorageLock);
		Files->CloseAllFiles(pProcess->uId);
	}
	Drives::CloseProcess(pProcess->uId);
	Network::CloseProcess(pProcess->uId);
	while(pProcess->pThreads)
	{
		THREAD *pThread = pProcess->pThreads;
		pProcess->pThreads = pThread->pNextInProcess;
		Scheduler::FreeThread(pThread);
	}
	FreeMemory(pProcess);

	const char *sHow = (pProcess->uResult == PROCESS_CRASHED) ? "crashed" : (pProcess->uResult == PROCESS_KILLED) ? "been killed" : "exited";
	Serial->Log("%u: %s has %s", pProcess->uId, pProcess->sPath, sHow);
	FreeRecord(pProcess);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint RunApplication(const char *sPath, const char *sArguments, int *pExitCode, uint uInputId)
{
	PROCESS *pParent = CurrentProcess();
	VCONSOLE *pConsole = Consoles::Current();
	PROCESS *pProcess;
	uint uResult = CreateProcess(sPath, sArguments, pParent, pConsole, uInputId, &pProcess);
	if(uResult != PROCESS_EXITED)
	{
		return uResult;
	}
	Consoles::StopGraphics(pConsole); //Every process starts in text mode.

	//It gets CTRL+C while it runs, then the parent again, see Unlink(). A process that is killed kills the ones it runs too, so the
	//	parent does not need to be woken for that.
	Launch(pProcess);
	for(;;)
	{
		const uint uSeen = pProcess->Exited.uGeneration;
		const uint uFlags = KLock_Acquire(&gProcessLock);
		const bool bDone = pProcess->bExited && pProcess->uWaiters == 0;
		if(bDone)
		{
			Unlink(pProcess);
		}
		KLock_Release(&gProcessLock, uFlags);
		if(bDone)
		{
			break;
		}
		(void)Scheduler::Wait(&pProcess->Exited, uSeen, WAIT_FOREVER, false);
	}

	uResult = pProcess->uResult;
	if(pExitCode)
	{
		*pExitCode = pProcess->iExitCode;
	}
	FreeProcess(pProcess);
	return uResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint StartApplication(const char *sPath, const char *sArguments, uint *pId, bool bHosted, const SYSCONSOLESTART *pOptions, PIPE *pPipe,
	uint uInputId)
{
	VCONSOLE *pConsole = Consoles::Allocate();
	if(!pConsole)
	{
		return PROCESS_NO_MEMORY;
	}

	PROCESS *pProcess;
	const uint uResult = CreateProcess(sPath, sArguments, NULL, pConsole, uInputId, &pProcess);
	if(uResult != PROCESS_EXITED)
	{
		Consoles::Release(pConsole, false);
		return uResult;
	}
	const uint uId = pProcess->uId; //Once it runs, it can be freed at any time.
	pConsole->uProcessId = uId;
	pConsole->pPipe = pPipe;
	if(bHosted)
	{
		Consoles::StartHosting(pConsole, pOptions);
	}
	Launch(pProcess);
	*pId = uId;
	return PROCESS_EXITED;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Frees the started processes that exited, and gives their consoles back. There is more than one of these threads: most of the time, they wait for
//	the locks of what the process used. Unlink() decides which one has the process.
static void ReaperThread(void *pArgument)
{
	(void)Bkl::ReleaseAll();
	for(;;)
	{
		const uint uSeen = gReapQueue.uGeneration;
		const uint uFlags = KLock_Acquire(&gProcessLock);
		//The oldest one first, which is the last in the list. Else it would wait for as long as new ones keep coming.
		PROCESS *pProcess = NULL;
		for(PROCESS *pNext = gProcesses; pNext; pNext = pNext->pNext)
		{
			if(pNext->bStarted && pNext->bExited && pNext->uWaiters == 0)
			{
				pProcess = pNext;
			}
		}
		if(pProcess)
		{
			Unlink(pProcess);
		}
		KLock_Release(&gProcessLock, uFlags);
		if(!pProcess)
		{
			(void)Scheduler::Wait(&gReapQueue, uSeen, WAIT_FOREVER, false);
			continue;
		}

		VCONSOLE *pConsole = pProcess->pConsole;
		char sText[PROCESSINFO_PATH + 96];
		snprintf(sText, sizeof(sText), "\n\n%s has %s.%s\n", pProcess->sPath,
			(pProcess->uResult == PROCESS_CRASHED) ? "crashed" : (pProcess->uResult == PROCESS_KILLED) ? "been killed" : "exited",
			pConsole->bHosted ? "" : " Alt+F1 goes back to the shell.");
		const uint uResult = pProcess->uResult;
		const int iExitCode = pProcess->iExitCode;
		FreeProcess(pProcess);
		if(pConsole->pPipe)
		{
			Pipes::WriterEnded(pConsole->pPipe, uResult, iExitCode);
			pConsole->pPipe = NULL;
		}

		//Nothing is kept of a process that exited, except while its host displays the last text.
		MutexGuard Guard(&gDisplayLock);
		const bool bKeep = pConsole->uHostId && uResult != PROCESS_KILLED;
		//A host sees it when it exited, and says so itself if that matters.
		const bool bTell = !pConsole->bHosted || uResult != PROCESS_EXITED;
		if(bTell && (bKeep || pConsole == Consoles::Front()))
		{
			pConsole->Text.PutS(sText);
		}
		pConsole->uResult = uResult;
		pConsole->iExitCode = iExitCode;
		Consoles::TellHost(pConsole); //Nothing for a console without a host.
		Consoles::Release(pConsole, bKeep);
	}
}

bool StartReaper()
{
	KLock_Init(&gProcessLock, "processes", LOCK_RANK_PROCESSES);
	for(uint uReaper = 0; uReaper < REAPERS; uReaper++)
	{
		if(!Scheduler::CreateThread("Reaper", ReaperThread, NULL, REAPER_STACK_SIZE))
		{
			return uReaper > 0;
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//With the lock of the processes.
static void StopWaiting(PROCESS *pProcess)
{
	if(--pProcess->uWaiters == 0 && pProcess->bExited)
	{
		Scheduler::WakeAll(&pProcess->Exited); //Its parent may wait to free it.
		Scheduler::WakeAll(&gReapQueue);
	}
}

void ReleaseProcess(PROCESS *pProcess)
{
	const uint uFlags = KLock_Acquire(&gProcessLock);
	StopWaiting(pProcess);
	KLock_Release(&gProcessLock, uFlags);
}

uint WaitProcess(uint uId, uint uTimeout, int *pExitCode)
{
	uint uFlags = KLock_Acquire(&gProcessLock);
	PROCESS *pProcess = FindProcess(uId);
	if(pProcess == CurrentProcess())
	{
		pProcess = NULL;
	}
	if(pProcess)
	{
		pProcess->uWaiters++; //It is not freed until this is 0 again.
	}
	KLock_Release(&gProcessLock, uFlags);
	if(!pProcess)
	{
		return PROCESS_NOT_FOUND;
	}

	const uint uStart = GetTickCount();
	uint uSeen = pProcess->Exited.uGeneration;
	while(!pProcess->bExited)
	{
		const uint uPassed = GetTickCount() - uStart;
		if(uTimeout != WAIT_FOREVER && uPassed >= uTimeout)
		{
			break;
		}
		if(Scheduler::Wait(&pProcess->Exited, uSeen, (uTimeout == WAIT_FOREVER) ? WAIT_FOREVER : uTimeout - uPassed,
			true) == WAKE_KILLED)
		{
			break;
		}
		uSeen = pProcess->Exited.uGeneration;
	}

	uFlags = KLock_Acquire(&gProcessLock);
	const uint uResult = pProcess->bExited ? pProcess->uResult : PROCESS_RUNNING;
	const int iExitCode = pProcess->iExitCode;
	StopWaiting(pProcess);
	KLock_Release(&gProcessLock, uFlags);
	*pExitCode = iExitCode;
	return uResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


bool ShowProcess(uint uId)
{
	MutexGuard Guard(&gDisplayLock); //So that the console is not freed.
	const uint uFlags = KLock_Acquire(&gProcessLock);
	const PROCESS *pProcess = FindProcess(uId);
	VCONSOLE *pCurrent = pProcess ? pProcess->pConsole : NULL;
	KLock_Release(&gProcessLock, uFlags);
	if(pCurrent && pCurrent->bHosted && !pCurrent->uGraphicsWidth)
	{
		Consoles::ShowHome(pCurrent); //It is in a form there.
		return true;
	}
	if(pCurrent)
	{
		Consoles::RequestSwitch(pCurrent->uIndex); //A process that another one runs is on the console of that one.
		return true;
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A hosted process that exited leaves its console to its host, killing it frees that.
bool KillProcess(uint uId)
{
	const uint uFlags = KLock_Acquire(&gProcessLock);
	PROCESS *pProcess = FindProcess(uId);
	const bool bRuns = pProcess && !pProcess->bExited;
	if(bRuns)
	{
		Kill(pProcess);
	}
	KLock_Release(&gProcessLock, uFlags);
	if(bRuns)
	{
		return true;
	}

	MutexGuard Guard(&gDisplayLock);
	VCONSOLE *pConsole = Consoles::FindHosted(uId);
	if(!pConsole)
	{
		return false;
	}
	pConsole->uHostId = 0; //If the reaper did not free the process yet, it frees the console too.
	Consoles::Dismiss(pConsole);
	return true;
}

//The first shell. The kernel would start it again.
static bool IsFirstShell(const PROCESS *pProcess)
{
	return !pProcess->bStarted && (!pProcess->pParent || pProcess->pParent == &gKernelProcess);
}

void KillAllProcesses(void)
{
	const uint uFlags = KLock_Acquire(&gProcessLock);
	for(PROCESS *pProcess = gProcesses; pProcess; pProcess = pProcess->pNext)
	{
		if(!IsFirstShell(pProcess))
		{
			Kill(pProcess);
		}
	}
	KLock_Release(&gProcessLock, uFlags);
}

bool AreProcessesRunning(void)
{
	bool bRunning = false;
	const uint uFlags = KLock_Acquire(&gProcessLock);
	for(const PROCESS *pProcess = gProcesses; pProcess; pProcess = pProcess->pNext)
	{
		bRunning |= !IsFirstShell(pProcess) && !pProcess->bExited;
	}
	KLock_Release(&gProcessLock, uFlags);
	return bRunning;
}

void KillDesktopProcesses(uint uDesktop)
{
	const uint uFlags = KLock_Acquire(&gProcessLock);
	for(PROCESS *pProcess = gProcesses; pProcess; pProcess = pProcess->pNext)
	{
		if(pProcess->uDesktop == uDesktop)
		{
			pProcess->uDesktop = 0; //It can not make forms any more.
			if(!pProcess->bExited)
			{
				Kill(pProcess);
			}
		}
	}
	KLock_Release(&gProcessLock, uFlags);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint ListProcesses(PROCESSINFO *pOut, uint uMaxCount)
{
	uint uCount = 0;
	const uint uFlags = KLock_Acquire(&gProcessLock);
	for(PROCESS *pProcess = gProcesses; pProcess; pProcess = pProcess->pNext)
	{
		if(pProcess->bExited)
		{
			continue; //It is freed soon.
		}
		if(uCount++ >= uMaxCount)
		{
			continue;
		}
		PROCESSINFO *pInfo = &pOut[uCount - 1];
		pInfo->uId = pProcess->uId;
		pInfo->uParentId = pProcess->uParentId;

		pInfo->uState = PROCESSSTATE_WAITING;
		pInfo->uCpu = 0;
		pInfo->uCpuTime = 0;
		ui64 uMicroseconds = 0;
		pInfo->uThreads = 0;
		for(const THREAD *pThread = pProcess->pThreads; pThread; pThread = pThread->pNextInProcess)
		{
			uMicroseconds += pThread->uCpuMicroseconds;
			if(pThread->uState == THREAD_RUNNING) //Maybe on another CPU right now.
			{
				uMicroseconds += GetMicroseconds() - pThread->uRunStartMicroseconds;
			}
			if(pThread->uState != THREAD_DEAD)
			{
				pInfo->uThreads++;
			}
			if((pThread->uState == THREAD_RUNNING || pThread->uState == THREAD_READY)
				&& pInfo->uState != PROCESSSTATE_RUNNING)
			{
				pInfo->uState = PROCESSSTATE_RUNNING;
				pInfo->uCpu = pThread->uCpu;
			}
		}
		pInfo->uCpuTime = (uint)(uMicroseconds / 1000);
		pInfo->uMemory = Images::PrivateBytes(pProcess->pImage)
			+ (PROCESS_LIMIT_ADDRESS - pProcess->uStackStart)
			+ (pProcess->uHeapEnd - PROCESS_HEAP_ADDRESS) + pProcess->uFormBytes;
		CopyText(pInfo->sPath, pProcess->sPath, PROCESSINFO_PATH);
	}
	KLock_Release(&gProcessLock, uFlags);
	return uCount;
}

////

uint GetProcessArguments(char *sOut, uint uMaxSize)
{
	const char *sArguments = CurrentProcess()->sArguments;
	const uint uLength = strlen(sArguments);
	if(uMaxSize > 0)
	{
		const uint uCopy = (uLength < uMaxSize) ? uLength : uMaxSize - 1;
		memcpy(sOut, sArguments, uCopy);
		sOut[uCopy] = '\0';
	}
	return uLength;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Environment variables:

//The length of the name, if it is valid: letters, digits and _. Returns 0 if it is not.
static uint EnvNameLength(const char *sName)
{
	uint uLength = 0;
	for(; sName[uLength]; uLength++)
	{
		const char c = sName[uLength];
		if(!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'))
		{
			return 0;
		}
	}
	return (uLength < ENV_MAX_NAME) ? uLength : 0;
}

//The entry "NAME=value" of the name, or NULL.
static char *FindEnv(const char *sName, uint uNameLength)
{
	char *sEntry = CurrentProcess()->sEnvironment;
	while(sEntry && *sEntry)
	{
		if(strnicmp(sEntry, sName, uNameLength) == 0 && sEntry[uNameLength] == '=')
		{
			return sEntry;
		}
		sEntry += strlen(sEntry) + 1;
	}
	return NULL;
}

//Copies as much as there is room for. Returns the length of all of it.
static uint CopyEnv(const char *sText, char *sOut, uint uMaxSize)
{
	if(uMaxSize > 0)
	{
		CopyText(sOut, sText, uMaxSize);
	}
	return strlen(sText);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint GetProcessEnv(const char *sName, char *sOut, uint uMaxSize)
{
	MutexGuard Guard(&CurrentProcess()->Lock);
	const uint uNameLength = EnvNameLength(sName);
	const char *sEntry = uNameLength ? FindEnv(sName, uNameLength) : NULL;
	return sEntry ? CopyEnv(sEntry + uNameLength + 1, sOut, uMaxSize) : 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SetProcessEnv(const char *sNameIn, const char *sValueIn)
{
	//Copies, because another thread of the process could change them after the lengths were checked.
	static MUTEX CopyLock;
	static char sName[ENV_MAX_NAME + 1];
	static char sValue[ENV_MAX_SIZE + 1];
	MutexGuard Copies(&CopyLock);
	CopyText(sName, sNameIn, sizeof(sName));
	CopyText(sValue, sValueIn, sizeof(sValue)); //One that is cut off does not fit anyway.

	PROCESS *pProcess = CurrentProcess();
	MutexGuard Guard(&pProcess->Lock);
	const uint uNameLength = EnvNameLength(sName);
	if(!uNameLength)
	{
		return false;
	}

	//All others in the same order, and then the new one.
	char *sOld = FindEnv(sName, uNameLength);
	const uint uOldSize = sOld ? strlen(sOld) + 1 : 0;
	const uint uNewSize = sValue[0] ? uNameLength + 1 + strlen(sValue) + 1 : 0;
	const uint uOthers = pProcess->uEnvironment ? pProcess->uEnvironment - 1 - uOldSize : 0;	//Without the empty one at the end.
	const uint uSize = uOthers + uNewSize + 1;
	if(uNewSize && uSize > ENV_MAX_SIZE)
	{
		return false;
	}
	char *sNew = (char *)malloc(uSize);
	if(!sNew)
	{
		return false;
	}
	const uint uBefore = sOld ? (uint)(sOld - pProcess->sEnvironment) : uOthers;
	memcpy(sNew, pProcess->sEnvironment, uBefore);
	memcpy(sNew + uBefore, pProcess->sEnvironment + uBefore + uOldSize, uOthers - uBefore);
	if(uNewSize)
	{
		for(uint uChar = 0; uChar < uNameLength; uChar++)
		{
			sNew[uOthers + uChar] = ToUpper(sName[uChar]);
		}
		sNew[uOthers + uNameLength] = '=';
		strcpy(sNew + uOthers + uNameLength + 1, sValue);
	}
	sNew[uSize - 1] = '\0';
	if(pProcess->sEnvironment)
	{
		free(pProcess->sEnvironment);
	}
	pProcess->sEnvironment = sNew;
	pProcess->uEnvironment = uSize;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint EnumProcessEnv(uint uIndex, char *sOut, uint uMaxSize)
{
	MutexGuard Guard(&CurrentProcess()->Lock);
	const char *sEntry = CurrentProcess()->sEnvironment;
	for(; sEntry && *sEntry && uIndex > 0; uIndex--)
	{
		sEntry += strlen(sEntry) + 1;
	}
	return (sEntry && *sEntry) ? CopyEnv(sEntry, sOut, uMaxSize) : 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uintptr_t GrowProcessHeap(uint uPages)
{
	PROCESS *pProcess = CurrentProcess();
	if(pProcess == &gKernelProcess)
	{
		return 0;
	}
	bool bAgain;
	uintptr_t uAddress;
	do
	{
		{
			MutexGuard Guard(&pProcess->Lock);
			uAddress = Paging_GrowHeap(pProcess->pDirectory, &pProcess->uHeapEnd, uPages);
		}
		bAgain = false;
		if(!uAddress)
		{
			MutexGuard Guard(&gStorageLock); //Without the other lock: reading a file takes that one after this.
			bAgain = Images::FreeUnused();
		}
	} while(bAgain);
	return uAddress;
}

bool GrowProcessStack(uintptr_t uAddress)
{
	PROCESS *pProcess = CurrentProcess();
	if(pProcess == &gKernelProcess)
	{
		return false;
	}
	MutexGuard Guard(&pProcess->Lock);
	//Another thread can have made it larger just before.
	return Paging_IsProcessRange(pProcess->pDirectory, uAddress, 1, true) || Paging_GrowStack(pProcess->pDirectory, &pProcess->uStackStart, uAddress);
}

//A system call can get a buffer on the stack, below the pages that it has so far.
bool IsProcessRange(uintptr_t uAddress, uintptr_t uBytes, bool bWrite)
{
	PROCESS *pProcess = CurrentProcess();
	if(pProcess == &gKernelProcess)
	{
		return false;
	}
	if(uAddress < pProcess->uStackStart && uBytes <= PROCESS_STACK_MAX && uAddress + uBytes <= PROCESS_LIMIT_ADDRESS)
	{
		MutexGuard Guard(&pProcess->Lock);
		(void)Paging_GrowStack(pProcess->pDirectory, &pProcess->uStackStart, uAddress);
	}
	//Pages above the end of the heap can be there for a moment, while another thread makes it larger.
	const uintptr_t uLast = uAddress + (uBytes > 0 ? uBytes - 1 : 0);
	if(uAddress < PROCESS_HEAP_LIMIT && uLast >= PROCESS_HEAP_ADDRESS && uLast >= pProcess->uHeapEnd)
	{
		return false;
	}
	return Paging_IsProcessRange(pProcess->pDirectory, uAddress, uBytes, bWrite);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void GetProcessPath(char *sOut, uint uMaxSize)
{
	if(uMaxSize > 0)
	{
		strncpy(sOut, CurrentProcess()->sPath, uMaxSize - 1);
		sOut[uMaxSize - 1] = '\0';
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void GetFailedLibrary(char *sOut, uint uMaxSize)
{
	if(uMaxSize > 0)
	{
		MutexGuard Guard(&CurrentProcess()->Lock);
		CopyText(sOut, CurrentProcess()->sFailedLibrary, uMaxSize);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void GetProcessDirectory(char *sOut, uint uMaxSize)
{
	if(uMaxSize > 0)
	{
		MutexGuard Guard(&CurrentProcess()->Lock);
		strncpy(sOut, CurrentProcess()->sDirectory, uMaxSize - 1);
		sOut[uMaxSize - 1] = '\0';
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SetProcessDirectory(const char *sPathIn)
{
	SYSFILEINFO Info;
	char sPath[APPLICATION_MAX_PATH + 1]; //A copy, because another thread of the process could change it after it was checked.
	CopyText(sPath, sPathIn, sizeof(sPath));
	if(strlen(sPath) >= APPLICATION_MAX_PATH || sPath[0] == '\0' || sPath[1] != ':' || sPath[2] != '\\')
	{
		return false;
	}
	bool bFound;
	if(Drives::Has(sPath))
	{
		bFound = Drives::GetFileInfo(sPath, &Info);
	}
	else{
		MutexGuard Guard(&gStorageLock);
		bFound = Files->GetFileInfo(sPath, &Info);
	}
	if(!bFound || !(Info.uAttributes & FILEATTRIB_DIRECTORY))
	{
		return false;
	}
	MutexGuard Own(&CurrentProcess()->Lock);
	strcpy(CurrentProcess()->sDirectory, sPath);
	CurrentProcess()->sDirectory[0] = ToUpper(sPath[0]);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
	Only call this while handling an interrupt or system call of the process.
*/
void CrashProcess(const char *sReason, struct regs *r, uintptr_t uFaultAddress)
{
	Scheduler::AbandonAll(); //The system call that it crashed in does not go on, and what follows takes the locks in their order.
	Debugging::BeforeCrash(sReason, r, uFaultAddress);
	SerialPort::CloseAll(CurrentProcessId()); //The reason belongs in the log.
	{
		MutexGuard Guard(&gDisplayLock);
		Graphics->Stop();
	}
	Console->SetColor(RED, BLACK);
	printf("\n\nThe process has been terminated: %s\n", sReason);
	Console->SetColor(WHITE, BLACK);
	if(r->int_no == INT_PAGE_FAULT)
	{
		printf("\tTried to %s memory at 0x%p\n", (r->err_code & 2) ? "write" : "read", (void *)uFaultAddress);
	}
	printf("\tAddress: 0x%p, Error code: 0x%X, Stack: 0x%p\n", (void *)r->rip, (uint)r->err_code, (void *)r->rsp);
	uint uOffset;
	const char *sLibrary = Libraries::Find(Images::LibrariesOf(CurrentProcess()->pImage), r->rip, &uOffset);
	if(sLibrary)
	{
		printf("\tThat is in the library %s, at 0x%X\n", sLibrary, uOffset);
	}
	printf("\tRAX: %p  RBX: %p  RCX: %p  RDX: %p\n", (void *)r->rax, (void *)r->rbx, (void *)r->rcx, (void *)r->rdx);
	printf("\tRSI: %p  RDI: %p  RBP: %p  R8:  %p\n", (void *)r->rsi, (void *)r->rdi, (void *)r->rbp, (void *)r->r8);
	printf("\tR9:  %p  R10: %p  R11: %p  R12: %p\n", (void *)r->r9, (void *)r->r10, (void *)r->r11, (void *)r->r12);
	printf("\tR13: %p  R14: %p  R15: %p\n\n", (void *)r->r13, (void *)r->r14, (void *)r->r15);

	EndProcess(PROCESS_CRASHED, -1);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ExitProcess(int iExitCode)
{
	EndProcess(PROCESS_EXITED, iExitCode); //See SYS_PROCESS_WAIT.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The first code of another thread of a process. CreateProcessThread() gave it the place to start.
static void ProcessThreadStart(void *pArgument)
{
	THREAD *pThread = Scheduler::Current();
	const uintptr_t uFlags = Debugging::ThreadStarts(pThread->uStartAddress, pThread->uStartStack, pThread->uStartArgument, false);
	StartUserMode(pThread->uStartAddress, pThread->uStartStack, pThread->uStartArgument, uFlags);
}

bool CreateProcessThread(uintptr_t uEntryAddress, uintptr_t uStackAddress, uintptr_t uArgument, uint *pId)
{
	PROCESS *pProcess = CurrentProcess();
	if(pProcess == &gKernelProcess || pProcess->bKilled
		|| !IsProcessRange(uEntryAddress, 1, false)
		|| uStackAddress % sizeof(uintptr_t) != 0 || !IsProcessRange(uStackAddress - sizeof(uintptr_t), sizeof(uintptr_t), true))
	{
		return false;
	}
	THREAD *pThread = Scheduler::CreateThread("Thread", ProcessThreadStart, NULL, KERNEL_STACK_SIZE, pProcess,
		pProcess->pDirectory, false);
	if(!pThread)
	{
		return false;
	}
	pThread->uStartAddress = uEntryAddress;
	pThread->uStartStack = uStackAddress;
	pThread->uStartArgument = uArgument;
	const uint uId = pThread->uId; //Another thread can wait for it and free it once it runs.
	const uint uFlags = KLock_Acquire(&gProcessLock);
	pThread->pNextInProcess = pProcess->pThreads;
	pProcess->pThreads = pThread;
	pProcess->uLiveThreads++;
	KLock_Release(&gProcessLock, uFlags);
	Scheduler::StartThread(pThread);
	*pId = uId;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Looks the thread up again after each wait: another thread may have waited for it too, and freed it.
uint WaitProcessThread(uint uId, uint uTimeout, int *pExitCode)
{
	PROCESS *pProcess = CurrentProcess();
	const uint uStart = GetTickCount();
	for(;;)
	{
		const uint uSeen = pProcess->ThreadEnded.uGeneration;
		const uint uFlags = KLock_Acquire(&gProcessLock);
		THREAD **ppLink = &pProcess->pThreads;
		while(*ppLink && (*ppLink)->uId != uId)
		{
			ppLink = &(*ppLink)->pNextInProcess;
		}
		THREAD *pThread = *ppLink;
		const bool bFound = pThread && pThread != Scheduler::Current();
		const bool bEnded = bFound && pThread->bEnded;
		if(bEnded)
		{
			*ppLink = pThread->pNextInProcess; //From here on, only this thread has it.
		}
		KLock_Release(&gProcessLock, uFlags);
		if(!bFound)
		{
			return PROCESS_NOT_FOUND;
		}
		if(bEnded)
		{
			WaitForDeath(pThread);
			const int iExitCode = pThread->iExitCode;
			Scheduler::FreeThread(pThread);
			*pExitCode = iExitCode;
			return PROCESS_EXITED;
		}

		const uint uPassed = GetTickCount() - uStart;
		if(uTimeout != WAIT_FOREVER && uPassed >= uTimeout)
		{
			return PROCESS_RUNNING;
		}
		if(Scheduler::Wait(&pProcess->ThreadEnded, uSeen, (uTimeout == WAIT_FOREVER) ? WAIT_FOREVER : uTimeout - uPassed,
			true) == WAKE_KILLED)
		{
			return PROCESS_RUNNING;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The process changes the value first, and then calls SYS_THREAD_WAKE. The generation is read before the value, so a wake that comes in between
//	ends the wait at once.
static WAITQUEUE *WaitOnQueue(uintptr_t uAddress)
{
	return &gWaitOnQueues[(((uintptr_t)CurrentProcess()->pDirectory >> 12) + (uAddress >> 2)) % WAITON_QUEUES];
}

uint WaitOnAddress(uintptr_t uAddress, uint uExpected, uint uTimeout)
{
	WAITQUEUE *pQueue = WaitOnQueue(uAddress);
	const uint uSeen = pQueue->uGeneration;
	if(*(volatile uint *)uAddress != uExpected)
	{
		return WAITON_WOKEN;
	}
	Scheduler::Current()->uWaitAddress = uAddress;
	switch(Scheduler::Wait(pQueue, uSeen, uTimeout, true))
	{
		case WAKE_EVENT:
			return WAITON_WOKEN;
		case WAKE_TIMEOUT:
			return WAITON_TIMEOUT;
		default:
			return WAITON_INTERRUPTED;
	}
}

void WakeAddress(uintptr_t uAddress)
{
	Scheduler::WakeAddress(WaitOnQueue(uAddress), CurrentProcess(), uAddress);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
