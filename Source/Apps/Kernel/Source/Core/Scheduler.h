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

    With more CPUs (see Smp.h), all threads run on all of them, kernel code too, but mostly only one CPU at a time is in the kernel:
        it has the big kernel lock (see Locks.h, Bkl). Interrupts, system calls and faults take it, a thread that waits or is
        switched gives it back and takes it again when it runs, and a process runs its own code without it. So the kernel works
        as with one CPU: turning interrupts off keeps interrupt handlers out of this CPU, the lock keeps the other CPUs out.

        The system calls for files and disks do not take the kernel lock, see SysCall_Handler(). They have gStorageLock, a MUTEX. So the
        functions here work without the kernel lock: the scheduler has a lock of its own for all of its data, also the wait
        queues and mutexes. Only CreateThread() and FreeThread() need the kernel lock.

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

typedef struct _tag_Wait_Queue {
	volatile uint uGeneration;	//Counts the wakes.
	struct _tag_Thread *pFirst;	//The threads that wait.
} WAITQUEUE;

typedef struct _tag_Thread {
	uintptr_t uStack;				//Saved while it does not run. Must be first, SwitchTo() in "Start.asm" uses it.
	uint uId;					//Unique, counts up from 1.
	const char *sName;
	struct _tag_Process *pProcess; //NULL for the threads of the kernel.
	struct _tag_Thread *pNextInProcess;
	uintptr_t uStartAddress;			//Where a thread of a process starts in user mode, and its stack. See Loader.cpp.
	uintptr_t uStartArgument;
	uintptr_t uStartStack;
	int iExitCode;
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
	bool bPinned;				//It may only run on the first CPU: a BIOS call, see PinToFirstCpu().
	uint uCpu;					//The CPU that runs it, or ran it last.

	uint uSysCall;				//The system call it is in, NO_SYSCALL if none. For DumpThreads().
	uint uFileError;			//SFSERROR_* of its last call for a file, see FileManager::LastError().
	ui64 uCpuMicroseconds;		//Microseconds it has run: slices are shorter than a millisecond, so whole milliseconds would lose most of it.
	ui64 uRunStartMicroseconds;	//GetMicroseconds() when it started running this time.

	bool bFpuUsed;				//Fpu holds its state, unless it runs and has used the FPU since.
	byte Fpu[512 + 16];			//FXSAVE, at the first address in it that can be divided by 16.
} THREAD;

typedef struct _tag_Per_Cpu {
	uint uIndex;				//0 for the first CPU, the one that runs the kernel.
	uint uApicId;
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

//For code that waits while it uses something that other threads must not use meanwhile. The thread that has it can
//	take it again, it is free once it gave it back as often.
typedef struct _tag_Mutex {
	struct _tag_Thread * volatile pOwner;
	struct _tag_Thread *pNextOwner;	//Gets it from the next Unlock(): it has waited for too long.
	volatile bool bWaking;			//A thread was woken for it, and did not try to take it yet.
	uint uDepth;
	WAITQUEUE Queue;
} MUTEX;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint Irq_Save(void);			//Turns interrupts off, returns the flags to give to Irq_Restore().
void Irq_Restore(uint uFlags);
void Spin_Acquire(SPINLOCK *pLock); //Only with interrupts off.
void Spin_Release(SPINLOCK *pLock);

namespace Scheduler {
	bool Initialize(BootStatusMsg bootStatusMsg);		//The running code becomes the boot thread.
	bool IsRunning(void);

	//A thread of the kernel, or of a process with the address space pDirectory. It starts in the kernel either way.
	THREAD *CreateThread(const char *sName, void (*pEntry)(void *pArgument), void *pArgument, uint uStackSize,
		struct _tag_Process *pProcess = NULL, PAGEENTRY *pDirectory = NULL);
	void ExitThread(void);		//Ends the current thread. Does not return. Someone else frees it with FreeThread().
	void FreeThread(THREAD *pThread); //Only after it ended.
	THREAD *Current(void);
	PERCPU *Cpu(void);			//The CPU that calls it.
	const PERCPU *GetCpu(uint uIndex);
	uint CpuCount(void);		//The CPUs that run.
	bool IsFirstCpu(void);
	uint IdleTime(uint uIndex);	//Milliseconds that this CPU had nothing to run.

	//For Smp.cpp: gives the other CPU uIndex an idle thread and returns the top of its stack, 0 without memory. Then
	//	that CPU calls RunCpu(), which does not return.
	uintptr_t PrepareCpu(uint uIndex, uint uApicId);
	void RunCpu(void);

	//Continues the current thread on the first CPU, and keeps it there until UnpinFromFirstCpu(): for the BIOS calls, which only
	//	work there. With interrupts on, not in interrupt handlers on another CPU.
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

	//Waits until no other thread has the mutex. Does nothing where threads can not wait, like on the blue screen.
	void Lock(MUTEX *pMutex);
	void Unlock(MUTEX *pMutex);
	void Abandon(MUTEX *pMutex);	//Gives it back, however often it was taken, if this thread has it. When a process exits.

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
