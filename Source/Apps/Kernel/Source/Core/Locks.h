#ifndef _LOCKS_H_
#define _LOCKS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Atomic operations, and the lock for kernel data that other CPUs use too. See Documentation/Kernel/Multi-CPU-Kernel-Design.md.

    A KLOCK is a ticket lock: the CPUs get it in the order that they asked, so none starves. Taking it turns interrupts off
        (an interrupt handler on the same CPU could want it too), and giving it back restores them:

            const uint uFlags = KLock_Acquire(&gLock);
            ...
            KLock_Release(&gLock, uFlags);

    It checks what goes wrong, and stops the kernel (the blue screen) with the name of the lock, instead of hanging:
        - A CPU takes a lock that it has already: it can not be taken twice.
        - A CPU takes a lock of the same or a lower rank than one it holds. The ranks are in this file, and the rule is that the
            locks are taken in the order of their numbers, the lowest first. Two CPUs that take two locks in the other order
            would wait for each other for ever; with one order, that can not happen.
        - A lock is given back by another CPU, or not in the opposite order of taking.
        - A CPU waits for a lock for too long (KLOCK_SPIN_LIMIT): the owner is a CPU that does not give it back, and the
            message has that CPU and the address that took the lock.

    A thread must not wait (Scheduler::Wait, Sleep, Lock) with a KLOCK: interrupts are off, so it can not anyway.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Atomic operations on memory that several CPUs use. With the memory order of a lock: nothing moves across them.

inline uint AtomicAdd(volatile uint *pValue, uint uAdd)		//Returns the value from before.
{
	return __atomic_fetch_add(pValue, uAdd, __ATOMIC_SEQ_CST);
}

inline uint AtomicExchange(volatile uint *pValue, uint uNew) //Returns the value from before.
{
	return __atomic_exchange_n(pValue, uNew, __ATOMIC_SEQ_CST);
}

inline bool AtomicCompareExchange(volatile uint *pValue, uint uExpected, uint uNew) //True if it was uExpected, and now is uNew.
{
	return __atomic_compare_exchange_n(pValue, &uExpected, uNew, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
}

inline uint AtomicLoad(volatile const uint *pValue)
{
	return __atomic_load_n(pValue, __ATOMIC_ACQUIRE);
}

inline void AtomicStore(volatile uint *pValue, uint uNew)
{
	__atomic_store_n(pValue, uNew, __ATOMIC_RELEASE);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The order of the locks, outer first: a CPU that holds one can only take those below it in this list. Add the new ones here, at the place
//	where they belong. The gaps are for locks that come between.
#define LOCK_RANK_THREADS		10	//The list of all threads, in Scheduler.cpp.
//Planned, see the design: processes 20, files 30, disk cache 40, disks (IDE) 50, network 60, memory 70, console 80, log 90.

#define KLOCK_SPIN_LIMIT		(1u << 25)	//Rounds of waiting, about a second or more: a lock is held for microseconds.
#define KLOCK_HELD_MAX			8			//Locks that a CPU holds at the same time.
#define KLOCK_REGISTRY_MAX		32

typedef struct _tag_KLock {
	volatile uint uNext;		//The next ticket to give.
	volatile uint uServing;		//The ticket that has the lock.
	volatile uint uOwner;		//The CPU that has it, plus one. 0 if nobody.
	const void * volatile pCaller; //Where the owner took it.
	const char *sName;
	uint uRank;
	uint uAcquired;				//How often it was taken, and how often it had to wait, only for the statistics.
	uint uContended;
} KLOCK;

void KLock_Init(KLOCK *pLock, const char *sName, uint uRank);	//Before the first use, and it is entered in the list of KLock_Dump().
uint KLock_Acquire(KLOCK *pLock);					//Turns interrupts off, returns the flags for KLock_Release().
void KLock_Release(KLOCK *pLock, uint uFlags);
bool KLock_IsHeld(const KLOCK *pLock);				//By the CPU that calls it.
void KLock_Dump(void);								//The statistics of all locks to the serial log.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
