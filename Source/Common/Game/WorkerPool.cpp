////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GAME_WORKERPOOL_CPP_
#define _GAME_WORKERPOOL_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of WorkerPool.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "WorkerPool.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SPIN_LOOKS	2000

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

WorkerPool::WorkerPool(void)
{
	memset(this->Workers, 0, sizeof(this->Workers));
	memset(&this->Done, 0, sizeof(this->Done));
	this->iWorkers = 0;
	this->iThreads = 0;
	this->uNext = 0;
	this->uBusy = 0;
	this->bStop = false;
}

//Ends the threads and waits for them, because they use this object.
WorkerPool::~WorkerPool(void)
{
	this->bStop = true;
	for(int iWorker = 0; iWorker < this->iWorkers; iWorker++)
	{
		this->Workers[iWorker].Go.Set();
	}
	for(int iWorker = 0; iWorker < this->iWorkers; iWorker++)
	{
		while(WaitThread(this->Workers[iWorker].uThread, WAIT_FOREVER, NULL) == PROGRAM_RUNNING)
		{
			YieldThread(); //CTRL+C ended the wait, but the thread still uses this object.
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void WorkerPool::SetThreads(int iThreads)
{
	this->iThreads = iThreads;
}

//How many threads work on a Run(), with the one that calls it.
int WorkerPool::Threads(void)
{
	const int iThreads = (this->iThreads > 0) ? this->iThreads : (int)GetCpuCount();
	return (iThreads > WORKERS_MAX + 1) ? WORKERS_MAX + 1 : iThreads;
}

//Starts threads until there are iWorkers of them. Those that are there already are used again.
void WorkerPool::Start(int iWorkers)
{
	while(this->iWorkers < iWorkers)
	{
		WORKER *pWorker = &this->Workers[this->iWorkers];
		pWorker->pPool = this;
		if(!CreateThread(WorkerThread, pWorker, &pWorker->uThread))
		{
			break; //The others do the work.
		}
		this->iWorkers++;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//What each thread does: wait for Go, help with the parts, and tell Run() when it was the last one to finish.
int WorkerPool::WorkerThread(void *pArgument)
{
	WORKER *pWorker = (WORKER *)pArgument;
	WorkerPool *pPool = pWorker->pPool;
	for(;;)
	{
		while(!pWorker->Go.Wait())
		{
			YieldThread(); //CTRL+C: the program ends soon.
		}
		if(pPool->bStop)
		{
			return 0;
		}
		pWorker->Go.Reset();
		pPool->Work();
		if(AtomicAdd(&pPool->uBusy, (uint)-1) == 1)
		{
			pPool->Done.Set();
		}
	}
}

//Takes the next part and does it, until there are none left. All threads do this at once, AtomicAdd() gives each part to one.
void WorkerPool::Work(void)
{
	for(;;)
	{
		const uint uPart = AtomicAdd(&this->uNext, 1);
		if(uPart >= this->uCount)
		{
			return;
		}
		this->pProc(this->pContext, (int)uPart);
	}
}

//Wakes as many workers as the parts need, works along with them, and waits until they are all done.
void WorkerPool::Run(WORKPROC pProc, void *pContext, int iCount)
{
	if(iCount <= 0)
	{
		return;
	}
	int iHelpers = this->Threads() - 1;
	iHelpers = (iHelpers > iCount - 1) ? iCount - 1 : iHelpers;
	this->Start(iHelpers);
	iHelpers = (iHelpers > this->iWorkers) ? this->iWorkers : iHelpers;

	this->pProc = pProc;
	this->pContext = pContext;
	this->uCount = (uint)iCount;
	this->uNext = 0;
	this->uBusy = (uint)iHelpers;
	this->Done.Reset();
	for(int iWorker = 0; iWorker < iHelpers; iWorker++)
	{
		this->Workers[iWorker].Go.Set();
	}

	this->Work();
	//The others are usually done within microseconds too: look for a moment, before asking the kernel to wait.
	for(int iLook = 0; iLook < SPIN_LOOKS && iHelpers > 0 && !this->Done.IsSet(); iLook++)
	{
		__asm__ __volatile__ ("pause");
	}
	while(iHelpers > 0 && !this->Done.Wait())
	{
		YieldThread(); //CTRL+C: the workers still have to finish, they use what the caller may free.
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
