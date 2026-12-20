////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GAME_WORKERPOOL_H_
#define _GAME_WORKERPOOL_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    WorkerPool: splits work over all CPUs, like the lines of a picture. Run() calls a function for every number from 0
        to iCount - 1, on all CPUs at once, and returns when all of them are done:

            static void DrawBand(void *pContext, int iBand) { ((Scene *)pContext)->Draw(iBand); }
            ...
            this->Workers.Run(DrawBand, this, 16);

    The function runs in several threads at the same time: each number may only change what belongs to it, and it can not
        use the forms. Make about four times as many parts as there are CPUs, then a slow part does not hold up the others.
    The threads start with the first Run() and wait in between. One thread at a time may call Run().
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define WORKERS_MAX		15	//Besides the thread that calls Run().

typedef void (*WORKPROC)(void *pContext, int iPart);

class WorkerPool {
public:
	WorkerPool(void);
	~WorkerPool(void);

	void SetThreads(int iThreads);		//How many CPUs to use from the next Run() on. 0 is all of them, the default.
	int Threads(void);
	void Run(WORKPROC pProc, void *pContext, int iCount);

private:
	struct WORKER {
		WorkerPool *pPool;
		uint uRound;					//The first round that it takes part in.
		uint uThread;
	};

	//Not copied: the threads belong to one object.
	WorkerPool(const WorkerPool &);
	WorkerPool &operator=(const WorkerPool &);

	static int WorkerThread(void *pArgument);
	void Work(void);					//Takes parts until there are none left.
	void Start(int iWorkers);

	WORKER Workers[WORKERS_MAX];
	int iWorkers;						//Those that are running.
	int iThreads;

	WORKPROC pProc;						//The work of this Run().
	void *pContext;
	uint uCount;
	volatile uint uNext;				//The next part.
	volatile uint uBusy;				//The workers that are not done.
	int iHelpers;						//How many workers take parts in this round, the others only look in.
	uint uRound;						//Counts each Run() that uses the workers.
	Event Go[2];						//One call starts them all. They take turns: the next round waits for the other one.
	Event Done;							//The last worker is done.
	volatile bool bStop;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
