////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _LOADER_CPP_
#define _LOADER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Loads and runs applications, each in a process of its own. See Loader.H.

    CreateProcess() checks the application, and creates its address space and its first thread. The new thread loads the
        application itself, because only then is its address space in use, and drops to user mode. A process can make more
        threads (SYS_THREAD_CREATE), which share all of it.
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
#include "BSOD.h"
#include "ISR.H"
#include "MemoryManager.h"
#include "Paging.H"
#include "Pipes.h"
#include "Processor.h"
#include "Scheduler.h"
#include "System.h"

#include "../Drivers/Consoles.h"
#include "../Drivers/GraphicsScreen.h"
#include "../Drivers/SerialPort.h"
#include "../Drivers/Timer.H"

#include "../FileSystems/FileManager.h"

#include "../Network/Network.h"
#include "../Desktop/Desktops.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_LOG_PATH		128		//Longer paths are cut off in the log.
#define KERNEL_STACK_SIZE	32768	//For the system calls and interrupts of a process.
#define REAPER_STACK_SIZE	16384
#define REAPERS				2
#define MAX_DEATH_TIME		5000	//Milliseconds until a thread that said that it ends has to be dead.

static PROCESS gKernelProcess;		//Id 0, no directory, no variables, console 0. Owns the threads of the kernel.
static KLOCK gProcessLock;			//See Loader.H.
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
	uint uHandle;
	BINARYHEADER Header;

	MutexGuard Guard(&gStorageLock);
	const uint uResult = OpenBinary(sPath, 0, &uHandle, &Header);
	if(uResult == PROCESS_EXITED)
	{
		Files->CloseFile(uHandle);
	}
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
//The first code of the thread of a new process, in its own address space: loads the application and starts it.
static void ProcessThread(void *pArgument)
{
	PROCESS *pProcess = (PROCESS *)pArgument;

	uint uHandle;
	BINARYHEADER Header;
	uint uResult;
	{
		MutexGuard Guard(&gStorageLock);
		uResult = OpenBinary(pProcess->sPath, 0, &uHandle, &Header);
		if(uResult == PROCESS_EXITED)
		{
			//The file could have changed since CreateProcess() looked at it.
			const bool bLoaded = memcmp((void *)&Header, (void *)&pProcess->Image.Header, sizeof(Header)) == 0
				&& ReadBinaryMemory(uHandle, &Header, (void *)PROCESS_IMAGE_ADDRESS);
			Files->CloseFile(uHandle);
			if(bLoaded)
			{
				BindBinary(&pProcess->Image, (byte *)PROCESS_IMAGE_ADDRESS, PROCESS_IMAGE_ADDRESS, &pProcess->Libraries);
			}
			uResult = bLoaded ? PROCESS_EXITED : PROCESS_FILE_ERROR;
		}
		FreeBinaryTables(&pProcess->Image);
	}

	if(uResult != PROCESS_EXITED)
	{
		pProcess->bEnding = true;
		pProcess->uResult = uResult;
		ExitProcessThread(0);
	}

	StartUserMode(PROCESS_IMAGE_ADDRESS + Header.uEntry, PROCESS_LIMIT_ADDRESS, 0);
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

static PROCESS *FindProcess(uint uId)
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

void BreakConsole(VCONSOLE *pConsole, uint uActive)
{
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
static void Kill(PROCESS *pProcess)
{
	if(pProcess->bKilled || pProcess->bExited)
	{
		return;
	}
	pProcess->bKilled = true;
	InterruptProcess(pProcess);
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
//Loads the libraries of a new process and makes its address space. The application itself is only loaded by its own thread, then the file
//	belongs to the process. After an error, FreeMemory() frees what there is.
static uint PrepareMemory(PROCESS *pProcess)
{
	MutexGuard Guard(&gStorageLock);
	uint uHandle;
	BINARYHEADER Header;
	uint uResult = OpenBinary(pProcess->sPath, 0, &uHandle, &Header);
	if(uResult != PROCESS_EXITED)
	{
		return uResult;
	}
	uResult = ReadBinaryTables(uHandle, &Header, &pProcess->Image);
	Files->CloseFile(uHandle);
	if(uResult == PROCESS_EXITED)
	{
		uResult = Libraries::Attach(pProcess->sPath, &pProcess->Image, &pProcess->Libraries);
	}
	if(uResult != PROCESS_EXITED)
	{
		return uResult;
	}
	pProcess->pDirectory = Paging_CreateSpace(Header.uMemoryBytes, Libraries::PrivateBytes(&pProcess->Libraries));
	return (pProcess->pDirectory && Libraries::Map(pProcess->pDirectory, &pProcess->Libraries)) ? PROCESS_EXITED : PROCESS_NO_MEMORY;
}

static void FreeMemory(PROCESS *pProcess)
{
	if(pProcess->pDirectory)
	{
		Paging_FreeSpace(pProcess->pDirectory);
	}
	MutexGuard Guard(&gStorageLock); //Another process can be looking for its libraries.
	FreeBinaryTables(&pProcess->Image);
	Libraries::Release(&pProcess->Libraries);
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
	PROCESS *pProcess = (PROCESS *)calloc(1, sizeof(PROCESS));
	if(!pProcess)
	{
		return PROCESS_NO_MEMORY;
	}
	pProcess->pParent = pParent;
	pProcess->uParentId = pCreator->uId;
	pProcess->bStarted = (pParent == NULL);
	pProcess->pConsole = pConsole;
	CopyText(pProcess->sPath, sPath, APPLICATION_MAX_PATH);
	CopyText(pProcess->sArguments, sArguments, APPLICATION_MAX_ARGUMENTS);
	Scheduler::Lock(&pCreator->Lock);
	strcpy(pProcess->sDirectory, pCreator->sDirectory);
	memcpy(pProcess->sEnvironment, pCreator->sEnvironment, ENV_MAX_SIZE);
	Scheduler::Unlock(&pCreator->Lock);
	pProcess->uHeapEnd = PROCESS_HEAP_ADDRESS;
	pProcess->uStackStart = PROCESS_LIMIT_ADDRESS - PROCESS_STACK_SIZE;

	const uint uResult = PrepareMemory(pProcess);
	if(uResult != PROCESS_EXITED)
	{
		Scheduler::Lock(&pCreator->Lock);
		strcpy(pCreator->sFailedLibrary, pProcess->Libraries.sFailed);
		Scheduler::Unlock(&pCreator->Lock);
		FreeMemory(pProcess);
		free(pProcess);
		return uResult;
	}

	pProcess->pThreads = Scheduler::CreateThread("Process", ProcessThread, pProcess, KERNEL_STACK_SIZE,
		pProcess, pProcess->pDirectory, false);
	pProcess->uLiveThreads = 1;
	if(!pProcess->pThreads)
	{
		FreeMemory(pProcess);
		free(pProcess);
		return PROCESS_NO_MEMORY;
	}
	pProcess->pInput = Pipes::Attach(uInputId);

	const uint uFlags = KLock_Acquire(&gProcessLock);
	pProcess->uId = gNextId++;
	pProcess->uDesktop = pCreator->uDesktop;	//Now, because the desktop can have closed while the files were read.
	pProcess->bKilled = pParent && pParent->bKilled; //Kill() did not see this one.
	pProcess->pNext = gProcesses;
	gProcesses = pProcess;
	pConsole->pForeground = pProcess; //It gets CTRL+C.
	KLock_Release(&gProcessLock, uFlags);

	Serial->Log("Starting %u: %s %s", pProcess->uId, pProcess->sPath, pProcess->sArguments);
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
	Desktops::CloseProcess(pProcess->uId);
	Consoles::StopGraphics(pConsole);
	pConsole->Text.SetColor(WHITE, BLACK);
	pConsole->Text.ShowCursor();
	SerialPort::CloseAll(pProcess->uId);
	{
		MutexGuard Guard(&gStorageLock);
		Files->CloseAllFiles(pProcess->uId);
	}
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
	free(pProcess);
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
		//The host of one that is text only tells it itself.
		const bool bTell = !pConsole->bTextOnly || uResult != PROCESS_EXITED;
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
	if(--pProcess->uWaiters == 0 && pProcess->bExited)
	{
		Scheduler::WakeAll(&pProcess->Exited); //Its parent may wait to free it.
		Scheduler::WakeAll(&gReapQueue);
	}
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
		Consoles::ShowHome(pCurrent); //It is in a window there.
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
			pProcess->uDesktop = 0; //It can not make windows any more.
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
		pInfo->uMemory = pProcess->Image.Header.uMemoryBytes + Libraries::PrivateBytes(&pProcess->Libraries)
			+ (PROCESS_LIMIT_ADDRESS - pProcess->uStackStart)
			+ (pProcess->uHeapEnd - PROCESS_HEAP_ADDRESS) + pProcess->uWindowBytes;
		CopyText(pInfo->sPath, pProcess->sPath, PROCESSINFO_PATH);
	}
	KLock_Release(&gProcessLock, uFlags);
	return uCount;
}

////

void GetProcessArguments(char *sOut, uint uMaxSize)
{
	if(uMaxSize > 0)
	{
		const char *sArguments = CurrentProcess()->sArguments;
		uint uLength = strlen(sArguments);
		if(uLength > uMaxSize - 1)
		{
			uLength = uMaxSize - 1;
		}
		memcpy(sOut, sArguments, uLength);
		sOut[uLength] = '\0';
	}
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

//The entry "NAME=value" of the name, or NULL. *pEnd is set to the empty entry at the end.
static char *FindEnv(const char *sName, uint uNameLength, char **pEnd)
{
	char *sFound = NULL;
	char *sEntry = CurrentProcess()->sEnvironment;
	while(*sEntry)
	{
		if(!sFound && strnicmp(sEntry, sName, uNameLength) == 0 && sEntry[uNameLength] == '=')
		{
			sFound = sEntry;
		}
		sEntry += strlen(sEntry) + 1;
	}
	*pEnd = sEntry;
	return sFound;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool GetProcessEnv(const char *sName, char *sOut, uint uMaxSize)
{
	MutexGuard Guard(&CurrentProcess()->Lock);
	char *sEnd;
	const uint uNameLength = EnvNameLength(sName);
	const char *sEntry = uNameLength ? FindEnv(sName, uNameLength, &sEnd) : NULL;
	if(!sEntry || uMaxSize == 0)
	{
		return false;
	}
	strncpy(sOut, sEntry + uNameLength + 1, uMaxSize - 1);
	sOut[uMaxSize - 1] = '\0';
	return true;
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

	MutexGuard Guard(&CurrentProcess()->Lock);
	char *sEnd;
	const uint uNameLength = EnvNameLength(sName);
	if(!uNameLength)
	{
		return false;
	}

	//Take the old one out, the rest moves up.
	char *sOld = FindEnv(sName, uNameLength, &sEnd);
	if(sOld)
	{
		const uint uOldSize = strlen(sOld) + 1;
		memmove(sOld, sOld + uOldSize, (sEnd + 1) - (sOld + uOldSize));
		sEnd -= uOldSize;
	}
	if(sValue[0] == '\0')
	{
		return true;
	}

	//The new one goes at the end, with an empty entry after it.
	const uint uSize = uNameLength + 1 + strlen(sValue) + 1;
	if(sEnd + uSize + 1 > CurrentProcess()->sEnvironment + ENV_MAX_SIZE)
	{
		return false;
	}
	for(uint uChar = 0; uChar < uNameLength; uChar++)
	{
		sEnd[uChar] = ToUpper(sName[uChar]);
	}
	sEnd[uNameLength] = '=';
	strcpy(sEnd + uNameLength + 1, sValue);
	sEnd[uSize] = '\0';
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool EnumProcessEnv(uint uIndex, char *sOut, uint uMaxSize)
{
	MutexGuard Guard(&CurrentProcess()->Lock);
	const char *sEntry = CurrentProcess()->sEnvironment;
	for(; *sEntry && uIndex > 0; uIndex--)
	{
		sEntry += strlen(sEntry) + 1;
	}
	if(!*sEntry || uMaxSize == 0)
	{
		return false;
	}
	strncpy(sOut, sEntry, uMaxSize - 1);
	sOut[uMaxSize - 1] = '\0';
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uintptr_t GrowProcessHeap(uint uPages)
{
	PROCESS *pProcess = CurrentProcess();
	MutexGuard Guard(&pProcess->Lock);
	return (pProcess == &gKernelProcess) ? 0 : Paging_GrowHeap(pProcess->pDirectory, &pProcess->uHeapEnd, uPages);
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
	MutexGuard Guard(&gStorageLock);
	if(strlen(sPath) >= APPLICATION_MAX_PATH || sPath[0] == '\0' || sPath[1] != ':' || sPath[2] != '\\'
		|| !Files->GetFileInfo(sPath, &Info) || !(Info.uAttributes & FILEATTRIB_DIRECTORY))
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
	const char *sLibrary = Libraries::Find(&CurrentProcess()->Libraries, r->rip, &uOffset);
	if(sLibrary)
	{
		printf("\tThat is in the library %s" LIBRARY_EXTENSION ", at 0x%X\n", sLibrary, uOffset);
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
	StartUserMode(pThread->uStartAddress, pThread->uStartStack, pThread->uStartArgument);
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
