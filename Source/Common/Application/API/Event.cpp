////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_EVENT_CPP_
#define _API_EVENT_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    An Event changes its state with atomic instructions like a Mutex, and only asks the kernel when a thread has to
        wait, or may be waiting. See Mutex.cpp.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../STDLib.H"
#include "../../String.H"
#include "../../sprintf.H"
#include "Event.h"
#include "Threads.h"
#include "Time.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Event::Set(void)
{
	if(AtomicSwap(&this->uState, 1) == 2)
	{
		SysCall(SYS_THREAD_WAKE, (uintptr_t)&this->uState);
	}
}

void Event::Reset(void)
{
	(void)AtomicCompareSwap(&this->uState, 1, 0); //If it is 2, it is reset already.
}

bool Event::IsSet(void)
{
	return this->uState == 1;
}

bool Event::Wait(uint uTimeout)
{
	const uint uStart = GetTickCount();
	for(;;)
	{
		const uint uWas = this->uState;
		if(uWas == 1)
		{
			return true;
		}
		if(uWas == 0 && AtomicCompareSwap(&this->uState, 0, 2) != 0)
		{
			continue; //It changed meanwhile.
		}

		uint uLeft = WAIT_FOREVER;
		if(uTimeout != WAIT_FOREVER)
		{
			const uint uPassed = GetTickCount() - uStart;
			if(uPassed >= uTimeout)
			{
				return false;
			}
			uLeft = uTimeout - uPassed;
		}
		if(SysCall(SYS_THREAD_WAITON, (uintptr_t)&this->uState, 2, uLeft) == WAITON_INTERRUPTED)
		{
			return this->uState == 1;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
