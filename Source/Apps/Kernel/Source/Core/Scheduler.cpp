////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SCHEDULER_CPP_
#define _SCHEDULER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Threads, wait queues, time slices and the CPUs that run them, see Scheduler.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/String.H"

#include "BSOD.h"
#include "GDT.H"
#include "Loader.H"
#include "Locks.h"
#include "MemoryManager.h"
#include "Paging.H"
#include "Processor.h"
#include "Scheduler.h"
#include "Smp.h"
#include "SysCall.H"

#include "../Drivers/SerialPort.h"
#include "../Drivers/Timer.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define STACK_GUARD			0x5AFE57ACu	//At the bottom of each stack, to catch an overflow.
#define IDLE_STACK_SIZE		8192
#define MUTEX_SPIN_TIME		50				//Microseconds to try to get a mutex before the thread stops running.
#define MUTEX_HAND_TIME		2000			//Microseconds after which a thread that waits is the next one to get it.
#define CPU_STACK_SIZE		16384			//The idle thread of another CPU, which also starts the CPU on it.

typedef struct _tag_Ready_Queue {
	THREAD * volatile pFirst;
	THREAD *pLast;
} READYQUEUE;

static PERCPU gCpus[MAX_CPUS];
static THREAD gBootThread;
static THREAD *gAllThreads;
static bool gRunning;
static WAITQUEUE gSleepQueue;		//Nobody wakes it, only the timeouts.
static bool gAlarmSet;				//Smp::SetAlarm() was called for gAlarmTime, and that has not come yet.
static uint gAlarmTime;
static uint gNextThreadId = 1;

//Everything of the scheduler that several CPUs use: the ready queues, every wait queue, the states of the threads, the mutexes, the
//	list of all threads and the alarm. One lock for all of it, so that a thread can not be woken between the moment that it is in
//	a wait queue and the moment that it stopped running. The lock also covers each switch: the thread that stops running takes it, and
//	the one that runs next gives it back, so no other CPU sees a thread before its registers are saved.
//It is the innermost of all locks: code that has it takes no other lock, and it does not need the kernel lock. Interrupts must be off.
static SPINLOCK gSchedulerLock;
static READYQUEUE gKernelQueue;		//Only for the first CPU.
static READYQUEUE gProcessQueue;	//For every CPU.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint Irq_Save(void)
{
	uintptr_t uFlags;
	__asm__ __volatile__ ("pushfq; popq %0; cli" : "=r" (uFlags) : : "memory");
	return (uint)uFlags; //The upper half is not used.
}

void Irq_Restore(uint uFlags)
{
	__asm__ __volatile__ ("pushq %0; popfq" : : "r" ((uintptr_t)uFlags) : "memory", "cc");
}

void Spin_Acquire(SPINLOCK *pLock)
{
	while(!Locks_InPanic()) //The blue screen must not wait for what it interrupted.
	{
		uint uWas = 1;
		__asm__ __volatile__ ("xchgl %0, %1" : "+r" (uWas), "+m" (pLock->uLocked) : : "memory");
		if(!uWas)
		{
			return;
		}
		while(pLock->uLocked)
		{
			__asm__ __volatile__ ("pause" : : : "memory"); //Tells the CPU, and a hypervisor, that it spins.
		}
	}
}

void Spin_Release(SPINLOCK *pLock)
{
	__asm__ __volatile__ ("" : : : "memory");
	pLock->uLocked = 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

PERCPU *Scheduler::Cpu(void)
{
	return &gCpus[GDT_CpuIndex()];
}

//PrepareCpu() does it for the others.
void Scheduler::SetFirstApicId(uint uApicId)
{
	gCpus[0].uApicId = uApicId;
}

const PERCPU *Scheduler::GetCpu(uint uIndex)
{
	return &gCpus[uIndex < MAX_CPUS ? uIndex : 0];
}

THREAD *Scheduler::Current(void)
{
	return Cpu()->pCurrent;
}

bool Scheduler::IsRunning(void)
{
	return gRunning;
}

bool Scheduler::IsFirstCpu(void)
{
	return GDT_CpuIndex() == 0;
}

uint Scheduler::IdleTime(uint uIndex)
{
	//With the lock, so that the idle thread does not start or stop between the two parts of the sum.
	const uint uFlags = Irq_Save();
	Spin_Acquire(&gSchedulerLock);
	const PERCPU *pCpu = &gCpus[uIndex];
	uint uTime = 0;
	if(pCpu->pIdle)
	{
		ui64 uMicroseconds = pCpu->pIdle->uCpuMicroseconds + ((pCpu->pCurrent == pCpu->pIdle) ? GetMicroseconds() - pCpu->pIdle->uRunStartMicroseconds : 0);
		uTime = (uint)(uMicroseconds / 1000);
	}
	Spin_Release(&gSchedulerLock);
	Irq_Restore(uFlags);
	return uTime;
}

uint Scheduler::CpuCount(void)
{
	uint uCount = 0;
	for(uint uCpu = 0; uCpu < MAX_CPUS; uCpu++)
	{
		uCount += gCpus[uCpu].bOnline ? 1 : 0;
	}
	return uCount;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void Push(READYQUEUE *pQueue, THREAD *pThread, bool bFront)
{
	pThread->pNext = NULL;
	if(!pQueue->pFirst)
	{
		pQueue->pFirst = pQueue->pLast = pThread;
	}
	else if(bFront)
	{
		pThread->pNext = pQueue->pFirst;
		pQueue->pFirst = pThread;
	}
	else{
		pQueue->pLast->pNext = pThread;
		pQueue->pLast = pThread;
	}
}

static THREAD *Pop(READYQUEUE *pQueue)
{
	THREAD *pThread = pQueue->pFirst;
	if(pThread)
	{
		pQueue->pFirst = pThread->pNext;
		if(!pQueue->pFirst)
		{
			pQueue->pLast = NULL;
		}
	}
	return pThread;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//A CPU other than pSkip that halts and was not woken yet. The other CPUs first, to keep the first one for the kernel.
static PERCPU *FindIdleCpu(PERCPU *pSkip)
{
	for(uint uCpu = MAX_CPUS; uCpu-- > 0;)
	{
		PERCPU *pCpu = &gCpus[uCpu];
		if(pCpu != pSkip && pCpu->bOnline && pCpu->pCurrent == pCpu->pIdle && !pCpu->bKicked)
		{
			return pCpu;
		}
	}
	return NULL;
}

//A process waits, and no CPU is free to take it: the current process should make way when its time is up.
static bool ProcessesWait(void)
{
	return gProcessQueue.pFirst && !FindIdleCpu(NULL);
}

static void Kick(PERCPU *pCpu)
{
	pCpu->bKicked = true;
	if(pCpu != Scheduler::Cpu())
	{
		Smp::Wake(pCpu->uApicId);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Puts a thread in its ready queue, and wakes a CPU for it. gSchedulerLock must be held.
static void Enqueue(THREAD *pThread, bool bFront)
{
	pThread->uState = THREAD_READY;
	if(!pThread->uPinned)
	{
		Push(&gProcessQueue, pThread, bFront);
		PERCPU *pIdle = FindIdleCpu(Scheduler::Cpu());
		if(pIdle)
		{
			Kick(pIdle);
		}
		else if(bFront)
		{
			//A thread that was woken must not wait for the end of a time slice of a process that spins: this CPU, which woke it, switches at its
			//	next safe point (the way back to a process) and puts the one that ran at the end of the queue.
			Scheduler::Cpu()->bSwitchWanted = true;
		}
	}
	else{
		Push(&gKernelQueue, pThread, bFront);
		PERCPU *pFirst = &gCpus[0];
		pFirst->bSwitchWanted = true;
		//Also when it runs a process: without the interrupt, the thread would wait for the next one of the timer. That is a
		//	millisecond, but in a virtual machine it can be 16.
		if(!pFirst->bKicked && (pFirst->pCurrent == pFirst->pIdle || pFirst != Scheduler::Cpu()))
		{
			Kick(pFirst);
		}
	}
}

//Ends the wait of a thread that was taken off its queue. It goes to the front, so that waiting for the user or a device stays quick.
//	gSchedulerLock must be held.
static void EndWait(THREAD *pThread, uint uReason)
{
	pThread->pWaitingOn = NULL;
	pThread->uWakeReason = uReason;
	Enqueue(pThread, true);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The registers of the FPU and of SSE, which a thread keeps when another one runs.

#define MSR_FS_BASE		0xC0000100u

static byte *FpuArea(THREAD *pThread)
{
	return (byte *)(((uintptr_t)pThread->Fpu + 15) & ~(uintptr_t)15);
}

const byte *Scheduler::FpuState(THREAD *pThread)
{
	return FpuArea(pThread);
}

static void WriteThreadBase(uintptr_t uBase)
{
	__asm__ __volatile__ ("wrmsr" : : "c" (MSR_FS_BASE), "a" ((uint)uBase), "d" ((uint)(uBase >> 32)));
}

//The processor does not accept every number, and crashes in the kernel instead of the process.
bool Scheduler::SetThreadBase(uintptr_t uBase)
{
	if(uBase >= PROCESS_LIMIT_ADDRESS)
	{
		return false;
	}
	const uint uFlags = Irq_Save(); //A switch in between would write what it was before.
	Scheduler::Current()->uThreadBase = uBase;
	WriteThreadBase(uBase);
	Irq_Restore(uFlags);
	return true;
}

static void SaveFpu(THREAD *pThread)
{
	__asm__ __volatile__ ("fxsave64 (%0)" : : "r" (FpuArea(pThread)) : "memory");
}

static void RestoreFpu(THREAD *pThread)
{
	__asm__ __volatile__ ("fxrstor64 (%0)" : : "r" (FpuArea(pThread)) : "memory");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Turns interrupts off and takes gSchedulerLock, for code that switches after this. Returns the flags for Irq_Restore().
static uint BeginSwitch(void)
{
	const uint uFlags = Irq_Save();
	const THREAD *pCurrent = Scheduler::Current();
	if(pCurrent->pStack && *(const uint *)pCurrent->pStack != STACK_GUARD)
	{
		BSOD("A kernel thread overflowed its stack.");
	}
	Spin_Acquire(&gSchedulerLock);
	return uFlags;
}

//Runs the next ready thread, or the idle thread. BeginSwitch() must be called before, and gSchedulerLock is free when this returns. The
//	current thread keeps running if it can and nothing else waits for this CPU, or it is blocked, or it goes to the back of its queue.
static void Switch(void)
{
	PERCPU *pCpu = Scheduler::Cpu();
	THREAD *pCurrent = pCpu->pCurrent;

	THREAD *pNext = (pCpu->uIndex == 0) ? Pop(&gKernelQueue) : NULL;
	if(!pNext)
	{
		pNext = Pop(&gProcessQueue);
	}

	const bool bRunning = (pCurrent->uState == THREAD_RUNNING);
	if(!pNext)
	{
		//A thread that may only run on the first CPU waits for it, in the kernel queue.
		const bool bMayStay = bRunning && !(pCurrent->uPinned && pCpu->uIndex != 0);
		pNext = bMayStay ? pCurrent : pCpu->pIdle;
	}
	if(bRunning && pNext != pCurrent)
	{
		if(pCurrent->bIdle)
		{
			pCurrent->uState = THREAD_READY;
		}
		else{
			Enqueue(pCurrent, false);
		}
	}

	pCpu->bSwitchWanted = (pCpu->uIndex == 0 && gKernelQueue.pFirst);
	pCpu->bKicked = false;
	pNext->uState = THREAD_RUNNING;
	pNext->uCpu = pCpu->uIndex;

	uint uBkl = 0; //How often this thread had the kernel lock, which it gives back to the next thread. It takes it again below.
	if(pNext != pCurrent)
	{
		uBkl = Bkl::ReleaseAll();
		const uint uNow = GetTickCount();
		const ui64 uNowMicroseconds = GetMicroseconds();
		pCurrent->uCpuMicroseconds += uNowMicroseconds - pCurrent->uRunStartMicroseconds;
		pNext->uRunStartMicroseconds = uNowMicroseconds;
		pCpu->uSliceStart = uNow;

		//With TS clear, the thread used the FPU since it started running. Its state goes with it, to any CPU. With TS
		//	set, the next FPU instruction traps, see HandleFpuTrap().
		uintptr_t uCr0;
		__asm__ __volatile__ ("movq %%cr0, %0" : "=r" (uCr0));
		if(!(uCr0 & 0x08u))
		{
			SaveFpu(pCurrent);
			pCurrent->bFpuUsed = true;
			__asm__ __volatile__ ("movq %0, %%cr0" : : "r" (uCr0 | 0x08u));
		}

		pCpu->pCurrent = pNext;
		if(pNext->uCr3 != pCurrent->uCr3)
		{
			__asm__ __volatile__ ("movq %0, %%cr3" : : "r" (pNext->uCr3) : "memory");
		}
		if(pNext->uThreadBase != pCurrent->uThreadBase)
		{
			WriteThreadBase(pNext->uThreadBase);
		}
		if(pNext->uStackTop)
		{
			GDT_SetKernelStack(pNext->uStackTop);
		}

		SwitchTo(pCurrent, pNext);
		//pCurrent runs again, maybe on another CPU: pCpu is not valid anymore.
	}

	Spin_Release(&gSchedulerLock);
	Bkl::Reacquire(uBkl); //After the scheduler's lock: the CPU that has the kernel lock may want it.
}

//Gives this CPU to another thread, if one is ready.
static void Schedule(void)
{
	const uint uFlags = BeginSwitch();
	Switch();
	Irq_Restore(uFlags);
}

//Ends the current thread. Its stack stays, it is in use until the switch: FreeThread() takes the lock to wait for that.
static void Die(void)
{
	(void)BeginSwitch();
	Scheduler::Current()->uState = THREAD_DEAD;
	Switch();
	BSOD("A thread that ended was run again.");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Where every new thread starts, with interrupts off and gSchedulerLock held from Switch().
static void ThreadStart(void)
{
	Spin_Release(&gSchedulerLock);
	THREAD *pThread = Scheduler::Current();
	if(!pThread->bIdle && !pThread->pProcess)
	{
		Bkl::Reacquire(1); //A thread of the kernel gives it back itself, if it works without it.
	}
	__asm__ __volatile__ ("sti");
	pThread->pEntry(pThread->pArgument);
	Die();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void IdleThread(void *pArgument)
{
	PERCPU *pCpu = Scheduler::Cpu();
	for(;;)
	{
		__asm__ __volatile__ ("cli");
		pCpu->bKicked = false;
		if((pCpu->uIndex == 0 && gKernelQueue.pFirst) || gProcessQueue.pFirst)
		{
			Schedule();
			__asm__ __volatile__ ("sti");
		}
		else{
			//Interrupts only start after the next instruction, so a wake can not come between the check and the halt.
			__asm__ __volatile__ ("sti; hlt");
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Adds a thread to the list of all threads, and with bReady to the ready ones.
static void Add(THREAD *pThread, bool bReady)
{
	const uint uFlags = Irq_Save();
	Spin_Acquire(&gSchedulerLock);
	pThread->pNextOfAll = gAllThreads;
	gAllThreads = pThread;
	if(bReady)
	{
		Enqueue(pThread, false);
	}
	Spin_Release(&gSchedulerLock);
	Irq_Restore(uFlags);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

THREAD *Scheduler::CreateThread(const char *sName, void (*pEntry)(void *pArgument), void *pArgument, uint uStackSize,
	struct _tag_Process *pProcess, PAGEENTRY *pDirectory, bool bStart)
{
	THREAD *pThread = (THREAD *)calloc(1, sizeof(THREAD));
	byte *pStack = (byte *)malloc(uStackSize);
	if(!pThread || !pStack)
	{
		if(pThread) free(pThread);
		if(pStack) free(pStack);
		return NULL;
	}
	pThread->sName = sName;
	pThread->pStack = pStack;
	pThread->uStackSize = uStackSize;
	pThread->pEntry = pEntry;
	pThread->uId = AtomicAdd(&gNextThreadId, 1);
	pThread->pArgument = pArgument;
	pThread->uSysCall = NO_SYSCALL;
	pThread->pProcess = pProcess;
	pThread->uCr3 = PointerToPhysical(pDirectory ? pDirectory : Paging_KernelSpace());
	pThread->uStackTop = pProcess ? (uintptr_t)(pStack + uStackSize) & ~(uintptr_t)15 : 0; //An interrupt aligns it like this, and a system call does not.
	pThread->bIdle = (pEntry == IdleThread);
	*(uint *)pStack = STACK_GUARD;

	//As if it had called SwitchTo(): the registers that SwitchTo() pops, then its return address.
	uintptr_t *pTop = (uintptr_t *)(pStack + uStackSize);
	*--pTop = 0;					//Never used: ThreadStart() does not return.
	*--pTop = (uintptr_t)ThreadStart;
	for(int iRegister = 0; iRegister < 6; iRegister++)
	{
		*--pTop = 0;				//rbp, rbx and r12 to r15.
	}
	*--pTop = 0x002;				//The flags, with interrupts off.
	pThread->uStack = (uintptr_t)pTop;

	Add(pThread, bStart && !pThread->bIdle);
	return pThread;
}

void Scheduler::StartThread(THREAD *pThread)
{
	const uint uFlags = Irq_Save();
	Spin_Acquire(&gSchedulerLock);
	Enqueue(pThread, false);
	Spin_Release(&gSchedulerLock);
	Irq_Restore(uFlags);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Scheduler::Initialize(BootStatusMsg bootStatusMsg)
{
	memset(gCpus, 0, sizeof(gCpus));
	memset(&gBootThread, 0, sizeof(gBootThread));
	gBootThread.sName = "Boot";
	gBootThread.uId = AtomicAdd(&gNextThreadId, 1);
	gBootThread.uState = THREAD_RUNNING;
	gBootThread.uCr3 = PointerToPhysical(Paging_KernelSpace());
	gBootThread.uSysCall = NO_SYSCALL;
	gBootThread.bFpuUsed = true; //Processor::Initialize() set the FPU up for it, and left TS clear.
	gAllThreads = &gBootThread;
	gCpus[0].pCurrent = &gBootThread;
	Bkl::Reacquire(1); //The thread that starts the kernel has the kernel lock.

	gCpus[0].pIdle = CreateThread("Idle", IdleThread, NULL, IDLE_STACK_SIZE);
	if(!gCpus[0].pIdle)
	{
	    bootStatusMsg(BMS_FAIL, "Not enough memory for the idle thread.");
		return false;
	}
	gCpus[0].pIdle->uState = THREAD_READY;
	gCpus[0].bOnline = true;
	gRunning = true;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uintptr_t Scheduler::PrepareCpu(uint uIndex, uint uApicId)
{
	if(uIndex < 1 || uIndex >= MAX_CPUS)
	{
		return 0;
	}
	PERCPU *pCpu = &gCpus[uIndex];
	if(!pCpu->pIdle) //Already there if an earlier CPU did not start.
	{
		THREAD *pThread = (THREAD *)calloc(1, sizeof(THREAD));
		byte *pStack = (byte *)malloc(CPU_STACK_SIZE);
		if(!pThread || !pStack)
		{
			if(pThread) free(pThread);
			if(pStack) free(pStack);
			return 0;
		}
		snprintf(pCpu->sIdleName, sizeof(pCpu->sIdleName), "Idle %u", uIndex);
		pThread->uId = AtomicAdd(&gNextThreadId, 1);
		pThread->sName = pCpu->sIdleName;
		pThread->pStack = pStack;
		pThread->uStackSize = CPU_STACK_SIZE;
		pThread->uCr3 = PointerToPhysical(Paging_KernelSpace());
		pThread->uState = THREAD_RUNNING;
		pThread->uSysCall = NO_SYSCALL;
		pThread->bIdle = true;
		pThread->uCpu = uIndex;
		*(uint *)pStack = STACK_GUARD;
		Add(pThread, false);
		pCpu->pIdle = pThread;
	}
	pCpu->uIndex = uIndex;
	pCpu->uApicId = uApicId;
	pCpu->pCurrent = pCpu->pIdle;
	return (uintptr_t)(pCpu->pIdle->pStack + pCpu->pIdle->uStackSize);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The new CPU becomes its idle thread, on the stack that PrepareCpu() gave it.
void Scheduler::RunCpu(void)
{
	PERCPU *pCpu = Cpu();
	pCpu->pIdle->uRunStartMicroseconds = GetMicroseconds();
	pCpu->uSliceStart = GetTickCount();
	pCpu->bOnline = true;
	IdleThread(NULL);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Scheduler::CanWait(void)
{
	uintptr_t uFlags;
	__asm__ __volatile__ ("pushfq; popq %0" : "=r" (uFlags));
	PERCPU *pCpu = Cpu();
	return gRunning && (uFlags & 0x200) && pCpu->uInterruptDepth == 0
		&& pCpu->pCurrent != pCpu->pIdle;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Takes a thread off the queue it waits on. gSchedulerLock must be held.
static void Unwait(THREAD *pThread)
{
	for(THREAD **ppLink = &pThread->pWaitingOn->pFirst; *ppLink; ppLink = &(*ppLink)->pNext)
	{
		if(*ppLink == pThread)
		{
			*ppLink = pThread->pNext;
			break;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Makes sure that Tick() runs at this time, however few interrupts of the timer chip arrive. gSchedulerLock must be held.
static void SetAlarm(uint uTime)
{
	if(!gAlarmSet || (int)(uTime - gAlarmTime) < 0)
	{
		gAlarmSet = true;
		gAlarmTime = uTime;
		Smp::SetAlarm(MicrosecondsUntil(uTime));
	}
}

//Puts the current thread in a wait queue and runs another one until it is woken. BeginSwitch() must be called before, and gSchedulerLock is
//	free when this returns: nobody can see the thread in the queue before it stopped running. Returns WAKE_*.
static uint Block(WAITQUEUE *pQueue, uint uTimeout, bool bInterruptible)
{
	THREAD *pThread = Scheduler::Current();
	pThread->pNext = pQueue->pFirst;
	pQueue->pFirst = pThread;
	pThread->pWaitingOn = pQueue;
	pThread->bTimed = (uTimeout != WAIT_FOREVER);
	pThread->uWakeTime = GetTickCount() + uTimeout;
	if(pThread->bTimed)
	{
		SetAlarm(pThread->uWakeTime);
	}
	pThread->bInterruptible = bInterruptible;
	pThread->uWakeReason = 0;
	pThread->uState = THREAD_BLOCKED;
	Switch();
	return pThread->uWakeReason;
}

uint Scheduler::Wait(WAITQUEUE *pQueue, uint uSeen, uint uTimeout, bool bInterruptible)
{
	if(!CanWait())
	{
		BSOD("A thread tried to wait where that is not possible.");
	}

	const uint uFlags = BeginSwitch();
	THREAD *pThread = Current();
	uint uReason = 0;
	if(pQueue->uGeneration != uSeen)
	{
		uReason = WAKE_EVENT;
	}
	else if(bInterruptible && pThread->pProcess && (pThread->pProcess->bKilled || pThread->bInterrupted))
	{
		//Kill() marks the process, and then interrupts the threads that wait. This one did not wait yet. The same for CTRL+C: it came after the
		//	system call looked for it.
		pThread->bInterrupted = false;
		uReason = WAKE_KILLED;
	}
	else if(uTimeout == 0)
	{
		uReason = WAKE_TIMEOUT;
	}

	if(uReason)
	{
		Spin_Release(&gSchedulerLock);
	}
	else{
		uReason = Block(pQueue, uTimeout, bInterruptible);
	}
	Irq_Restore(uFlags);
	return uReason;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Scheduler::WakeAddress(WAITQUEUE *pQueue, const struct _tag_Process *pProcess, uintptr_t uAddress)
{
	const uint uFlags = Irq_Save();
	Spin_Acquire(&gSchedulerLock);
	pQueue->uGeneration++;
	for(THREAD **ppLink = &pQueue->pFirst; *ppLink;)
	{
		THREAD *pThread = *ppLink;
		if(pThread->pProcess == pProcess && pThread->uWaitAddress == uAddress)
		{
			*ppLink = pThread->pNext;
			EndWait(pThread, WAKE_EVENT);
		}
		else{
			ppLink = &pThread->pNext;
		}
	}
	Spin_Release(&gSchedulerLock);
	Irq_Restore(uFlags);
}

void Scheduler::WakeAll(WAITQUEUE *pQueue)
{
	const uint uFlags = Irq_Save();
	Spin_Acquire(&gSchedulerLock);
	pQueue->uGeneration++;
	THREAD *pThread = pQueue->pFirst;
	pQueue->pFirst = NULL;
	while(pThread)
	{
		THREAD *pNext = pThread->pNext; //EndWait() changes it.
		EndWait(pThread, WAKE_EVENT);
		pThread = pNext;
	}
	Spin_Release(&gSchedulerLock);
	Irq_Restore(uFlags);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Scheduler::Sleep(uint uMilliseconds, bool bInterruptible)
{
	const uint uStart = GetTickCount();
	while(GetTickCount() - uStart < uMilliseconds)
	{
		const uint uLeft = uMilliseconds - (GetTickCount() - uStart);
		if(Wait(&gSleepQueue, gSleepQueue.uGeneration, uLeft, bInterruptible) == WAKE_KILLED)
		{
			return false;
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Scheduler::Interrupt(THREAD *pThread)
{
	if(!gRunning || !pThread)
	{
		return;
	}
	const uint uFlags = Irq_Save();
	Spin_Acquire(&gSchedulerLock);
	if(pThread->uState == THREAD_BLOCKED && pThread->bInterruptible)
	{
		Unwait(pThread);
		EndWait(pThread, WAKE_KILLED);
	}
	else{
		pThread->bInterrupted = true; //SysCall_Handler() clears it at the start of the next system call.
	}
	Spin_Release(&gSchedulerLock);
	Irq_Restore(uFlags);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Scheduler::Yield(void)
{
	Cpu()->bSwitchWanted = true;
}

void Scheduler::GiveWay(void)
{
	if(CanWait() && (Cpu()->bSwitchWanted || gProcessQueue.pFirst))
	{
		Schedule();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Scheduler::ExitThread(void)
{
	Die();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Scheduler::FreeThread(THREAD *pThread)
{
	//With the lock, the CPU that ran it last has left its stack.
	const uint uFlags = Irq_Save();
	Spin_Acquire(&gSchedulerLock);
	const bool bEnded = pThread->uState == THREAD_DEAD && pThread != Current() && pThread->pStack;
	for(THREAD **ppLink = &gAllThreads; *ppLink; ppLink = &(*ppLink)->pNextOfAll)
	{
		if(*ppLink == pThread)
		{
			*ppLink = pThread->pNextOfAll;
			break;
		}
	}
	Spin_Release(&gSchedulerLock);
	Irq_Restore(uFlags);
	if(!bEnded)
	{
		BSOD("A thread was freed while it could still run.");
	}

	if(pThread->pCallMemory)
	{
		free(pThread->pCallMemory); //It crashed in a system call.
	}
	free(pThread->pStack);
	free(pThread);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A copy of what the log needs of a thread. The list can only be read with the scheduler's lock, and writing to the log takes others.
typedef struct _tag_Thread_Text {
	uint uId;
	const char *sName;
	uint uProcessId;
	uint uState;
	uint uCpu;
	uint uCpuTime;
	uint uSysCall;
	const WAITQUEUE *pQueue;
	uint uGeneration;
	bool bInterruptible;
	bool bTimed;
	uint uWakeTime;
	uint uMutexCount;
} THREADTEXT;

#define MAX_DUMPED_THREADS	128

static uint CopyThreads(THREADTEXT *pOut)
{
	uint uCount = 0;
	const uint uFlags = Irq_Save();
	Spin_Acquire(&gSchedulerLock);
	for(const THREAD *pThread = gAllThreads; pThread && uCount < MAX_DUMPED_THREADS; pThread = pThread->pNextOfAll)
	{
		THREADTEXT *pText = &pOut[uCount++];
		pText->uId = pThread->uId;
		pText->sName = pThread->sName;
		pText->uProcessId = pThread->pProcess ? pThread->pProcess->uId : 0;
		pText->uState = pThread->uState;
		pText->uCpu = pThread->uCpu;
		pText->uCpuTime = (uint)(pThread->uCpuMicroseconds / 1000);
		pText->uSysCall = pThread->uSysCall;
		pText->pQueue = (pThread->uState == THREAD_BLOCKED) ? pThread->pWaitingOn : NULL;
		pText->uGeneration = pText->pQueue ? pText->pQueue->uGeneration : 0;
		pText->bInterruptible = pThread->bInterruptible;
		pText->bTimed = pThread->bTimed;
		pText->uWakeTime = pThread->uWakeTime;
		pText->uMutexCount = pThread->uMutexCount;
	}
	Spin_Release(&gSchedulerLock);
	Irq_Restore(uFlags);
	return uCount;
}

void Scheduler::DumpThreads(void)
{
	static const char *sStates[] = { "?", "ready", "running", "blocked", "dead" };
	static THREADTEXT Threads[MAX_DUMPED_THREADS];
	static volatile uint uBusy;
	if(AtomicExchange(&uBusy, 1))
	{
		return; //Another CPU is at it.
	}
	const uint uNow = GetTickCount();
	Serial->Log("Threads at %u ms, %u CPUs, current %s:", uNow, CpuCount(), Current()->sName);
	for(uint uCpu = 0; uCpu < MAX_CPUS; uCpu++)
	{
		if(gCpus[uCpu].bOnline)
		{
			Serial->Log("  CPU %u (APIC id %u): %u interrupts.", uCpu, gCpus[uCpu].uApicId, gCpus[uCpu].uInterruptTotal);
			char sVectors[200] = "";
			for(uint uVector = 0; uVector < 256; uVector++)
			{
				if(gCpus[uCpu].uVectors[uVector] && strlen(sVectors) < sizeof(sVectors) - 24)
				{
					char sOne[24];
					snprintf(sOne, sizeof(sOne), " %02X:%u", uVector, gCpus[uCpu].uVectors[uVector]);
					strcat(sVectors, sOne);
				}
			}
			Serial->Log("    vectors%s", sVectors);
		}
	}
	KLock_Dump();
	SysCall_DumpStats();
	const uint uCount = CopyThreads(Threads);
	for(uint uThread = 0; uThread < uCount; uThread++)
	{
		const THREADTEXT *pText = &Threads[uThread];
		char sSysCall[16] = "-";
		if(pText->uSysCall != NO_SYSCALL)
		{
			snprintf(sSysCall, sizeof(sSysCall), "%u", pText->uSysCall);
		}
		char sWait[96] = "";
		if(pText->pQueue)
		{
			snprintf(sWait, sizeof(sWait), ", on %p (generation %u)%s", pText->pQueue, pText->uGeneration, pText->bInterruptible ? ", CTRL+C ends it" : "");
			if(pText->bTimed)
			{
				char sTime[24];
				snprintf(sTime, sizeof(sTime), ", %d ms left", (int)(pText->uWakeTime - uNow));
				strcat(sWait, sTime);
			}
		}
		Serial->Log("  %u %s, process %u, %s on CPU %u, %u ms CPU, system call %s, %u mutexes%s", pText->uId, pText->sName, pText->uProcessId,
			sStates[pText->uState <= THREAD_DEAD ? pText->uState : 0], pText->uCpu, pText->uCpuTime, sSysCall, pText->uMutexCount, sWait);
	}
	AtomicStore(&uBusy, 0);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The first FPU instruction since the thread started running. Brings back its state, which Schedule() saved when it
//	stopped running. Interrupts are off. The kernel does not use the FPU in interrupt handlers.
void Scheduler::HandleFpuTrap(void)
{
	__asm__ __volatile__ ("clts");
	THREAD *pThread = Current();
	if(pThread->bFpuUsed)
	{
		RestoreFpu(pThread);
	}
	else{
		__asm__ __volatile__ ("fninit");
		const uint uControl = 0x1F80u; //Like the FPU: nothing that goes wrong is an exception.
		__asm__ __volatile__ ("ldmxcsr %0" : : "m" (uControl));
		pThread->bFpuUsed = true;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Scheduler::EnterInterrupt(void)
{
	Cpu()->uInterruptDepth++;
}

void Scheduler::LeaveInterrupt(void)
{
	Cpu()->uInterruptDepth--;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Every millisecond, from the timer interrupt on the first CPU, and at each alarm: wakes the threads whose time is up.
void Scheduler::Tick(void)
{
	if(!gRunning)
	{
		return;
	}
	const uint uFlags = Irq_Save();
	Spin_Acquire(&gSchedulerLock);
	const uint uNow = GetTickCount();
	if((int)(uNow - gAlarmTime) >= 0)
	{
		gAlarmSet = false; //It was set before there was an APIC, or it is late.
	}
	bool bNext = false;
	uint uNext = 0;
	for(THREAD *pThread = gAllThreads; pThread; pThread = pThread->pNextOfAll)
	{
		if(pThread->uState != THREAD_BLOCKED || !pThread->bTimed)
		{
			continue;
		}
		if((int)(uNow - pThread->uWakeTime) >= 0)
		{
			Unwait(pThread);
			EndWait(pThread, WAKE_TIMEOUT);
		}
		else if(!bNext || (int)(pThread->uWakeTime - uNext) < 0)
		{
			bNext = true;
			uNext = pThread->uWakeTime;
		}
	}
	if(bNext)
	{
		SetAlarm(uNext);
	}

	//A process that used up its time makes way for the others, or for the kernel: it moves to an idle CPU, if there is
	//	one. That happens when the interrupt returns to it.
	PERCPU *pCpu = Cpu();
	if(pCpu->pCurrent->pProcess && uNow - pCpu->uSliceStart >= TIME_SLICE && (ProcessesWait() || FindIdleCpu(pCpu)))
	{
		pCpu->bSwitchWanted = true;
	}
	Spin_Release(&gSchedulerLock);
	Irq_Restore(uFlags);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The alarm can come a moment early, or after the longest time that it can wait. Then Tick() sets it again.
void Scheduler::AlarmRang(void)
{
	const uint uFlags = Irq_Save();
	Spin_Acquire(&gSchedulerLock);
	gAlarmSet = false;
	Spin_Release(&gSchedulerLock);
	Irq_Restore(uFlags);
	Tick();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Another CPU waits for a time, and asked the first one to set its timer.
void Scheduler::SetAlarmTimer(void)
{
	const uint uFlags = Irq_Save();
	Spin_Acquire(&gSchedulerLock);
	if(gAlarmSet)
	{
		Smp::SetAlarm(MicrosecondsUntil(gAlarmTime));
	}
	Spin_Release(&gSchedulerLock);
	Irq_Restore(uFlags);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//From the timer of another CPU.
void Scheduler::TickCpu(void)
{
	PERCPU *pCpu = Cpu();
	if(pCpu->pCurrent->pProcess && GetTickCount() - pCpu->uSliceStart >= TIME_SLICE && ProcessesWait())
	{
		pCpu->bSwitchWanted = true;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Takes the mutex if it is free. gSchedulerLock must be held.
static bool Take(MUTEX *pMutex, THREAD *pThread)
{
	if(pMutex->pOwner)
	{
		return false;
	}
	pMutex->pOwner = pThread;
	pMutex->uDepth = 1;
	return true;
}

static bool TryTake(MUTEX *pMutex, THREAD *pThread)
{
	if(pMutex->pOwner)
	{
		return false;
	}
	const uint uFlags = Irq_Save();
	Spin_Acquire(&gSchedulerLock);
	const bool bTaken = Take(pMutex, pThread);
	Spin_Release(&gSchedulerLock);
	Irq_Restore(uFlags);
	return bTaken;
}

//Most of the time, the thread that has the mutex runs on another CPU and is done in a few microseconds, less than a switch takes. Tries to get
//	it while that is so, but not for long. Not with the kernel lock: the other thread may need that to go on.
static bool SpinForMutex(MUTEX *pMutex, THREAD *pThread)
{
	const ui64 uStart = GetMicroseconds();
	for(;;)
	{
		const THREAD *pOwner = pMutex->pOwner; //It can end and be freed meanwhile. Then this reads something else, which does no harm.
		if(!pOwner)
		{
			if(TryTake(pMutex, pThread))
			{
				return true;
			}
			continue; //Another CPU was quicker.
		}
		if(*(const volatile uint *)&pOwner->uState != THREAD_RUNNING || Bkl::IsHeld() || GetMicroseconds() - uStart >= MUTEX_SPIN_TIME)
		{
			return false;
		}
		__asm__ __volatile__ ("pause" : : : "memory");
	}
}

//A free mutex goes to whoever asks first, also before the threads that wait: a switch for each change of owner would take longer than what the
//	mutex is for. But a thread that has waited for MUTEX_HAND_TIME gets it from the next Unlock(), so nobody waits for ever.
static void WaitForMutex(MUTEX *pMutex, THREAD *pThread)
{
	const ui64 uStart = GetMicroseconds();
	bool bWoken = false; //By Unlock(), which wakes no other thread until this one has the mutex or waits again.
	while(!SpinForMutex(pMutex, pThread))
	{
		const uint uFlags = BeginSwitch();
		if(Take(pMutex, pThread))
		{
			Spin_Release(&gSchedulerLock);
			Irq_Restore(uFlags);
			break;
		}
		if(bWoken)
		{
			pMutex->bWaking = false;
		}
		//An owner that sleeps waits for a disk. That takes longer than a switch, so then being fair costs nothing.
		const bool bLost = bWoken && pMutex->pOwner->uState != THREAD_RUNNING;
		if(!pMutex->pNextOwner && (bLost || GetMicroseconds() - uStart >= MUTEX_HAND_TIME))
		{
			pMutex->pNextOwner = pThread;
		}
		(void)Block(&pMutex->Queue, WAIT_FOREVER, false);
		Irq_Restore(uFlags);
		if(pMutex->pOwner == pThread)
		{
			return; //Unlock() gave it to this thread.
		}
		bWoken = true;
	}
	if(bWoken)
	{
		pMutex->bWaking = false; //Before the Unlock() of this thread, which is the next one that reads it.
	}
}

void Scheduler::Lock(MUTEX *pMutex)
{
	if(!CanWait())
	{
		return;
	}
	THREAD *pThread = Current();
	if(pMutex->pOwner == pThread) //Only this thread itself can change that.
	{
		pMutex->uDepth++;
		return;
	}
	if(!TryTake(pMutex, pThread))
	{
		const ui64 uStart = GetMicroseconds();
		WaitForMutex(pMutex, pThread);
		const ui64 uWaited = GetMicroseconds() - uStart;
		pMutex->uWaits++; //With the mutex, so nobody else changes it.
		pMutex->uWaited += uWaited;
		pThread->uMutexWaited += uWaited;
	}
	if(pThread->uMutexCount == MAX_THREAD_MUTEXES)
	{
		BSOD("A thread has too many mutexes.");
	}
	pThread->pMutexes[pThread->uMutexCount++] = pMutex;
}

void Scheduler::AbandonAll(void)
{
	THREAD *pThread = Current();
	while(pThread->uMutexCount > 0)
	{
		MUTEX *pMutex = pThread->pMutexes[pThread->uMutexCount - 1];
		pMutex->uDepth = 1;
		Unlock(pMutex);
	}
}

void Scheduler::Unlock(MUTEX *pMutex)
{
	if(!gRunning || pMutex->pOwner != Current() || --pMutex->uDepth > 0)
	{
		return;
	}
	THREAD *pThread = Current();
	uint uMutex = pThread->uMutexCount - 1;
	while(uMutex > 0 && pThread->pMutexes[uMutex] != pMutex)
	{
		uMutex--;
	}
	pThread->uMutexCount--;
	for(; uMutex < pThread->uMutexCount; uMutex++)
	{
		pThread->pMutexes[uMutex] = pThread->pMutexes[uMutex + 1];
	}

	const uint uFlags = Irq_Save();
	Spin_Acquire(&gSchedulerLock);
	THREAD *pNext = pMutex->pNextOwner;
	pMutex->pOwner = pNext;
	pMutex->uDepth = pNext ? 1 : 0;
	pMutex->pNextOwner = NULL;
	for(THREAD *pThread = (pNext || pMutex->bWaking) ? NULL : pMutex->Queue.pFirst; pThread; pThread = pThread->pNext)
	{
		pNext = pThread; //The last one of the queue has waited the longest.
	}
	if(pNext)
	{
		pMutex->bWaking = !pMutex->pOwner || pMutex->bWaking;
		Unwait(pNext);
		EndWait(pNext, WAKE_EVENT);
	}
	Spin_Release(&gSchedulerLock);
	Irq_Restore(uFlags);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Only on the way back to a process: from here on, the thread can continue on any CPU.
void Scheduler::ReturnToProcess(void)
{
	if(gRunning && Cpu()->bSwitchWanted)
	{
		Schedule();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Scheduler::PinToFirstCpu(void)
{
	if(!gRunning || Locks_InPanic())
	{
		return; //Only this CPU runs.
	}
	Current()->uPinned++;
	if(GDT_CpuIndex() != 0)
	{
		if(Cpu()->uInterruptDepth)
		{
			BSOD("A BIOS call from an interrupt on a CPU that is not the first.");
		}
		//Pinned, so Schedule() puts it in the kernel queue, and this CPU runs something else.
		Schedule();
	}
}

void Scheduler::UnpinFromFirstCpu(void)
{
	if(gRunning)
	{
		Current()->uPinned--;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
