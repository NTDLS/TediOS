////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The mutexes of SQLite, with Mutex of TediOS. SQLite asks for them with TediosMutexMethods(), see SQLite.c. SQLite wants
        recursive ones: the thread that has one can lock it again, and it is free after as many unlocks. Mutex itself is not, so this
        counts. The static ones are global and zero, which is unlocked, so they need no constructor.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../Application/API.h"
#include "sqlite3.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define STATIC_MUTEXES	(SQLITE_MUTEX_STATIC_VFS3 - SQLITE_MUTEX_STATIC_MAIN + 1)

struct sqlite3_mutex {
	Mutex Lock;
	volatile uint uOwner;	//GetThreadId() + 1 of the thread that has it, 0 if none.
	uint uCount;			//How often that thread locked it.
	bool bStatic;
};

static sqlite3_mutex gStatic[STATIC_MUTEXES];

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static int Init(void)
{
	return SQLITE_OK;
}

static int End(void)
{
	return SQLITE_OK;
}

//SQLITE_MUTEX_FAST and SQLITE_MUTEX_RECURSIVE are new, the others are the same each time.
static sqlite3_mutex *Alloc(int iType)
{
	if(iType >= SQLITE_MUTEX_STATIC_MAIN && iType <= SQLITE_MUTEX_STATIC_VFS3)
	{
		return &gStatic[iType - SQLITE_MUTEX_STATIC_MAIN];
	}
	sqlite3_mutex *pMutex = (sqlite3_mutex *)calloc(1, sizeof(sqlite3_mutex));
	return pMutex;
}

static void Free(sqlite3_mutex *pMutex)
{
	if(!pMutex->bStatic && (pMutex < gStatic || pMutex >= gStatic + STATIC_MUTEXES))
	{
		free(pMutex);
	}
}

static void Enter(sqlite3_mutex *pMutex)
{
	const uint uMe = GetThreadId() + 1;
	if(pMutex->uOwner != uMe)
	{
		pMutex->Lock.Lock();
		pMutex->uOwner = uMe;
	}
	pMutex->uCount++;
}

static int Try(sqlite3_mutex *pMutex)
{
	const uint uMe = GetThreadId() + 1;
	if(pMutex->uOwner != uMe)
	{
		if(!pMutex->Lock.TryLock())
		{
			return SQLITE_BUSY;
		}
		pMutex->uOwner = uMe;
	}
	pMutex->uCount++;
	return SQLITE_OK;
}

static void Leave(sqlite3_mutex *pMutex)
{
	if(--pMutex->uCount == 0)
	{
		pMutex->uOwner = 0;
		pMutex->Lock.Unlock();
	}
}

//Only for assert(), which is off.
static int Held(sqlite3_mutex *pMutex)
{
	return pMutex->uOwner == GetThreadId() + 1;
}

static int NotHeld(sqlite3_mutex *pMutex)
{
	return !Held(pMutex);
}

extern "C" const sqlite3_mutex_methods *TediosMutexMethods(void)
{
	static const sqlite3_mutex_methods Methods = { Init, End, Alloc, Free, Enter, Try, Leave, Held, NotHeld };
	return &Methods;
}
