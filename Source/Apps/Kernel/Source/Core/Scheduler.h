////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SCHEDULER_H_
#define _SCHEDULER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Threads, and waiting without using the CPU. See "Documentation/Kernel/Scheduler-Design.md".

    The code that started the kernel becomes the "boot thread", which starts the shell. Every process runs in a thread of
        its own process (see Loader.H), with its own kernel stack for its system calls and interrupts. Other threads run
        in the kernel only, like the network thread. When nothing can run, the idle thread halts the CPU.

    A switch to a thread of another process loads its address space. The FPU is switched lazily: the first FPU instruction
        after a switch traps, and only then is the state of the previous user of the FPU saved.

    Threads only switch where it is safe: when a thread waits, and when an interrupt or system call returns to a process.
        Kernel code is never interrupted by another thread, only by interrupt handlers, which may wake threads but never
        wait. So kernel data needs no locks against other threads, only against interrupt handlers, unless the code waits
        in the middle of using it: then a MUTEX keeps other threads out until it is done (the disks, for example).

    A process that does not wait gets TIME_SLICE milliseconds, then the next ready thread runs. That happens when the
        timer interrupt returns to the process, so it never interrupts the kernel either.

    With more CPUs (see Smp.h), all threads run on all of them, kernel code too, and several CPUs can be in the kernel at once. Each
        part of the kernel has a lock, see Locks.h for the list and their order. The scheduler has one lock of its own for all of its
        data, also the wait queues and mutexes. The functions here need no other lock.
        What is left of the big kernel lock (Bkl in Locks.h) is only for a few parts. A thread that waits or is switched gives it back,
        and takes it again when it runs.

        All ready threads wait in the process queue, which every CPU takes threads from. Only a thread that is pinned to the
        first CPU (PinToFirstCpu(): a BIOS call) waits in the kernel queue, which only the first CPU takes. A woken thread goes to
        the front, and the CPU that woke it switches at its next safe point if no CPU is idle, so that a process that spins does
        not hold it up for a time slice. A CPU without work halts until another CPU wakes it.

    To wait for something without missing it, read the generation of the queue first, then check the condition, then
        wait with that generation: a wake in between makes Wait() return at once.

        uint uSeen = Queue.uGeneration;
        while(!Condition())
        {
            if(Scheduler::Wait(&Queue, uSeen, uTimeout, true) != WAKE_EVENT) break;
            uSeen = Queue.uGeneration;
        }

    A switch saves the FPU state of a thread that used it, so that it can continue on another CPU.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"
#include "../../../../Common/SysCall.H" //WAIT_FOREVER
#include "../../Source/Core/Startup.h"

#include "Locks.h"
#include "Paging.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TIME_SLICE			10	//Milliseconds that a process can run while others are ready.

#define NO_SYSCALL			0xFFFFFFFFu
#define MAX_THREAD_MUTEXES	32	//All of the network is NET_MAX_LANES + 1 of them. That one thread can have at once.

#define WAKE_EVENT			1	//The queue was woken.
#define WAKE_TIMEOUT		2
#define WAKE_KILLED			3	//CTRL+C or the end of the process, only for a wait that allows it.

#define THREAD_READY		1
#define THREAD_RUNNING		2
#define THREAD_BLOCKED		3
#define THREAD_DEAD			4

typedef struct _tag_Spinlock {
	volatile uint uLocked;
} SPINLOCK;

struct _tag_Thread;
struct _tag_Process;

typedef struct _tag_Thread {
	uintptr_t uStack;				//Saved while it does not run. Must be first, SwitchTo() in "Start.asm" uses it.
	uint uId;					//Unique, counts up from 1.
	const char *sName;
	struct _tag_Process *pProcess; //NULL for the threads of the kernel.
	struct _tag_Thread *pNextInProcess;
	uintptr_t uStartAddress;			//Where a thread of a process starts in user mode, and its stack. See Loader.cpp.
	uintptr_t uStartArgument;
	uintptr_t uStartStack;
	struct regs *pStartRegisters;	//While a debugger holds it before its first instruction, see Debugging.h.
	bool bInProcess;			//It has been in the process: its registers there are at the top of its kernel stack when it is in the kernel.
	int iExitCode;
	bool bEnded;				//It is on its way out, and dead in a moment. With the lock of the processes.
	uintptr_t uCr3;					//Its address space, the page directory of its process.
	uintptr_t uStackTop;				//For the TSS when it runs a process, 0 if it never does.
	byte *pStack;				//NULL for the boot thread, which uses the stack of the kernel.
	uint uStackSize;
	uint uState;				//THREAD_*
	void (*pEntry)(void *pArgument);
	void *pArgument;

	WAITQUEUE *pWaitingOn;
	uintptr_t uWaitAddress;			//In SYS_THREAD_WAITON: the address in its process that it waits for.
	bool bTimed;
	bool bInterruptible;
	uint uWakeTime;				//In milliseconds, see GetTickCount().
	uint uWakeReason;			//WAKE_*

	struct _tag_Thread *pNext;	//In the ready queue, or in a wait queue.
	struct _tag_Thread *pNextOfAll;

	bool bIdle;					//The idle thread of a CPU, never in a ready queue.
	uint uPinned;				//It may only run on the first CPU, like for a BIOS call. How often PinToFirstCpu() was called.
	uint uCpu;					//The CPU that runs it, or ran it last.

	uint uSysCall;				//The system call it is in, NO_SYSCALL if none.
	void *pCallMemory;			//That the system call needs. Freed with the thread, if that crashes in the call. See StartProcess().
	volatile bool bInterrupted;	//Interrupt() came while it did not wait. The next wait of the same system call ends at once.
	struct _tag_Mutex *pMutexes[MAX_THREAD_MUTEXES]; //That it has now, see AbandonAll().
	uint uMutexCount;
	ui64 uMutexWaited;			//Microseconds that it waited for mutexes, ever.
	uint uFileError;			//SFSERROR_* of its last call for a file, see FileManager::LastError().
	ui64 uCpuMicroseconds;		//Microseconds it has run: slices are shorter than a millisecond, so whole milliseconds would lose most of it.
	ui64 uRunStartMicroseconds;	//GetMicroseconds() when it started running this time.

	uintptr_t uThreadBase;		//In the register FS while it runs, see SYS_THREAD_SETBASE. The kernel does not use FS.

	bool bFpuUsed;				//Fpu holds its state, unless it runs and has used the FPU since.
	byte Fpu[512 + 16];			//FXSAVE, at the first address in it that can be divided by 16.
} THREAD;

typedef struct _tag_Per_Cpu {
	uint uIndex;				//0 for the first CPU, the one that runs the kernel.
	uint uApicId;				//Of the first CPU too, once Smp::EnableApic() has run.
	volatile bool bOnline;
	THREAD * volatile pCurrent;
	THREAD *pIdle;
	volatile bool bSwitchWanted; //A thread waits for this CPU: switch at the next safe point.
	bool bReportsLock;			//It writes to the log that it waits for the kernel lock, which must not take that lock.
	volatile bool bKicked;		//Another CPU woke it, and it did not look for work yet.
	volatile uint uInterruptDepth;
	uint uInterruptTotal;		//How many interrupts this CPU took, and how many of each vector. Only this CPU changes them.
	uint uVectors[256];
	uint uLocksHeld;			//The KLOCKs that this CPU holds, the last one taken last, see Locks.h.
	void *pLocks[8];
	uint uSliceStart;			//When the current thread started running.
	char sIdleName[12];
} PERCPU;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint Irq_Save(void);			//Turns interrupts off, returns the flags to give to Irq_Restore().
void Irq_Restore(uint uFlags);
void Spin_Acquire(SPINLOCK *pLock); //Only with interrupts off.
void Spin_Release(SPINLOCK *pLock);

namespace Scheduler {
	bool Initialize(BootStatusMsg bootStatusMsg);		//The running code becomes the boot thread.
	bool IsRunning(void);

	//A thread of the kernel, or of a process with the address space pDirectory. It starts in the kernel either way.
	//	Without bStart, it does not run until StartThread(): it can run on another CPU at once, before this returns.
	THREAD *CreateThread(const char *sName, void (*pEntry)(void *pArgument), void *pArgument, uint uStackSize,
		struct _tag_Process *pProcess = NULL, PAGEENTRY *pDirectory = NULL, bool bStart = true);
	void StartThread(THREAD *pThread);
	void ExitThread(void);		//Ends the current thread. Does not return. Someone else frees it with FreeThread().
	void FreeThread(THREAD *pThread); //Only after it ended.
	THREAD *Current(void);
	PERCPU *Cpu(void);			//The CPU that calls it.
	const PERCPU *GetCpu(uint uIndex);
	void SetFirstApicId(uint uApicId);
	uint CpuCount(void);		//The CPUs that run.
	bool IsFirstCpu(void);
	uint IdleTime(uint uIndex);	//Milliseconds that this CPU had nothing to run.

	//For Smp.cpp: gives the other CPU uIndex an idle thread and returns the top of its stack, 0 without memory. Then
	//	that CPU calls RunCpu(), which does not return.
	uintptr_t PrepareCpu(uint uIndex, uint uApicId);
	void RunCpu(void);

	//Continues the current thread on the first CPU, and keeps it there until UnpinFromFirstCpu(): for the BIOS calls, which only
	//	work there. With interrupts on, not in interrupt handlers on another CPU. Each one needs its own UnpinFromFirstCpu().
	void PinToFirstCpu(void);
	void UnpinFromFirstCpu(void);

	//Waits until the queue is woken after uSeen, or the time is up. Not in interrupt handlers.
	uint Wait(WAITQUEUE *pQueue, uint uSeen, uint uTimeout, bool bInterruptible);
	//Wakes only the threads of one process that wait for one address, see uWaitAddress.
	void WakeAddress(WAITQUEUE *pQueue, const struct _tag_Process *pProcess, uintptr_t uAddress);
	void WakeAll(WAITQUEUE *pQueue); //Also from interrupt handlers.
	bool CanWait(void);			//False in interrupt handlers, with interrupts off, or before Initialize().
	bool Sleep(uint uMilliseconds, bool bInterruptible); //False if CTRL+C ended it, only if bInterruptible.

	//Ends a wait of the thread that allows it, with WAKE_KILLED. For CTRL+C and to terminate a process. Also from interrupts.
	void Interrupt(THREAD *pThread);
	void Yield(void);			//Switches at the next safe point, if another thread is ready.
	void GiveWay(void);			//For a kernel thread with a lot to do, which nothing else interrupts: lets the threads run that are ready.

	//Waits until no other thread has the mutex. Does nothing where threads can not wait, like on the blue screen.
	void Lock(MUTEX *pMutex);
	void Unlock(MUTEX *pMutex);
	void AbandonAll(void);		//Gives back every mutex that this thread has, however often it was taken. For a process that crashes in a system call.

	bool SetThreadBase(uintptr_t uBase);	//Of the current thread. False if that can not be an address of a process.
	const byte *FpuState(THREAD *pThread);	//As FXSAVE stores it, of a thread that does not run and has bFpuUsed.
	void HandleFpuTrap(void);	//The "device not available" exception: an FPU or SSE instruction after a switch.

	//Writes every thread to the serial log: what it waits for and in which system call. Scroll Lock does this.
	void DumpThreads(void);

	//For the interrupt and system call handlers. Tick() for every millisecond on the first CPU, AlarmRang() for its alarm,
	//	and TickCpu() for the timer of another CPU.
	void EnterInterrupt(void);
	void LeaveInterrupt(void);
	void Tick(void);
	void AlarmRang(void);
	void SetAlarmTimer(void);	//On the first CPU, for the alarm that another CPU has set.
	void TickCpu(void);
	void ReturnToProcess(void);	//Switches if a thread waits. Only on the way back to a process.
}

extern "C" void SwitchTo(THREAD *pFrom, THREAD *pTo); //Exists in "Start.asm".

//Has the mutex from here to the end of the block.
class MutexGuard {
public:
	MutexGuard(MUTEX *pMutex) : pMutex(pMutex) { Scheduler::Lock(pMutex); }
	~MutexGuard() { Scheduler::Unlock(this->pMutex); }
private:
	MUTEX *pMutex;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
