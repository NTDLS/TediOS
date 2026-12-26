////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The threads of POSIX, pthread.h, with those of TediOS. The C++ library uses them too: std::thread, std::mutex and the others, and thread_local.

    All that waits does it like Mutex.cpp: a number says whether threads may wait for it, and the kernel is only asked when one has to wait or to be woken.
        SYS_THREAD_WAKE wakes all that wait for a number, so each one looks again whether it can go on.
    There is no pthread_cancel(): TediOS can not end another thread, which would leave its locks behind.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Platform.h"
#include <sched.h>
#include <stdio.h>

using Newlib::THREADRECORD;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define DEFAULT_STACK_SIZE	(1024 * 1024)

static Mutex gThreadsLock;
static THREADRECORD *gThreads;		//Those of pthread_create() that nothing has waited for yet.

//From Start.cpp of the application, NULL if there is nothing to do.
extern "C" {
	void (*__before_first_thread)(void);
}

static Mutex gKeysLock;
static struct {
	bool bUsed;
	uint uUses;						//How often it was made.
	void (*pDestructor)(void *);
} gKeys[PTHREAD_KEYS_MAX];

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Milliseconds until a point in time, 0 if that has passed. At least as long as asked for.
static uint TimeLeft(clockid_t uClock, const struct timespec *pTime)
{
	struct timespec Now;
	clock_gettime((uClock == CLOCK_MONOTONIC) ? CLOCK_MONOTONIC : CLOCK_REALTIME, &Now);
	const long long iSeconds = (long long)pTime->tv_sec - Now.tv_sec;
	if(iSeconds < 0)
	{
		return 0;
	}
	if(iSeconds > 1000000)
	{
		return 1000000000; //Who waits looks at the time again after that.
	}
	const long long iNanoseconds = iSeconds * 1000000000 + pTime->tv_nsec - Now.tv_nsec;
	return (iNanoseconds > 0) ? (uint)((iNanoseconds + 999999) / 1000000) : 0;
}

//Waits until the number is not uExpected anymore and the thread was woken, or the time is up. It can also return earlier.
static void WaitOn(volatile __uint32_t *pNumber, uint uExpected, uint uTimeout)
{
	if(SysCall(SYS_THREAD_WAITON, (uintptr_t)pNumber, uExpected, uTimeout) == WAITON_INTERRUPTED)
	{
		(void)Newlib::CheckBreak();
	}
}

static void WakeAll(volatile __uint32_t *pNumber)
{
	SysCall(SYS_THREAD_WAKE, (uintptr_t)pNumber);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

pthread_t pthread_self(void)
{
	THREADRECORD *pRecord = Newlib::ThisThread();
	if(!pRecord)
	{
		return GetThreadId();
	}
	if(!pRecord->uId)
	{
		pRecord->uId = GetThreadId();
	}
	return pRecord->uId;
}

int pthread_equal(pthread_t uFirst, pthread_t uSecond)
{
	return uFirst == uSecond;
}

//What a thread does at its end: pthread_cleanup_push(), and the destructors of the keys, which are those of thread_local too.
static void EndThread(THREADRECORD *pRecord)
{
	while(pRecord->pCleanup)
	{
		struct _pthread_cleanup_context *pContext = pRecord->pCleanup;
		pRecord->pCleanup = pContext->_previous;
		pContext->_routine(pContext->_arg);
	}
	bool bAgain = true; //A destructor can set values again.
	for(uint uRound = 0; bAgain && uRound < PTHREAD_DESTRUCTOR_ITERATIONS; uRound++)
	{
		bAgain = false;
		for(uint uKey = 0; uKey < PTHREAD_KEYS_MAX; uKey++)
		{
			void *pValue = pRecord->pValues[uKey];
			if(!pValue)
			{
				continue;
			}
			gKeysLock.Lock();
			void (*pDestructor)(void *) = (gKeys[uKey].bUsed && gKeys[uKey].uUses == pRecord->uKeyUses[uKey]) ? gKeys[uKey].pDestructor : NULL;
			gKeysLock.Unlock();
			pRecord->pValues[uKey] = NULL;
			if(pDestructor)
			{
				pDestructor(pValue);
				bAgain = true;
			}
		}
	}
}

static int RunThread(void *pArgument)
{
	THREADRECORD *pRecord = (THREADRECORD *)pArgument;
	SetThreadData(pRecord); //pthread_join() frees it, not WaitThread().
	pRecord->uId = GetThreadId();
	pRecord->pArgument = pRecord->pStart(pRecord->pArgument);
	EndThread(pRecord);
	pRecord->bEnding = true;
	return 0;
}

//Waits for the end of a thread that is not in the list anymore, and frees all of it.
static void *FinishThread(THREADRECORD *pRecord, uint uId)
{
	while(WaitThread(uId, WAIT_FOREVER, NULL) == PROCESS_RUNNING)
	{
		(void)Newlib::CheckBreak();
	}
	void *pResult = pRecord->pArgument;
	Newlib::FreeThreadRecord(pRecord);
	return pResult;
}

//A thread can not free its own stack, so the next one that is made does it for those that are detached and have ended.
static void FreeDetached(void)
{
	THREADRECORD *pEnded = NULL;
	gThreadsLock.Lock();
	THREADRECORD **ppLink = &gThreads;
	while(*ppLink)
	{
		THREADRECORD *pRecord = *ppLink;
		if(pRecord->bDetached && pRecord->bEnding)
		{
			*ppLink = pRecord->pNext;
			pRecord->pNext = pEnded;
			pEnded = pRecord;
		}
		else{
			ppLink = &pRecord->pNext;
		}
	}
	gThreadsLock.Unlock();
	while(pEnded)
	{
		THREADRECORD *pRecord = pEnded;
		pEnded = pRecord->pNext;
		FinishThread(pRecord, pRecord->uId);
	}
}

int pthread_create(pthread_t *pId, const pthread_attr_t *pAttributes, void *(*pStart)(void *), void *pArgument)
{
	FreeDetached();
	THREADRECORD *pRecord = Newlib::NewThreadRecord();
	if(!pRecord)
	{
		return EAGAIN;
	}
	pRecord->pStart = pStart;
	pRecord->pArgument = pArgument;
	pRecord->bDetached = (pAttributes && pAttributes->detachstate == PTHREAD_CREATE_DETACHED);

	//With the lock, so that it is in the list before anything can ask for it.
	MutexGuard Guard(&gThreadsLock);
	if(__before_first_thread)
	{
		__before_first_thread();
		__before_first_thread = NULL;
	}
	uint uId;
	if(!CreateThread(RunThread, pRecord, &uId, (uint)(pAttributes ? pAttributes->stacksize : DEFAULT_STACK_SIZE)))
	{
		Newlib::FreeThreadRecord(pRecord);
		return EAGAIN;
	}
	pRecord->uId = uId;
	pRecord->pNext = gThreads;
	gThreads = pRecord;
	*pId = uId;
	return 0;
}

int pthread_join(pthread_t uId, void **ppResult)
{
	if(uId == pthread_self())
	{
		return EDEADLK;
	}
	gThreadsLock.Lock();
	THREADRECORD **ppLink = &gThreads;
	while(*ppLink && (*ppLink)->uId != uId)
	{
		ppLink = &(*ppLink)->pNext;
	}
	THREADRECORD *pRecord = *ppLink;
	const bool bDetached = pRecord && pRecord->bDetached;
	if(pRecord && !bDetached)
	{
		*ppLink = pRecord->pNext;
	}
	gThreadsLock.Unlock();
	if(!pRecord || bDetached)
	{
		return pRecord ? EINVAL : ESRCH;
	}
	void *pResult = FinishThread(pRecord, uId);
	if(ppResult)
	{
		*ppResult = pResult;
	}
	return 0;
}

int pthread_detach(pthread_t uId)
{
	MutexGuard Guard(&gThreadsLock);
	for(THREADRECORD *pRecord = gThreads; pRecord; pRecord = pRecord->pNext)
	{
		if(pRecord->uId == uId)
		{
			if(pRecord->bDetached)
			{
				return EINVAL;
			}
			pRecord->bDetached = true;
			return 0;
		}
	}
	return ESRCH;
}

//From the first thread, the process goes on until all others have ended.
void pthread_exit(void *pResult)
{
	THREADRECORD *pRecord = Newlib::ThisThread();
	if(pRecord && pRecord->pStart)
	{
		pRecord->pArgument = pResult;
		EndThread(pRecord);
		pRecord->bEnding = true;
		ExitThread(0);
	}
	if(pRecord)
	{
		EndThread(pRecord);
	}
	for(;;)
	{
		gThreadsLock.Lock();
		THREADRECORD *pOther = gThreads;
		if(pOther)
		{
			gThreads = pOther->pNext;
		}
		gThreadsLock.Unlock();
		if(!pOther)
		{
			exit(0);
		}
		FinishThread(pOther, pOther->uId);
	}
}

int pthread_cancel(pthread_t)
{
	return ENOSYS;
}

int pthread_setcancelstate(int, int *pOld)
{
	if(pOld)
	{
		*pOld = PTHREAD_CANCEL_DISABLE;
	}
	return 0;
}

int pthread_setcanceltype(int, int *pOld)
{
	if(pOld)
	{
		*pOld = PTHREAD_CANCEL_DEFERRED;
	}
	return 0;
}

void pthread_testcancel(void)
{
}

//There is no fork().
int pthread_atfork(void (*)(void), void (*)(void), void (*)(void))
{
	return 0;
}

int pthread_getconcurrency(void)
{
	return 0;
}

int pthread_setconcurrency(int)
{
	return 0;
}

void pthread_yield(void)
{
	YieldThread();
}

int sched_yield(void)
{
	YieldThread();
	return 0;
}

int pthread_setname_np(pthread_t, const char *)
{
	return 0;
}

int pthread_getname_np(pthread_t, char *sOut, size_t uSize)
{
	if(uSize)
	{
		*sOut = '\0';
	}
	return 0;
}

void _pthread_cleanup_push(struct _pthread_cleanup_context *pContext, void (*pRoutine)(void *), void *pArgument)
{
	THREADRECORD *pRecord = Newlib::ThisThread();
	pContext->_routine = pRoutine;
	pContext->_arg = pArgument;
	if(pRecord)
	{
		pContext->_previous = pRecord->pCleanup;
		pRecord->pCleanup = pContext;
	}
}

void _pthread_cleanup_pop(struct _pthread_cleanup_context *pContext, int iExecute)
{
	THREADRECORD *pRecord = Newlib::ThisThread();
	if(pRecord)
	{
		pRecord->pCleanup = pContext->_previous;
	}
	if(iExecute)
	{
		pContext->_routine(pContext->_arg);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int pthread_attr_init(pthread_attr_t *pAttributes)
{
	memset(pAttributes, 0, sizeof(*pAttributes));
	pAttributes->stacksize = DEFAULT_STACK_SIZE;
	return 0;
}

int pthread_attr_destroy(pthread_attr_t *)
{
	return 0;
}

int pthread_attr_setstacksize(pthread_attr_t *pAttributes, size_t uSize)
{
	if(uSize < PTHREAD_STACK_MIN || uSize > 0x40000000)
	{
		return EINVAL;
	}
	pAttributes->stacksize = uSize;
	return 0;
}

int pthread_attr_getstacksize(const pthread_attr_t *pAttributes, size_t *pSize)
{
	*pSize = pAttributes->stacksize;
	return 0;
}

int pthread_attr_setdetachstate(pthread_attr_t *pAttributes, int iState)
{
	if(iState != PTHREAD_CREATE_JOINABLE && iState != PTHREAD_CREATE_DETACHED)
	{
		return EINVAL;
	}
	pAttributes->detachstate = iState;
	return 0;
}

int pthread_attr_getdetachstate(const pthread_attr_t *pAttributes, int *pState)
{
	*pState = pAttributes->detachstate;
	return 0;
}

int pthread_attr_setschedparam(pthread_attr_t *pAttributes, const struct sched_param *pParameters)
{
	pAttributes->schedparam = *pParameters;
	return 0;
}

int pthread_attr_getschedparam(const pthread_attr_t *pAttributes, struct sched_param *pParameters)
{
	*pParameters = pAttributes->schedparam;
	return 0;
}

int pthread_attr_setguardsize(pthread_attr_t *, size_t)
{
	return 0;
}

int pthread_attr_getguardsize(const pthread_attr_t *, size_t *pSize)
{
	*pSize = 0;
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int pthread_mutexattr_init(pthread_mutexattr_t *pAttributes)
{
	pAttributes->type = PTHREAD_MUTEX_DEFAULT;
	return 0;
}

int pthread_mutexattr_destroy(pthread_mutexattr_t *)
{
	return 0;
}

int pthread_mutexattr_settype(pthread_mutexattr_t *pAttributes, int iType)
{
	if(iType < PTHREAD_MUTEX_NORMAL || iType > PTHREAD_MUTEX_ERRORCHECK)
	{
		return EINVAL;
	}
	pAttributes->type = iType;
	return 0;
}

int pthread_mutexattr_gettype(const pthread_mutexattr_t *pAttributes, int *pType)
{
	*pType = pAttributes->type;
	return 0;
}

//Processes share no memory with locks in it.
int pthread_mutexattr_setpshared(pthread_mutexattr_t *, int iShared)
{
	return (iShared == PTHREAD_PROCESS_PRIVATE) ? 0 : ENOTSUP;
}

int pthread_mutexattr_getpshared(const pthread_mutexattr_t *, int *pShared)
{
	*pShared = PTHREAD_PROCESS_PRIVATE;
	return 0;
}

int pthread_mutex_init(pthread_mutex_t *pMutex, const pthread_mutexattr_t *pAttributes)
{
	memset(pMutex, 0, sizeof(*pMutex));
	pMutex->type = pAttributes ? pAttributes->type : PTHREAD_MUTEX_DEFAULT;
	return 0;
}

int pthread_mutex_destroy(pthread_mutex_t *pMutex)
{
	return pMutex->state ? EBUSY : 0;
}

//Without a time it waits forever.
static int LockMutex(pthread_mutex_t *pMutex, clockid_t uClock, const struct timespec *pTime)
{
	const pthread_t uThis = (pMutex->type == PTHREAD_MUTEX_NORMAL) ? 0 : pthread_self();
	if(uThis && pMutex->owner == uThis)
	{
		if(pMutex->type == PTHREAD_MUTEX_ERRORCHECK)
		{
			return EDEADLK;
		}
		pMutex->count++;
		return 0;
	}
	uint uWas = AtomicCompareSwap(&pMutex->state, 0, 1);
	if(uWas == 1)
	{
		uWas = AtomicSwap(&pMutex->state, 2);
	}
	while(uWas != 0)
	{
		uint uLeft = WAIT_FOREVER;
		if(pTime)
		{
			if(pTime->tv_nsec < 0 || pTime->tv_nsec >= 1000000000)
			{
				return EINVAL;
			}
			uLeft = TimeLeft(uClock, pTime);
			if(!uLeft)
			{
				return ETIMEDOUT;
			}
		}
		WaitOn(&pMutex->state, 2, uLeft);
		uWas = AtomicSwap(&pMutex->state, 2);
	}
	pMutex->owner = uThis;
	pMutex->count = 1;
	return 0;
}

int pthread_mutex_lock(pthread_mutex_t *pMutex)
{
	return LockMutex(pMutex, CLOCK_REALTIME, NULL);
}

int pthread_mutex_timedlock(pthread_mutex_t *pMutex, const struct timespec *pTime)
{
	return LockMutex(pMutex, CLOCK_REALTIME, pTime);
}

int pthread_mutex_clocklock(pthread_mutex_t *pMutex, clockid_t uClock, const struct timespec *pTime)
{
	return LockMutex(pMutex, uClock, pTime);
}

int pthread_mutex_trylock(pthread_mutex_t *pMutex)
{
	const pthread_t uThis = (pMutex->type == PTHREAD_MUTEX_NORMAL) ? 0 : pthread_self();
	if(uThis && pMutex->owner == uThis && pMutex->type == PTHREAD_MUTEX_RECURSIVE)
	{
		pMutex->count++;
		return 0;
	}
	if(AtomicCompareSwap(&pMutex->state, 0, 1) != 0)
	{
		return EBUSY;
	}
	pMutex->owner = uThis;
	pMutex->count = 1;
	return 0;
}

int pthread_mutex_unlock(pthread_mutex_t *pMutex)
{
	if(pMutex->type != PTHREAD_MUTEX_NORMAL)
	{
		if(pMutex->owner != pthread_self())
		{
			return EPERM;
		}
		if(--pMutex->count)
		{
			return 0;
		}
		pMutex->owner = 0;
	}
	//After the swap another thread can have it and free it: then only its address counts.
	if(AtomicSwap(&pMutex->state, 0) == 2)
	{
		WakeAll(&pMutex->state);
	}
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int pthread_condattr_init(pthread_condattr_t *pAttributes)
{
	pAttributes->clock = CLOCK_REALTIME;
	return 0;
}

int pthread_condattr_destroy(pthread_condattr_t *)
{
	return 0;
}

int pthread_condattr_setclock(pthread_condattr_t *pAttributes, clockid_t uClock)
{
	if(uClock != CLOCK_REALTIME && uClock != CLOCK_MONOTONIC)
	{
		return EINVAL;
	}
	pAttributes->clock = uClock;
	return 0;
}

int pthread_condattr_getclock(const pthread_condattr_t *pAttributes, clockid_t *pClock)
{
	*pClock = pAttributes->clock;
	return 0;
}

int pthread_condattr_setpshared(pthread_condattr_t *, int iShared)
{
	return (iShared == PTHREAD_PROCESS_PRIVATE) ? 0 : ENOTSUP;
}

int pthread_condattr_getpshared(const pthread_condattr_t *, int *pShared)
{
	*pShared = PTHREAD_PROCESS_PRIVATE;
	return 0;
}

int pthread_cond_init(pthread_cond_t *pCondition, const pthread_condattr_t *pAttributes)
{
	pCondition->state = 0;
	pCondition->clock = pAttributes ? pAttributes->clock : CLOCK_REALTIME;
	return 0;
}

int pthread_cond_destroy(pthread_cond_t *)
{
	return 0;
}

//The lowest bit and the count are one number, so a signal between the unlock and the wait changes what the wait expects. After the wait the condition
//	is not touched anymore: who sent the signal may destroy it.
static int WaitCondition(pthread_cond_t *pCondition, pthread_mutex_t *pMutex, clockid_t uClock, const struct timespec *pTime)
{
	uint uLeft = WAIT_FOREVER;
	if(pTime)
	{
		if(pTime->tv_nsec < 0 || pTime->tv_nsec >= 1000000000)
		{
			return EINVAL;
		}
		uLeft = TimeLeft(uClock, pTime);
	}
	uint uState = pCondition->state;
	while(!(uState & 1))
	{
		const uint uWas = AtomicCompareSwap(&pCondition->state, uState, uState | 1);
		uState = (uWas == uState) ? (uState | 1) : uWas;
	}
	const int iError = pthread_mutex_unlock(pMutex);
	if(iError)
	{
		return iError;
	}
	if(uLeft)
	{
		WaitOn(&pCondition->state, uState, uLeft);
	}
	pthread_mutex_lock(pMutex);
	return (pTime && !TimeLeft(uClock, pTime)) ? ETIMEDOUT : 0;
}

int pthread_cond_wait(pthread_cond_t *pCondition, pthread_mutex_t *pMutex)
{
	return WaitCondition(pCondition, pMutex, CLOCK_REALTIME, NULL);
}

int pthread_cond_timedwait(pthread_cond_t *pCondition, pthread_mutex_t *pMutex, const struct timespec *pTime)
{
	return WaitCondition(pCondition, pMutex, pCondition->clock, pTime);
}

int pthread_cond_clockwait(pthread_cond_t *pCondition, pthread_mutex_t *pMutex, clockid_t uClock, const struct timespec *pTime)
{
	return WaitCondition(pCondition, pMutex, uClock, pTime);
}

int pthread_cond_broadcast(pthread_cond_t *pCondition)
{
	uint uState = pCondition->state;
	while(uState & 1)
	{
		const uint uWas = AtomicCompareSwap(&pCondition->state, uState, uState + 1); //The next count, without the bit.
		if(uWas == uState)
		{
			WakeAll(&pCondition->state);
			break;
		}
		uState = uWas;
	}
	return 0;
}

//The kernel wakes all of them, which POSIX allows.
int pthread_cond_signal(pthread_cond_t *pCondition)
{
	return pthread_cond_broadcast(pCondition);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int pthread_once(pthread_once_t *pOnce, void (*pRoutine)(void))
{
	for(;;)
	{
		const uint uWas = AtomicCompareSwap(&pOnce->state, 0, 1);
		if(uWas == 3)
		{
			return 0;
		}
		if(uWas == 0)
		{
			pRoutine();
			if(AtomicSwap(&pOnce->state, 3) == 2)
			{
				WakeAll(&pOnce->state);
			}
			return 0;
		}
		if(uWas == 2 || AtomicCompareSwap(&pOnce->state, 1, 2) == 1)
		{
			WaitOn(&pOnce->state, 2, WAIT_FOREVER);
		}
	}
}

int pthread_key_create(pthread_key_t *pKey, void (*pDestructor)(void *))
{
	MutexGuard Guard(&gKeysLock);
	for(uint uKey = 0; uKey < PTHREAD_KEYS_MAX; uKey++)
	{
		if(!gKeys[uKey].bUsed)
		{
			gKeys[uKey].bUsed = true;
			gKeys[uKey].uUses++;
			gKeys[uKey].pDestructor = pDestructor;
			*pKey = uKey;
			return 0;
		}
	}
	return EAGAIN;
}

int pthread_key_delete(pthread_key_t uKey)
{
	MutexGuard Guard(&gKeysLock);
	if(uKey >= PTHREAD_KEYS_MAX || !gKeys[uKey].bUsed)
	{
		return EINVAL;
	}
	gKeys[uKey].bUsed = false;
	return 0;
}

int pthread_setspecific(pthread_key_t uKey, const void *pValue)
{
	if(uKey >= PTHREAD_KEYS_MAX || !gKeys[uKey].bUsed)
	{
		return EINVAL;
	}
	THREADRECORD *pRecord = Newlib::ThisThread();
	if(!pRecord)
	{
		return ENOMEM;
	}
	pRecord->pValues[uKey] = (void *)pValue;
	pRecord->uKeyUses[uKey] = gKeys[uKey].uUses;
	return 0;
}

void *pthread_getspecific(pthread_key_t uKey)
{
	THREADRECORD *pRecord = Newlib::ThisThread();
	return (pRecord && uKey < PTHREAD_KEYS_MAX && pRecord->uKeyUses[uKey] == gKeys[uKey].uUses) ? pRecord->pValues[uKey] : NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int pthread_rwlockattr_init(pthread_rwlockattr_t *)
{
	return 0;
}

int pthread_rwlockattr_destroy(pthread_rwlockattr_t *)
{
	return 0;
}

int pthread_rwlock_init(pthread_rwlock_t *pLock, const pthread_rwlockattr_t *)
{
	memset(pLock, 0, sizeof(*pLock));
	return 0;
}

int pthread_rwlock_destroy(pthread_rwlock_t *pLock)
{
	return (pLock->readers || pLock->writer) ? EBUSY : 0;
}

static int LockForReading(pthread_rwlock_t *pLock, clockid_t uClock, const struct timespec *pTime)
{
	int iError = 0;
	pthread_mutex_lock(&pLock->lock);
	if(pLock->writer && pLock->writer == pthread_self())
	{
		iError = EDEADLK;
	}
	while(!iError && (pLock->writer || pLock->writers))
	{
		iError = WaitCondition(&pLock->changed, &pLock->lock, uClock, pTime);
	}
	if(!iError)
	{
		pLock->readers++;
	}
	pthread_mutex_unlock(&pLock->lock);
	return iError;
}

static int LockForWriting(pthread_rwlock_t *pLock, clockid_t uClock, const struct timespec *pTime)
{
	const pthread_t uThis = pthread_self();
	int iError = 0;
	pthread_mutex_lock(&pLock->lock);
	if(pLock->writer == uThis)
	{
		iError = EDEADLK;
	}
	pLock->writers++;
	while(!iError && (pLock->writer || pLock->readers))
	{
		iError = WaitCondition(&pLock->changed, &pLock->lock, uClock, pTime);
	}
	pLock->writers--;
	if(!iError)
	{
		pLock->writer = uThis;
	}
	else{
		pthread_cond_broadcast(&pLock->changed); //Readers may have waited for this one.
	}
	pthread_mutex_unlock(&pLock->lock);
	return iError;
}

int pthread_rwlock_rdlock(pthread_rwlock_t *pLock)
{
	return LockForReading(pLock, CLOCK_REALTIME, NULL);
}

int pthread_rwlock_timedrdlock(pthread_rwlock_t *pLock, const struct timespec *pTime)
{
	return LockForReading(pLock, CLOCK_REALTIME, pTime);
}

int pthread_rwlock_clockrdlock(pthread_rwlock_t *pLock, clockid_t uClock, const struct timespec *pTime)
{
	return LockForReading(pLock, uClock, pTime);
}

int pthread_rwlock_wrlock(pthread_rwlock_t *pLock)
{
	return LockForWriting(pLock, CLOCK_REALTIME, NULL);
}

int pthread_rwlock_timedwrlock(pthread_rwlock_t *pLock, const struct timespec *pTime)
{
	return LockForWriting(pLock, CLOCK_REALTIME, pTime);
}

int pthread_rwlock_clockwrlock(pthread_rwlock_t *pLock, clockid_t uClock, const struct timespec *pTime)
{
	return LockForWriting(pLock, uClock, pTime);
}

int pthread_rwlock_tryrdlock(pthread_rwlock_t *pLock)
{
	pthread_mutex_lock(&pLock->lock);
	const bool bFree = !pLock->writer && !pLock->writers;
	pLock->readers += bFree ? 1 : 0;
	pthread_mutex_unlock(&pLock->lock);
	return bFree ? 0 : EBUSY;
}

int pthread_rwlock_trywrlock(pthread_rwlock_t *pLock)
{
	pthread_mutex_lock(&pLock->lock);
	const bool bFree = !pLock->writer && !pLock->readers;
	if(bFree)
	{
		pLock->writer = pthread_self();
	}
	pthread_mutex_unlock(&pLock->lock);
	return bFree ? 0 : EBUSY;
}

int pthread_rwlock_unlock(pthread_rwlock_t *pLock)
{
	pthread_mutex_lock(&pLock->lock);
	if(pLock->writer)
	{
		pLock->writer = 0;
	}
	else if(pLock->readers)
	{
		pLock->readers--;
	}
	if(!pLock->readers)
	{
		pthread_cond_broadcast(&pLock->changed);
	}
	pthread_mutex_unlock(&pLock->lock);
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int pthread_barrierattr_init(pthread_barrierattr_t *)
{
	return 0;
}

int pthread_barrierattr_destroy(pthread_barrierattr_t *)
{
	return 0;
}

int pthread_barrier_init(pthread_barrier_t *pBarrier, const pthread_barrierattr_t *, unsigned uCount)
{
	if(!uCount)
	{
		return EINVAL;
	}
	memset(pBarrier, 0, sizeof(*pBarrier));
	pBarrier->count = uCount;
	return 0;
}

//The threads that were let go may still have to leave: they are gone when nobody has the lock.
int pthread_barrier_destroy(pthread_barrier_t *pBarrier)
{
	pthread_mutex_lock(&pBarrier->lock);
	const bool bBusy = pBarrier->waiting != 0;
	pthread_mutex_unlock(&pBarrier->lock);
	return bBusy ? EBUSY : 0;
}

int pthread_barrier_wait(pthread_barrier_t *pBarrier)
{
	pthread_mutex_lock(&pBarrier->lock);
	const uint uRound = pBarrier->round;
	const bool bLast = ++pBarrier->waiting == pBarrier->count;
	if(bLast)
	{
		pBarrier->waiting = 0;
		pBarrier->round++;
		pthread_cond_broadcast(&pBarrier->full);
	}
	while(!bLast && pBarrier->round == uRound)
	{
		pthread_cond_wait(&pBarrier->full, &pBarrier->lock);
	}
	pthread_mutex_unlock(&pBarrier->lock);
	return bLast ? PTHREAD_BARRIER_SERIAL_THREAD : 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int pthread_spin_init(pthread_spinlock_t *pLock, int)
{
	*pLock = 0;
	return 0;
}

int pthread_spin_destroy(pthread_spinlock_t *)
{
	return 0;
}

int pthread_spin_trylock(pthread_spinlock_t *pLock)
{
	return AtomicSwap(pLock, 1) ? EBUSY : 0;
}

int pthread_spin_lock(pthread_spinlock_t *pLock)
{
	for(uint uTry = 1; AtomicSwap(pLock, 1); uTry++)
	{
		if(uTry % 100 == 0)
		{
			YieldThread(); //The one that has it may wait for a CPU.
		}
		__builtin_ia32_pause();
	}
	return 0;
}

int pthread_spin_unlock(pthread_spinlock_t *pLock)
{
	__atomic_store_n(pLock, 0, __ATOMIC_RELEASE);
	return 0;
}
