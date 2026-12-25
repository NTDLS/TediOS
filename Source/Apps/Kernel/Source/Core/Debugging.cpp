////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DEBUGGING_CPP_
#define _DEBUGGING_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See Debugging.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/String.H"

#include "Debugging.h"
#include "ISR.H"
#include "MemoryManager.h"
#include "Paging.H"
#include "Scheduler.h"
#include "System.h"

#include "../Drivers/Timer.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_SESSIONS		16
#define MAX_PARENTS			16			//From the process to the debugger that waits for it.
#define MAX_SETTLE_TIME		200			//Milliseconds that the threads on other CPUs have to stop.
#define FLAG_TRAP			0x100u		//An exception after the next instruction.
#define FLAGS_CHANGEABLE	0xCD5u		//By a debugger: the results of calculations, and the direction.
#define FXSAVE_XMM			160			//Where the registers XMM0 to XMM15 are.

//A process that is debugged, or that a debugger waits for. These stay in memory: a thread can look at one that is not used any more.
typedef struct _tag_Debug_Session {
	uint uId;							//0 for a free one.
	uint uOwner;						//The process that debugs.
	char sPath[APPLICATION_MAX_PATH];
	bool bStarted;						//There was a process.
	PROCESS *pProcess;					//NULL before it starts, and after it ended.
	bool bStopped;						//Its threads can not go back to it.
	uint uOnlyThread;					//But this one can.
	bool bEvent;						//The debugger did not get Event yet.
	DEBUGEVENT Event;
	uint uStepThread;					//It goes on with one instruction at a time while it is from uStepFrom to before uStepTo.
	uintptr_t uStepFrom;
	uintptr_t uStepTo;
	uintptr_t uStepLast;				//The last instruction that it executed.
	WAITQUEUE Changed;					//The debugger waits here.
} DEBUGSESSION;

static DEBUGSESSION gSessions[MAX_SESSIONS];
static uint gNextSession = 1;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//With gProcessLock:

static DEBUGSESSION *FindSession(const PROCESS *pProcess)
{
	for(uint uSession = 0; uSession < MAX_SESSIONS; uSession++)
	{
		if(gSessions[uSession].uId && gSessions[uSession].pProcess == pProcess)
		{
			return &gSessions[uSession];
		}
	}
	return NULL;
}

//One of the current process.
static DEBUGSESSION *FindOwn(uint uId)
{
	for(uint uSession = 0; uSession < MAX_SESSIONS; uSession++)
	{
		if(uId && gSessions[uSession].uId == uId && gSessions[uSession].uOwner == CurrentProcessId())
		{
			return &gSessions[uSession];
		}
	}
	return NULL;
}

static bool IsStopped(const DEBUGSESSION *pSession)
{
	return pSession && pSession->pProcess && pSession->bStopped && !pSession->uOnlyThread;
}

static THREAD *FindThread(PROCESS *pProcess, uint uId)
{
	THREAD *pThread = pProcess->pThreads;
	while(pThread && (pThread->uId != uId || pThread->bEnded))
	{
		pThread = pThread->pNextInProcess;
	}
	return pThread;
}

//The registers that the thread has in the process. NULL if it never was there.
static struct regs *RegistersOf(THREAD *pThread)
{
	return pThread->pStartRegisters ? pThread->pStartRegisters : pThread->bInProcess ? (struct regs *)(pThread->uStackTop - sizeof(struct regs)) : NULL;
}

//The debugger has it no more: the process goes on, or ends.
static void Release(DEBUGSESSION *pSession, bool bKill)
{
	PROCESS *pProcess = pSession->pProcess;
	pSession->uId = 0;
	pSession->pProcess = NULL;
	if(pProcess)
	{
		pProcess->bDebugged = false;
		if(bKill)
		{
			Kill(pProcess);
		}
		Scheduler::WakeAll(&pProcess->Resumed);
	}
	Scheduler::WakeAll(&pSession->Changed);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Debugging::ProcessCreated(PROCESS *pProcess)
{
	for(uint uSession = 0; uSession < MAX_SESSIONS; uSession++)
	{
		DEBUGSESSION *pSession = &gSessions[uSession];
		if(!pSession->uId || pSession->bStarted || strcmpi(pSession->sPath, pProcess->sPath) != 0)
		{
			continue;
		}
		uint uParent = pProcess->uParentId;
		for(uint uLevel = 0; uLevel < MAX_PARENTS && uParent && uParent != pSession->uOwner; uLevel++)
		{
			const PROCESS *pParent = FindProcess(uParent);
			uParent = pParent ? pParent->uParentId : 0;
		}
		if(uParent == pSession->uOwner)
		{
			pSession->bStarted = true;
			pSession->pProcess = pProcess;
			pProcess->bDebugged = true;
			return;
		}
	}
}

void Debugging::ProcessEnded(PROCESS *pProcess)
{
	DEBUGSESSION *pSession = pProcess->bDebugged ? FindSession(pProcess) : NULL;
	if(pSession)
	{
		pProcess->bDebugged = false;
		pSession->pProcess = NULL;
		pSession->bStopped = false;
		memset(&pSession->Event, 0, sizeof(pSession->Event));
		pSession->Event.uType = DEBUGEVENT_EXITED;
		pSession->Event.uResult = pProcess->uResult;
		pSession->Event.iExitCode = pProcess->iExitCode;
		pSession->bEvent = true;
		Scheduler::WakeAll(&pSession->Changed);
	}
}

void Debugging::CloseProcess(uint uId)
{
	const uint uFlags = KLock_Acquire(&gProcessLock);
	for(uint uSession = 0; uSession < MAX_SESSIONS; uSession++)
	{
		if(gSessions[uSession].uId && gSessions[uSession].uOwner == uId)
		{
			Release(&gSessions[uSession], true);
		}
	}
	KLock_Release(&gProcessLock, uFlags);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The threads of the process.

//Waits until the current thread may go back to its process.
static void WaitUntilResumed(void)
{
	PROCESS *pProcess = CurrentProcess();
	for(;;)
	{
		const uint uSeen = pProcess->Resumed.uGeneration;
		const uint uFlags = KLock_Acquire(&gProcessLock);
		const DEBUGSESSION *pSession = pProcess->bDebugged ? FindSession(pProcess) : NULL;
		const bool bWait = pSession && pSession->bStopped && pSession->uOnlyThread != Scheduler::Current()->uId && !pProcess->bKilled;
		KLock_Release(&gProcessLock, uFlags);
		if(!bWait)
		{
			break;
		}
		(void)Scheduler::Wait(&pProcess->Resumed, uSeen, WAIT_FOREVER, false);	//Kill() wakes it too.
	}
	EndIfKilled();
}

//Stops the process, and returns when the debugger lets it go on. When something else has stopped it already, a breakpoint (r is not NULL) is executed again
//	later, and everything else waits for its turn.
static void Report(const DEBUGEVENT *pEvent, struct regs *r)
{
	PROCESS *pProcess = CurrentProcess();
	const uint uThread = Scheduler::Current()->uId;
	bool bReported = false;
	while(!bReported)
	{
		const uint uSeen = pProcess->Resumed.uGeneration;
		const uint uFlags = KLock_Acquire(&gProcessLock);
		DEBUGSESSION *pSession = pProcess->bDebugged ? FindSession(pProcess) : NULL;
		const bool bGone = !pSession || pProcess->bKilled;
		if(!bGone && (!pSession->bStopped || pSession->uOnlyThread == uThread))
		{
			pSession->bStopped = true;
			pSession->uOnlyThread = 0;
			pSession->uStepThread = 0;
			pSession->Event = *pEvent;
			pSession->Event.uThread = uThread;
			pSession->bEvent = true;
			Scheduler::WakeAll(&pSession->Changed);
			bReported = true;
		}
		KLock_Release(&gProcessLock, uFlags);
		if(bGone)
		{
			break;
		}
		if(!bReported && r)
		{
			r->rip--;
			break;
		}
		if(!bReported)
		{
			(void)Scheduler::Wait(&pProcess->Resumed, uSeen, WAIT_FOREVER, false);
		}
	}
	WaitUntilResumed();
}

void Debugging::BeforeReturn(void)
{
	if(CurrentProcess()->bDebugged)
	{
		StartInterrupts();
		WaitUntilResumed();
		StopInterrupts();
	}
}

uintptr_t Debugging::ThreadStarts(uintptr_t uEntry, uintptr_t uStack, uintptr_t uArgument, bool bFirst)
{
	THREAD *pThread = Scheduler::Current();
	uintptr_t uStartFlags = 0;
	if(CurrentProcess()->bDebugged)
	{
		struct regs Start;
		memset(&Start, 0, sizeof(Start));
		Start.rip = uEntry;
		Start.rsp = uStack;
		Start.rdi = uArgument;
		pThread->pStartRegisters = &Start;
		StartInterrupts();
		if(bFirst)
		{
			DEBUGEVENT Event;
			memset(&Event, 0, sizeof(Event));
			Event.uType = DEBUGEVENT_STARTED;
			Event.uAddress = uEntry;
			Report(&Event, NULL);
		}
		else{
			WaitUntilResumed();
		}
		const uint uFlags = KLock_Acquire(&gProcessLock);
		pThread->pStartRegisters = NULL;
		uStartFlags = Start.rflags & FLAG_TRAP;		//Its first instruction is a step.
		KLock_Release(&gProcessLock, uFlags);
	}
	pThread->bInProcess = true;
	return uStartFlags;
}

//The next instruction of a step. Returns true if that is all: it is still in the range, or it is not a step any more.
static bool ContinueStep(struct regs *r, DEBUGEVENT *pEvent)
{
	bool bMore = true;
	const uint uFlags = KLock_Acquire(&gProcessLock);
	DEBUGSESSION *pSession = FindSession(CurrentProcess());
	r->rflags &= ~(uintptr_t)FLAG_TRAP;
	if(pSession && pSession->uStepThread == Scheduler::Current()->uId)
	{
		pEvent->uAddress = r->rip;
		pEvent->uPrevious = pSession->uStepLast;
		pSession->uStepLast = r->rip;
		bMore = r->rip >= pSession->uStepFrom && r->rip < pSession->uStepTo;
		r->rflags |= bMore ? FLAG_TRAP : 0;
	}
	KLock_Release(&gProcessLock, uFlags);
	return bMore;
}

bool Debugging::HandleTrap(struct regs *r)
{
	DEBUGEVENT Event;
	memset(&Event, 0, sizeof(Event));
	if(r->int_no == INT_DEBUG)
	{
		if(ContinueStep(r, &Event))
		{
			//The interrupts of the timer come while the kernel handles the exception, and not in the process: so this is its only chance to give way, or to end.
			Scheduler::ReturnToProcess();
			WaitUntilResumed();
			return true;
		}
		Event.uType = DEBUGEVENT_STEP;
		Report(&Event, NULL);
		return true;
	}
	if(r->int_no != INT_BREAKPOINT || !CurrentProcess()->bDebugged)
	{
		return false;
	}
	Event.uType = DEBUGEVENT_BREAKPOINT;
	Event.uAddress = r->rip - 1;
	Report(&Event, r);
	return true;
}

void Debugging::BeforeCrash(const char *sReason, const struct regs *r, uintptr_t uFaultAddress)
{
	if(!CurrentProcess()->bDebugged)
	{
		return;
	}
	DEBUGEVENT Event;
	memset(&Event, 0, sizeof(Event));
	Event.uType = DEBUGEVENT_CRASH;
	Event.uAddress = RegistersOf(Scheduler::Current())->rip;	//r is of the kernel if it was in a system call.
	Event.bMemory = r->int_no == INT_PAGE_FAULT;
	Event.bWrite = Event.bMemory && (r->err_code & 2);
	Event.uMemory = uFaultAddress;
	strncpy(Event.sReason, sReason, sizeof(Event.sReason) - 1);
	Report(&Event, NULL);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The debugger.

uint Debugging::Expect(const char *sPath)
{
	char sCopy[APPLICATION_MAX_PATH];
	strncpy(sCopy, sPath, sizeof(sCopy) - 1);
	sCopy[sizeof(sCopy) - 1] = '\0';
	uint uId = 0;
	const uint uFlags = KLock_Acquire(&gProcessLock);
	for(uint uSession = 0; uSession < MAX_SESSIONS && !uId; uSession++)
	{
		DEBUGSESSION *pSession = &gSessions[uSession];
		if(!pSession->uId)
		{
			const WAITQUEUE Changed = pSession->Changed; //Somebody can still be on the way out of it.
			memset(pSession, 0, sizeof(*pSession));
			pSession->Changed = Changed;
			strcpy(pSession->sPath, sCopy);
			pSession->uOwner = CurrentProcessId();
			uId = gNextSession++;
			pSession->uId = uId;
		}
	}
	KLock_Release(&gProcessLock, uFlags);
	return uId;
}

//A thread that runs in the process, on another CPU. It stops with the next interrupt.
static bool IsAnyRunning(const PROCESS *pProcess)
{
	for(const THREAD *pThread = pProcess->pThreads; pThread; pThread = pThread->pNextInProcess)
	{
		if(pThread->uState == THREAD_RUNNING && pThread->uSysCall == NO_SYSCALL && !pThread->bEnded)
		{
			return true;
		}
	}
	return false;
}

bool Debugging::Wait(uint uId, uint uTimeout, DEBUGEVENT *pOut)
{
	const uint uStart = GetTickCount();
	uint uSettled = uStart;
	bool bSeen = false;
	for(;;)
	{
		uint uFlags = KLock_Acquire(&gProcessLock);
		DEBUGSESSION *pSession = FindOwn(uId);
		const bool bEvent = pSession && pSession->bEvent;
		uSettled = bSeen ? uSettled : GetTickCount();
		bSeen = bSeen || bEvent;
		const bool bSettled = bEvent && (!pSession->pProcess || !IsAnyRunning(pSession->pProcess) || GetTickCount() - uSettled > MAX_SETTLE_TIME);
		const uint uSeen = pSession ? pSession->Changed.uGeneration : 0;
		if(bSettled)
		{
			*pOut = pSession->Event;
			pSession->bEvent = false;
		}
		KLock_Release(&gProcessLock, uFlags);
		if(bSettled || !pSession)
		{
			return bSettled;
		}
		if(bEvent)
		{
			(void)Scheduler::Sleep(1, false);
			continue;
		}
		const uint uPassed = GetTickCount() - uStart;
		if((uTimeout != WAIT_FOREVER && uPassed >= uTimeout)
			|| Scheduler::Wait(&pSession->Changed, uSeen, (uTimeout == WAIT_FOREVER) ? WAIT_FOREVER : uTimeout - uPassed, true) == WAKE_KILLED)
		{
			return false;
		}
	}
}

bool Debugging::Continue(uint uId, const DEBUGCONTINUE *pIn)
{
	const uint uFlags = KLock_Acquire(&gProcessLock);
	DEBUGSESSION *pSession = FindOwn(uId);
	bool bOK = IsStopped(pSession);
	if(bOK && (pIn->uFlags & (DEBUGCONTINUE_STEP | DEBUGCONTINUE_ONLY)))
	{
		THREAD *pThread = FindThread(pSession->pProcess, pIn->uThread);
		struct regs *r = pThread ? RegistersOf(pThread) : NULL;
		bOK = r != NULL;
		if(bOK && (pIn->uFlags & DEBUGCONTINUE_STEP))
		{
			r->rflags |= FLAG_TRAP;
			pSession->uStepThread = pIn->uThread;
			pSession->uStepFrom = pIn->uFrom;
			pSession->uStepTo = pIn->uTo;
			pSession->uStepLast = r->rip;
		}
	}
	if(bOK)
	{
		if(!(pIn->uFlags & DEBUGCONTINUE_STEP))
		{
			pSession->uStepThread = 0;
		}
		pSession->uOnlyThread = (pIn->uFlags & DEBUGCONTINUE_ONLY) ? pIn->uThread : 0;
		pSession->bStopped = pSession->uOnlyThread != 0;
		pSession->bEvent = false;
		Scheduler::WakeAll(&pSession->pProcess->Resumed);
	}
	KLock_Release(&gProcessLock, uFlags);
	return bOK;
}

bool Debugging::Break(uint uId)
{
	const uint uFlags = KLock_Acquire(&gProcessLock);
	DEBUGSESSION *pSession = FindOwn(uId);
	const bool bOK = pSession && pSession->pProcess && !IsStopped(pSession);
	if(bOK)
	{
		const THREAD *pFirst = pSession->pProcess->pThreads;
		while(pFirst && pFirst->pNextInProcess)
		{
			pFirst = pFirst->pNextInProcess;
		}
		pSession->bStopped = true;
		pSession->uOnlyThread = 0;
		memset(&pSession->Event, 0, sizeof(pSession->Event));
		pSession->Event.uType = DEBUGEVENT_BREAK;
		pSession->Event.uThread = pFirst ? pFirst->uId : 0;
		pSession->bEvent = true;
		Scheduler::WakeAll(&pSession->Changed);
	}
	KLock_Release(&gProcessLock, uFlags);
	return bOK;
}

void Debugging::End(uint uId, bool bKill)
{
	const uint uFlags = KLock_Acquire(&gProcessLock);
	DEBUGSESSION *pSession = FindOwn(uId);
	if(pSession)
	{
		Release(pSession, bKill);
	}
	KLock_Release(&gProcessLock, uFlags);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Memory and registers, while it is stopped.

//The process, which is not freed until ReleaseProcess(). NULL if it is not stopped.
static PROCESS *Hold(uint uId)
{
	const uint uFlags = KLock_Acquire(&gProcessLock);
	DEBUGSESSION *pSession = FindOwn(uId);
	PROCESS *pProcess = IsStopped(pSession) ? pSession->pProcess : NULL;
	if(pProcess)
	{
		pProcess->uWaiters++;
	}
	KLock_Release(&gProcessLock, uFlags);
	return pProcess;
}

uint Debugging::Read(uint uId, uintptr_t uAddress, void *pOut, uint uBytes)
{
	PROCESS *pProcess = Hold(uId);
	if(!pProcess)
	{
		return 0;
	}
	uint uRead;
	{
		MutexGuard Guard(&pProcess->Lock);
		uRead = Paging_ReadSpace(pProcess->pDirectory, uAddress, pOut, uBytes);
	}
	ReleaseProcess(pProcess);
	return uRead;
}

bool Debugging::Write(uint uId, uintptr_t uAddress, const void *pIn, uint uBytes)
{
	PROCESS *pProcess = Hold(uId);
	if(!pProcess)
	{
		return false;
	}
	bool bOK;
	{
		MutexGuard Guard(&pProcess->Lock);
		bOK = Paging_WriteSpace(pProcess->pDirectory, uAddress, pIn, uBytes);
	}
	ReleaseProcess(pProcess);
	return bOK;
}

bool Debugging::GetRegisters(uint uId, uint uThread, DEBUGREGISTERS *pOut)
{
	const uint uFlags = KLock_Acquire(&gProcessLock);
	const DEBUGSESSION *pSession = FindOwn(uId);
	THREAD *pThread = IsStopped(pSession) ? FindThread(pSession->pProcess, uThread) : NULL;
	const struct regs *r = pThread ? RegistersOf(pThread) : NULL;
	if(r)
	{
		const uintptr_t uGeneral[DEBUG_REGISTERS] = { r->rax, r->rdx, r->rcx, r->rbx, r->rsi, r->rdi, r->rbp, r->rsp, r->r8, r->r9, r->r10, r->r11, r->r12,
			r->r13, r->r14, r->r15 };
		memcpy(pOut->uGeneral, uGeneral, sizeof(uGeneral));
		pOut->uAddress = r->rip;
		pOut->uFlags = r->rflags & ~(uintptr_t)FLAG_TRAP;
		memset(pOut->Xmm, 0, sizeof(pOut->Xmm));
		if(pThread->bFpuUsed)
		{
			memcpy(pOut->Xmm, Scheduler::FpuState(pThread) + FXSAVE_XMM, sizeof(pOut->Xmm));
		}
	}
	KLock_Release(&gProcessLock, uFlags);
	return r != NULL;
}

bool Debugging::SetRegisters(uint uId, uint uThread, const DEBUGREGISTERS *pIn)
{
	//The kernel would crash when it goes back to an address that is not possible.
	if(pIn->uAddress < PROCESS_IMAGE_ADDRESS || pIn->uAddress >= PROCESS_WINDOWS_LIMIT || pIn->uGeneral[DEBUG_REGISTER_RSP] >= PROCESS_WINDOWS_LIMIT)
	{
		return false;
	}
	const uint uFlags = KLock_Acquire(&gProcessLock);
	const DEBUGSESSION *pSession = FindOwn(uId);
	THREAD *pThread = IsStopped(pSession) ? FindThread(pSession->pProcess, uThread) : NULL;
	struct regs *r = (pThread && !pThread->pStartRegisters) ? RegistersOf(pThread) : NULL;
	if(r)
	{
		uintptr_t *const pGeneral[DEBUG_REGISTERS] = { &r->rax, &r->rdx, &r->rcx, &r->rbx, &r->rsi, &r->rdi, &r->rbp, &r->rsp, &r->r8, &r->r9, &r->r10,
			&r->r11, &r->r12, &r->r13, &r->r14, &r->r15 };
		for(uint uRegister = 0; uRegister < DEBUG_REGISTERS; uRegister++)
		{
			*pGeneral[uRegister] = pIn->uGeneral[uRegister];
		}
		r->rip = pIn->uAddress;
		r->rflags = (r->rflags & ~(uintptr_t)FLAGS_CHANGEABLE) | (pIn->uFlags & FLAGS_CHANGEABLE);
	}
	KLock_Release(&gProcessLock, uFlags);
	return r != NULL;
}

uint Debugging::ListThreads(uint uId, DEBUGTHREAD *pOut, uint uMaxCount)
{
	uint uCount = 0;
	const uint uFlags = KLock_Acquire(&gProcessLock);
	const DEBUGSESSION *pSession = FindOwn(uId);
	for(THREAD *pThread = IsStopped(pSession) ? pSession->pProcess->pThreads : NULL; pThread; pThread = pThread->pNextInProcess)
	{
		const struct regs *r = pThread->bEnded ? NULL : RegistersOf(pThread);
		if(!r)
		{
			continue;
		}
		if(uCount < uMaxCount)
		{
			pOut[uCount].uId = pThread->uId;
			pOut[uCount].uAddress = r->rip;
			pOut[uCount].bInSystemCall = pThread->uSysCall != NO_SYSCALL;
		}
		uCount++;
	}
	KLock_Release(&gProcessLock, uFlags);
	return uCount;
}

uint Debugging::ListModules(uint uId, DEBUGMODULE *pOut, uint uMaxCount)
{
	PROCESS *pProcess = Hold(uId);
	if(!pProcess)
	{
		return 0;
	}
	const uint uCount = Images::ListModules(pProcess->pImage, pOut, uMaxCount);	//These do not change while there is a process.
	ReleaseProcess(pProcess);
	return uCount;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
