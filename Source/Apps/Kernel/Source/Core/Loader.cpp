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

#if PROCESS_LIMIT_ADDRESS > BASE_MEMORY_ADDRESS
	#error "Applications must stay below the memory managed by MemoryManager."
#endif

#define MAX_LOG_PATH		128		//Longer paths are cut off in the log.
#define KERNEL_STACK_SIZE	32768	//For the system calls and interrupts of a process.
#define REAPER_STACK_SIZE	16384

static PROCESS gKernelProcess;		//Id 0, no directory, no variables, console 0. Owns the threads of the kernel.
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

//Opens an application and reads its header. Only leaves the file open if it returns PROCESS_EXITED.
static uint OpenApplication(const char *sPath, uint *uHandle, APPLICATIONHEADER *pHeader)
{
	MutexGuard Guard(&gStorageLock);
	SYSFILEINFO Info;
	if(!Files->GetFileInfo(sPath, &Info) || !(*uHandle = Files->OpenFile(sPath, FILE_READ)))
	{
		return PROCESS_FILE_ERROR;
	}

	uint uResult = PROCESS_EXITED;
	uint uBytes = Files->ReadFile(*uHandle, pHeader, sizeof(APPLICATIONHEADER));

	if(uBytes == FILE_ERROR)
	{
		uResult = PROCESS_FILE_ERROR;
	}
	else if(uBytes < sizeof(APPLICATIONHEADER) || pHeader->uMagic != APPLICATION_MAGIC)
	{
		uResult = PROCESS_INVALID;
	}
	else if(pHeader->uVersion != SYSCALL_VERSION) //The rest of the header can be different then.
	{
		uResult = PROCESS_WRONG_VERSION;
	}
	else if(pHeader->uLoadAddress != PROCESS_LOAD_ADDRESS
		|| pHeader->uBSSAddress < PROCESS_LOAD_ADDRESS
		|| pHeader->uEndAddress < pHeader->uBSSAddress
		|| pHeader->uEndAddress > PROCESS_LIMIT_ADDRESS - PROCESS_STACK_SIZE
		|| pHeader->uBSSAddress - PROCESS_LOAD_ADDRESS > Info.uSize
		|| pHeader->uEntryAddress < PROCESS_LOAD_ADDRESS
		|| pHeader->uEntryAddress >= pHeader->uBSSAddress)
	{
		uResult = PROCESS_INVALID;
	}

	if(uResult != PROCESS_EXITED)
	{
		Files->CloseFile(*uHandle);
	}
	return uResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint CheckApplication(const char *sPath)
{
	uint uHandle;
	APPLICATIONHEADER Header;

	uint uResult = OpenApplication(sPath, &uHandle, &Header);
	if(uResult == PROCESS_EXITED)
	{
		MutexGuard Guard(&gStorageLock);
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
	APPLICATIONHEADER Header;
	uint uResult = OpenApplication(pProcess->sPath, &uHandle, &Header);
	if(uResult == PROCESS_EXITED)
	{
		//The file could have changed since CreateProcess() looked at it.
		MutexGuard Guard(&gStorageLock);
		const uint uBytes = Header.uBSSAddress - PROCESS_LOAD_ADDRESS;
		const bool bLoaded = Header.uEndAddress == pProcess->uImageEndAddress && Files->SeekFile(uHandle, 0)
			&& Files->ReadFile(uHandle, (void *)PROCESS_LOAD_ADDRESS, uBytes) == uBytes;
		Files->CloseFile(uHandle);
		uResult = bLoaded ? PROCESS_EXITED : PROCESS_FILE_ERROR;
	}

	if(uResult != PROCESS_EXITED)
	{
		pProcess->bEnding = true;
		pProcess->uResult = uResult;
		ExitProcessThread(0);
	}

	StartUserMode(Header.uEntryAddress, PROCESS_LIMIT_ADDRESS, 0);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void InterruptProcess(PROCESS *pProcess)
{
	if(pProcess)
	{
		for(THREAD *pThread = pProcess->pThreads; pThread; pThread = pThread->pNextInProcess)
		{
			Scheduler::Interrupt(pThread);
		}
	}
}

static bool AllThreadsDead(const PROCESS *pProcess)
{
	for(const THREAD *pThread = pProcess->pThreads; pThread; pThread = pThread->pNextInProcess)
	{
		if(pThread->uState != THREAD_DEAD)
		{
			return false;
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Marks it and the processes that it runs. Each thread ends on its way back to the process, or when its wait is
//	interrupted.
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
	Scheduler::Abandon(&gStorageLock); //A process can crash in a system call, see RequireBuffer() in SysCall.cpp.
	Scheduler::Current()->iExitCode = iExitCode;
	Scheduler::WakeAll(&pProcess->ThreadEnded);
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
	Scheduler::ExitThread();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Terminates the process of the current thread: this thread now, the others soon. The first reason counts.
static void EndProcess(uint uResult, int iExitCode)
{
	PROCESS *pProcess = CurrentProcess();
	if(pProcess != &gKernelProcess)
	{
		if(!pProcess->bEnding)
		{
			pProcess->bEnding = true;
			pProcess->uResult = uResult;
			pProcess->iExitCode = iExitCode;
		}
		Kill(pProcess);
	}
	ExitProcessThread(iExitCode);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void EndIfKilled(void)
{
	PROCESS *pProcess = CurrentProcess();
	if(pProcess->bKilled && pProcess != &gKernelProcess)
	{
		Scheduler::MoveToFirstCpu();
		EndProcess(PROCESS_KILLED, -1);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

PROCESS *FindProcess(uint uId)
{
	PROCESS *pProcess = gProcesses;
	while(pProcess && pProcess->uId != uId)
	{
		pProcess = pProcess->pNext;
	}
	return pProcess;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Makes a process with its thread, which starts to run. pParent is NULL for a started process.
static uint CreateProcess(const char *sPath, const char *sArguments, PROCESS *pParent, VCONSOLE *pConsole,
	PROCESS **ppOut)
{
	uint uHandle;
	APPLICATIONHEADER Header;
	uint uResult = OpenApplication(sPath, &uHandle, &Header);
	if(uResult != PROCESS_EXITED)
	{
		return uResult;
	}
	{
		MutexGuard Guard(&gStorageLock);
		Files->CloseFile(uHandle); //The new thread opens it again, so that the file belongs to its process.
	}

	//Both texts belong to the process that asked, copy them while its address space is in use.
	PROCESS *pCreator = CurrentProcess();
	PROCESS *pProcess = (PROCESS *)calloc(1, sizeof(PROCESS));
	if(!pProcess)
	{
		return PROCESS_NO_MEMORY;
	}
	pProcess->pParent = pParent;
	pProcess->uParentId = pCreator->uId;
	pProcess->bStarted = (pParent == NULL);
	pProcess->uConsole = pConsole->uIndex;
	pProcess->uDesktop = pCreator->uDesktop;
	CopyText(pProcess->sPath, sPath, APPLICATION_MAX_PATH);
	CopyText(pProcess->sArguments, sArguments, APPLICATION_MAX_ARGUMENTS);
	strcpy(pProcess->sDirectory, pCreator->sDirectory);
	memcpy(pProcess->sEnvironment, pCreator->sEnvironment, ENV_MAX_SIZE);
	pProcess->uHeapEnd = PROCESS_HEAP_ADDRESS;
	pProcess->uEntryAddress = Header.uEntryAddress;
	pProcess->uImageEndAddress = Header.uEndAddress;

	pProcess->pDirectory = Paging_CreateSpace(Header.uEndAddress);
	if(!pProcess->pDirectory)
	{
		free(pProcess);
		return PROCESS_NO_MEMORY;
	}

	//The thread starts at the next switch, so the process is complete before it runs.
	pProcess->pThreads = Scheduler::CreateThread("Process", ProcessThread, pProcess, KERNEL_STACK_SIZE,
		pProcess, pProcess->pDirectory);
	pProcess->uLiveThreads = 1;
	if(!pProcess->pThreads)
	{
		Paging_FreeSpace(pProcess->pDirectory);
		free(pProcess);
		return PROCESS_NO_MEMORY;
	}
	pProcess->uId = gNextId++;
	pProcess->pNext = gProcesses;
	gProcesses = pProcess;

	Serial->Log("Starting %u: %s %s", pProcess->uId, pProcess->sPath, pProcess->sArguments);
	*ppOut = pProcess;
	return PROCESS_EXITED;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//After its thread ended: closes what the process left open and frees all of its memory.
static void FreeProcess(PROCESS *pProcess)
{
	if(!AllThreadsDead(pProcess))
	{
		BSOD("A process was freed while it could still run.");
	}

	//The process can leave all of these in any state.
	VCONSOLE *pConsole = Consoles::Get(pProcess->uConsole);
	Consoles::CloseHost(pProcess->uId);
	Pipes::CloseReader(pProcess->uId);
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
	Paging_FreeSpace(pProcess->pDirectory);

	for(PROCESS **ppLink = &gProcesses; *ppLink; ppLink = &(*ppLink)->pNext)
	{
		if(*ppLink == pProcess)
		{
			*ppLink = pProcess->pNext;
			break;
		}
	}

	const char *sHow = (pProcess->uResult == PROCESS_CRASHED) ? "crashed" : (pProcess->uResult == PROCESS_KILLED) ? "been killed" : "exited";
	Serial->Log("%u: %s has %s", pProcess->uId, pProcess->sPath, sHow);
	free(pProcess);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint RunApplication(const char *sPath, const char *sArguments, int *pExitCode)
{
	PROCESS *pParent = CurrentProcess();
	VCONSOLE *pConsole = Consoles::Current();
	PROCESS *pProcess;
	uint uResult = CreateProcess(sPath, sArguments, pParent, pConsole, &pProcess);
	if(uResult != PROCESS_EXITED)
	{
		return uResult;
	}
	Consoles::StopGraphics(pConsole); //Every process starts in text mode.

	//It gets CTRL+C while it runs, then the parent again. A process that is killed kills the ones it runs too, so the
	//	parent does not need to be woken for that.
	PROCESS *pParentForeground = pConsole->pForeground;
	pConsole->pForeground = pProcess;
	uint uSeen = pProcess->Exited.uGeneration;
	while(!pProcess->bExited || pProcess->uWaiters > 0)
	{
		(void)Scheduler::Wait(&pProcess->Exited, uSeen, WAIT_FOREVER, false);
		uSeen = pProcess->Exited.uGeneration;
	}
	pConsole->pForeground = pParentForeground;

	uResult = pProcess->uResult;
	if(pExitCode)
	{
		*pExitCode = pProcess->iExitCode;
	}
	FreeProcess(pProcess);
	return uResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint StartApplication(const char *sPath, const char *sArguments, uint *pId, bool bHosted, const SYSCONSOLESTART *pOptions, PIPE *pPipe)
{
	VCONSOLE *pConsole = Consoles::Allocate();
	if(!pConsole)
	{
		return PROCESS_NO_MEMORY;
	}

	PROCESS *pProcess;
	const uint uResult = CreateProcess(sPath, sArguments, NULL, pConsole, &pProcess);
	if(uResult != PROCESS_EXITED)
	{
		Consoles::Release(pConsole, false);
		return uResult;
	}
	pConsole->pForeground = pProcess;
	pConsole->uProcessId = pProcess->uId;
	pConsole->pPipe = pPipe;
	if(bHosted)
	{
		Consoles::StartHosting(pConsole, pOptions); //The process did not run yet.
	}
	*pId = pProcess->uId;
	return PROCESS_EXITED;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Frees the started processes that exited, and gives their consoles back.
static void ReaperThread(void *pArgument)
{
	for(;;)
	{
		uint uSeen = gReapQueue.uGeneration;
		PROCESS *pProcess = gProcesses;
		while(pProcess && !(pProcess->bStarted && pProcess->bExited && pProcess->uWaiters == 0
			&& AllThreadsDead(pProcess)))
		{
			pProcess = pProcess->pNext;
		}
		if(!pProcess)
		{
			(void)Scheduler::Wait(&gReapQueue, uSeen, WAIT_FOREVER, false);
			continue;
		}

		VCONSOLE *pConsole = Consoles::Get(pProcess->uConsole);
		char sText[PROCESSINFO_PATH + 96];
		snprintf(sText, sizeof(sText), "\n\n%s has %s.%s\n", pProcess->sPath,
			(pProcess->uResult == PROCESS_CRASHED) ? "crashed" : (pProcess->uResult == PROCESS_KILLED) ? "been killed" : "exited",
			pConsole->bHosted ? "" : " Alt+F1 goes back to the shell.");
		//Nothing is kept of a process that exited, except while its host displays the last text.
		const bool bKeep = pConsole->uHostId && pProcess->uResult != PROCESS_KILLED;
		const uint uResult = pProcess->uResult;
		const int iExitCode = pProcess->iExitCode;
		FreeProcess(pProcess);
		if(pConsole->pPipe)
		{
			Pipes::WriterEnded(pConsole->pPipe, uResult, iExitCode);
			pConsole->pPipe = NULL;
		}
		//The host of one that is text only tells it itself.
		const bool bTell = !pConsole->bTextOnly || uResult != PROCESS_EXITED;
		if(bTell && (bKeep || pConsole == Consoles::Front()))
		{
			pConsole->Text.PutS(sText);
		}
		pConsole->uResult = uResult;
		pConsole->iExitCode = iExitCode;
		Consoles::TellHost(pConsole->uIndex); //Nothing for a console without a host.
		Consoles::Release(pConsole, bKeep);
	}
}

bool StartReaper(void)
{
	return Scheduler::CreateThread("Reaper", ReaperThread, NULL, REAPER_STACK_SIZE) != NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint WaitProcess(uint uId, uint uTimeout, int *pExitCode)
{
	PROCESS *pProcess = FindProcess(uId);
	if(!pProcess || pProcess == CurrentProcess())
	{
		return PROCESS_NOT_FOUND;
	}

	pProcess->uWaiters++;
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

	const uint uResult = pProcess->bExited ? pProcess->uResult : PROCESS_RUNNING;
	*pExitCode = pProcess->iExitCode;
	if(--pProcess->uWaiters == 0 && pProcess->bExited)
	{
		Scheduler::WakeAll(&pProcess->Exited); //Its parent may wait to free it.
		Scheduler::WakeAll(&gReapQueue);
	}
	return uResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


bool ShowProcess(uint uId)
{
	PROCESS *pProcess = FindProcess(uId);
	VCONSOLE *pCurrent = pProcess ? Consoles::Get(pProcess->uConsole) : NULL;
	if(pCurrent && pCurrent->bHosted && !pCurrent->uGraphicsWidth)
	{
		Consoles::ShowHome(pCurrent); //It is in a window there.
		return true;
	}
	if(pCurrent)
	{
		Consoles::RequestSwitch(pProcess->uConsole); //A process that another one runs is on the console of that one.
		return true;
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A hosted process that exited leaves its console to its host, killing it frees that.
bool KillProcess(uint uId)
{
	PROCESS *pProcess = FindProcess(uId);
	if(!pProcess || pProcess->bExited)
	{
		VCONSOLE *pConsole = Consoles::FindHosted(uId);
		if(!pConsole)
		{
			return false;
		}
		pConsole->uHostId = 0; //If the reaper did not free the process yet, it frees the console too.
		Consoles::Dismiss(pConsole);
		return true;
	}
	Kill(pProcess);
	return true;
}

//The first shell. The kernel would start it again.
static bool IsFirstShell(const PROCESS *pProcess)
{
	return !pProcess->bStarted && (!pProcess->pParent || pProcess->pParent == &gKernelProcess);
}

void KillAllProcesses(void)
{
	for(PROCESS *pProcess = gProcesses; pProcess; pProcess = pProcess->pNext)
	{
		if(!IsFirstShell(pProcess))
		{
			Kill(pProcess);
		}
	}
}

bool AreProcessesRunning(void)
{
	for(const PROCESS *pProcess = gProcesses; pProcess; pProcess = pProcess->pNext)
	{
		if(!IsFirstShell(pProcess) && !pProcess->bExited)
		{
			return true;
		}
	}
	return false;
}

void KillDesktopProcesses(uint uDesktop)
{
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
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint ListProcesses(PROCESSINFO *pOut, uint uMaxCount)
{
	uint uCount = 0;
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
		pInfo->uThreads = 0;
		for(const THREAD *pThread = pProcess->pThreads; pThread; pThread = pThread->pNextInProcess)
		{
			pInfo->uCpuTime += pThread->uCpuTime;
			if(pThread->uState == THREAD_RUNNING) //Maybe on another CPU right now.
			{
				pInfo->uCpuTime += GetTickCount() - pThread->uRunStart;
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
		pInfo->uMemory = (pProcess->uImageEndAddress - PROCESS_LOAD_ADDRESS) + PROCESS_STACK_SIZE
			+ (pProcess->uHeapEnd - PROCESS_HEAP_ADDRESS) + pProcess->uWindowBytes;
		CopyText(pInfo->sPath, pProcess->sPath, PROCESSINFO_PATH);
	}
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

bool SetProcessEnv(const char *sName, const char *sValue)
{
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
	return (pProcess == &gKernelProcess) ? 0 : Paging_GrowHeap(pProcess->pDirectory, &pProcess->uHeapEnd, uPages);
}

bool IsProcessRange(uintptr_t uAddress, uintptr_t uBytes)
{
	PROCESS *pProcess = CurrentProcess();
	return pProcess != &gKernelProcess && Paging_IsProcessRange(pProcess->pDirectory, uAddress, uBytes);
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

void GetProcessDirectory(char *sOut, uint uMaxSize)
{
	if(uMaxSize > 0)
	{
		strncpy(sOut, CurrentProcess()->sDirectory, uMaxSize - 1);
		sOut[uMaxSize - 1] = '\0';
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SetProcessDirectory(const char *sPath)
{
	SYSFILEINFO Info;
	if(strlen(sPath) >= APPLICATION_MAX_PATH || sPath[0] == '\0' || sPath[1] != ':' || sPath[2] != '\\'
		|| !Files->GetFileInfo(sPath, &Info) || !(Info.uAttributes & FILEATTRIB_DIRECTORY))
	{
		return false;
	}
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
	SerialPort::CloseAll(CurrentProcessId()); //The reason belongs in the log.
	Graphics->Stop();
	Console->SetColor(RED, BLACK);
	printf("\n\nThe process has been terminated: %s\n", sReason);
	Console->SetColor(WHITE, BLACK);
	if(r->int_no == INT_PAGE_FAULT)
	{
		printf("\tTried to %s memory at 0x%p\n", (r->err_code & 2) ? "write" : "read", (void *)uFaultAddress);
	}
	printf("\tAddress: 0x%p, Error code: 0x%X, Stack: 0x%p\n", (void *)r->rip, (uint)r->err_code, (void *)r->rsp);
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
		|| uEntryAddress < PROCESS_LOAD_ADDRESS || uEntryAddress >= pProcess->uImageEndAddress
		|| uStackAddress % sizeof(uintptr_t) != 0 || !IsProcessRange(uStackAddress - sizeof(uintptr_t), sizeof(uintptr_t)))
	{
		return false;
	}
	//It only starts at the next switch of this CPU, which is after these are set.
	THREAD *pThread = Scheduler::CreateThread("Thread", ProcessThreadStart, NULL, KERNEL_STACK_SIZE, pProcess,
		pProcess->pDirectory);
	if(!pThread)
	{
		return false;
	}
	pThread->uStartAddress = uEntryAddress;
	pThread->uStartStack = uStackAddress;
	pThread->uStartArgument = uArgument;
	pThread->pNextInProcess = pProcess->pThreads;
	pProcess->pThreads = pThread;
	pProcess->uLiveThreads++;
	*pId = pThread->uId;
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
		THREAD **ppLink = &pProcess->pThreads;
		while(*ppLink && (*ppLink)->uId != uId)
		{
			ppLink = &(*ppLink)->pNextInProcess;
		}
		THREAD *pThread = *ppLink;
		if(!pThread || pThread == Scheduler::Current())
		{
			return PROCESS_NOT_FOUND;
		}
		if(pThread->uState == THREAD_DEAD)
		{
			*pExitCode = pThread->iExitCode;
			*ppLink = pThread->pNextInProcess;
			Scheduler::FreeThread(pThread);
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
//Only the first CPU runs this, without a switch between reading the value and waiting, and SYS_THREAD_WAKE also runs
//	there. So a wake after the process changed the value can not come in between and be missed.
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
