////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_MUTEX_CPP_
#define _API_MUTEX_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    A Mutex changes its state with atomic instructions, so that the threads on the other CPUs see it at once. Only a
        thread that has to wait asks the kernel (SYS_THREAD_WAITON), and only when a thread may be waiting is it woken
        (SYS_THREAD_WAKE). Each system call moves the thread to the first CPU for a moment, see Scheduler.h in the
        kernel, which is why the calls are avoided when nobody waits.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../STDLib.H"
#include "../../String.H"
#include "../../sprintf.H"
#include "Mutex.h"
#include "Threads.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

/*
    A mutex in three states, from "Futexes Are Tricky" by Ulrich Drepper. A thread that finds it locked sets it to 2,
        so the thread that unlocks it knows to wake the others. One of them gets it, the rest set it to 2 again and
        wait on.
*/

void Mutex::Lock(void)
{
	uint uWas = AtomicCompareSwap(&this->uState, 0, 1);
	if(uWas == 0)
	{
		return;
	}
	if(uWas != 2)
	{
		uWas = AtomicSwap(&this->uState, 2);
	}
	while(uWas != 0)
	{
		//Returns at once if it is not 2 anymore. CTRL+C also ends the wait, then this waits again.
		SysCall(SYS_THREAD_WAITON, (uintptr_t)&this->uState, 2, WAIT_FOREVER);
		uWas = AtomicSwap(&this->uState, 2);
	}
}

bool Mutex::TryLock(void)
{
	return AtomicCompareSwap(&this->uState, 0, 1) == 0;
}

void Mutex::Unlock(void)
{
	if(AtomicSwap(&this->uState, 0) == 2)
	{
		SysCall(SYS_THREAD_WAKE, (uintptr_t)&this->uState);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
