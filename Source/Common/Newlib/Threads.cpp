////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Threads in newlib: what each thread has for itself, like errno and the buffer of strtok(), and the locks that it uses for what they share, like
        the list of open streams.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Platform.h"
#include <stdio.h>
#include <sys/lock.h>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void *AllocateAligned(size_t uAlignment, size_t uBytes);	//Heap.h

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static Newlib::THREADRECORD gFirstRecord;	//Of the thread that the kernel started. newlib already has a _reent for that one.

//For a thread of CreateThread(), when WaitThread() has seen its end.
static void FreeRecord(void *pData)
{
	Newlib::FreeThreadRecord((Newlib::THREADRECORD *)pData);
}

//Not with calloc(): without memory, that sets errno, which would come here again.
Newlib::THREADRECORD *Newlib::NewThreadRecord(void)
{
	THREADRECORD *pRecord = (THREADRECORD *)AllocateAligned(16, sizeof(THREADRECORD));
	if(pRecord)
	{
		memset(pRecord, 0, sizeof(*pRecord));
		_REENT_INIT_PTR(&pRecord->Reent);
	}
	return pRecord;
}

void Newlib::FreeThreadRecord(THREADRECORD *pRecord)
{
	_reclaim_reent(&pRecord->Reent);
	free(pRecord);
}

Newlib::THREADRECORD *Newlib::ThisThread(void)
{
	const uintptr_t uStack = (uintptr_t)__builtin_frame_address(0);
	if(uStack >= PROCESS_LIMIT_ADDRESS - PROCESS_STACK_MAX && uStack < PROCESS_LIMIT_ADDRESS)
	{
		return &gFirstRecord;
	}
	THREADRECORD *pRecord = (THREADRECORD *)GetThreadData();
	if(!pRecord)
	{
		pRecord = NewThreadRecord();
		if(pRecord)
		{
			SetThreadData(pRecord, FreeRecord);
		}
	}
	return pRecord;
}

//Everything in newlib gets its errno and the like from here. The first thread has the one that newlib starts with.
extern "C" struct _reent *__getreent(void)
{
	Newlib::THREADRECORD *pRecord = Newlib::ThisThread();
	return (pRecord && pRecord != &gFirstRecord) ? &pRecord->Reent : _impure_ptr;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A thread can lock it again while it has it.
struct __lock {
	Mutex Lock;
	struct _reent *volatile pOwner;	//Each thread has its own, so it also says which thread it is.
	uint uCount;
};

//These have to be there for newlib. A lock starts as zeros.
struct __lock __lock___sfp_recursive_mutex;
struct __lock __lock___atexit_recursive_mutex;
struct __lock __lock___at_quick_exit_mutex;
struct __lock __lock___malloc_recursive_mutex;
struct __lock __lock___env_recursive_mutex;
struct __lock __lock___tz_mutex;
struct __lock __lock___dd_hash_mutex;
struct __lock __lock___arc4random_mutex;

//Without memory it stays NULL: then nothing waits for it, which only matters with several threads.
void __retarget_lock_init_recursive(_LOCK_T *ppLock)
{
	*ppLock = (_LOCK_T)calloc(1, sizeof(struct __lock));
}

void __retarget_lock_close_recursive(_LOCK_T pLock)
{
	free(pLock);
}

void __retarget_lock_acquire_recursive(_LOCK_T pLock)
{
	struct _reent *pThis = __getreent();
	if(!pLock)
	{
		return;
	}
	if(pLock->pOwner != pThis)
	{
		pLock->Lock.Lock();
		pLock->pOwner = pThis;
	}
	pLock->uCount++;
}

int __retarget_lock_try_acquire_recursive(_LOCK_T pLock)
{
	struct _reent *pThis = __getreent();
	if(!pLock)
	{
		return 1;
	}
	if(pLock->pOwner != pThis)
	{
		if(!pLock->Lock.TryLock())
		{
			return 0;
		}
		pLock->pOwner = pThis;
	}
	pLock->uCount++;
	return 1;
}

void __retarget_lock_release_recursive(_LOCK_T pLock)
{
	if(pLock && --pLock->uCount == 0)
	{
		pLock->pOwner = NULL;
		pLock->Lock.Unlock();
	}
}

//A stream has a lock too, which stdio.h lets an application use for more than one call.
void flockfile(FILE *pStream)
{
	if(!(pStream->_flags & __SSTR))
	{
		__lock_acquire_recursive(pStream->_lock);
	}
}

int ftrylockfile(FILE *pStream)
{
	return ((pStream->_flags & __SSTR) || __lock_try_acquire_recursive(pStream->_lock)) ? 0 : -1;
}

void funlockfile(FILE *pStream)
{
	if(!(pStream->_flags & __SSTR))
	{
		__lock_release_recursive(pStream->_lock);
	}
}

//The others are the same: nothing in newlib counts on waiting for itself.
void __retarget_lock_init(_LOCK_T *ppLock)
{
	__retarget_lock_init_recursive(ppLock);
}

void __retarget_lock_close(_LOCK_T pLock)
{
	__retarget_lock_close_recursive(pLock);
}

void __retarget_lock_acquire(_LOCK_T pLock)
{
	__retarget_lock_acquire_recursive(pLock);
}

int __retarget_lock_try_acquire(_LOCK_T pLock)
{
	return __retarget_lock_try_acquire_recursive(pLock);
}

void __retarget_lock_release(_LOCK_T pLock)
{
	__retarget_lock_release_recursive(pLock);
}
