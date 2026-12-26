////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_THREADS_CPP_
#define _API_THREADS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Threads of a process, see Threads.h.
    A new thread gets one block from the heap: a THREADSTART at its start, its stack after it. The kernel starts the
        thread at ThreadEntry(THREADSTART *) with rsp at the top of that block, where CreateThread() put a return address
        that is never used, as if ThreadEntry() had been called. WaitThread() frees the block once the thread ended.
    At the end of the block, above the stack, are the thread_local variables of the thread, and right after them a THREADBASE. The register FS has its
        address: the compiler finds each variable at a fixed distance before it.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../STDLib.H"
#include "../../String.H"
#include "../../sprintf.H"
#include "Threads.h"
#include "Mutex.h"
#include "Heap.h"
#include "MutexGuard.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MIN_STACK_SIZE		4096u

struct THREADSTART;

struct THREADBASE {
	THREADBASE *pThis;			//Has to be the first one: the compiler reads it.
	THREADSTART *pStart;		//NULL for the first thread.
	void *pUnused[6];			//With -fstack-protector the compiler reads the one at 0x28.
};

struct THREADSTART {
	THREADBASE *pBase;
	THREADPROC pProc;
	void *pArgument;
	uint uId;
	void *pData;				//See SetThreadData().
	void (*pFreeData)(void *pData);
	THREADSTART *pNext;
};

static THREADSTART *gThreads;	//Every thread from CreateThread() that WaitThread() has not freed yet.
static Mutex gThreadsLock;
static struct {					//See SetThreadVariables().
	const void *pStart;
	uint uStartBytes;
	uint uBytes;				//A multiple of their own alignment, as the linker counts back from the THREADBASE.
	uint uAlignment;			//Of the THREADBASE.
} gVariables = { NULL, 0, 0, 16 };
static void *gFirstThreadData;	//Of the thread that the kernel started. Never freed: the process ends with it.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Below pEnd, with the variables before it. They start at a multiple of their alignment, and so does the THREADBASE.
static THREADBASE *CreateThreadBase(byte *pEnd, THREADSTART *pStart)
{
	THREADBASE *pBase = (THREADBASE *)((uintptr_t)(pEnd - sizeof(THREADBASE)) & ~(uintptr_t)(gVariables.uAlignment - 1));
	byte *pVariables = (byte *)pBase - gVariables.uBytes;
	memset(pVariables, 0, gVariables.uBytes + sizeof(THREADBASE));
	memcpy(pVariables, gVariables.pStart, gVariables.uStartBytes);
	pBase->pThis = pBase;
	pBase->pStart = pStart;
	return pBase;
}

//What CreateThreadBase() needs at most.
static uint ThreadBaseBytes(void)
{
	return gVariables.uBytes + sizeof(THREADBASE) + gVariables.uAlignment;
}

void SetThreadVariables(const void *pStart, uint uStartBytes, uint uBytes, uint uAlignment)
{
	gVariables.pStart = pStart;
	gVariables.uStartBytes = uStartBytes;
	gVariables.uBytes = (uBytes + uAlignment - 1) & ~(uAlignment - 1);
	gVariables.uAlignment = (uAlignment < 16) ? 16 : uAlignment;
	byte *pBlock = (byte *)malloc(ThreadBaseBytes()); //Never freed: the process ends with this thread.
	if(pBlock)
	{
		SysCall(SYS_THREAD_SETBASE, (uintptr_t)CreateThreadBase(pBlock + ThreadBaseBytes(), NULL));
	}
}

static void ThreadEntry(THREADSTART *pStart)
{
	SysCall(SYS_THREAD_SETBASE, (uintptr_t)pStart->pBase);
	ExitThread(pStart->pProc(pStart->pArgument));
}

bool CreateThread(THREADPROC pProc, void *pArgument, uint *pId, uint uStackSize)
{
	if(uStackSize < MIN_STACK_SIZE)
	{
		uStackSize = MIN_STACK_SIZE;
	}
	uStackSize += ThreadBaseBytes();
	byte *pBlock = (byte *)malloc(uStackSize);
	if(!pBlock)
	{
		return false;
	}
	THREADSTART *pStart = (THREADSTART *)pBlock;
	pStart->pProc = pProc;
	pStart->pArgument = pArgument;
	pStart->uId = 0;
	pStart->pData = NULL;
	pStart->pFreeData = NULL;
	pStart->pBase = CreateThreadBase(pBlock + uStackSize, pStart);

	//The stack is at a multiple of 16 before a call, which then puts the return address on it.
	uintptr_t *pStack = (uintptr_t *)((uintptr_t)((byte *)pStart->pBase - gVariables.uBytes) & ~(uintptr_t)15);
	*--pStack = 0;				//The return address of ThreadEntry(), never used.

	MutexGuard Guard(&gThreadsLock);
	uint uId;
	if(!SysCall(SYS_THREAD_CREATE, (uintptr_t)&ThreadEntry, (uintptr_t)pStack, (uintptr_t)pStart, (uintptr_t)&uId))
	{
		free(pBlock);
		return false;
	}
	pStart->uId = uId; //The thread does not need it, it may already run.
	pStart->pNext = gThreads;
	gThreads = pStart;
	if(pId)
	{
		*pId = uId;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint WaitThread(uint uId, uint uTimeout, int *pExitCode)
{
	int iExitCode = 0;
	const uint uResult = SysCall(SYS_THREAD_WAIT, uId, uTimeout, (uintptr_t)&iExitCode);
	if(uResult == PROCESS_EXITED)
	{
		//The thread is gone, so is the last use of its stack.
		THREADSTART *pStart = NULL;
		gThreadsLock.Lock();
		for(THREADSTART **ppLink = &gThreads; *ppLink; ppLink = &(*ppLink)->pNext)
		{
			if((*ppLink)->uId == uId)
			{
				pStart = *ppLink;
				*ppLink = pStart->pNext;
				break;
			}
		}
		gThreadsLock.Unlock();
		if(pStart)
		{
			if(pStart->pData && pStart->pFreeData)
			{
				pStart->pFreeData(pStart->pData); //Without the lock: it can use what it wants.
			}
			free(pStart);
		}
	}
	if(pExitCode)
	{
		*pExitCode = iExitCode;
	}
	return uResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Without asking the kernel. NULL for the first thread, which may have no THREADBASE, but the stack of the process.
static THREADSTART *FindThisThread(void)
{
	const uintptr_t uStack = (uintptr_t)__builtin_frame_address(0);
	if(uStack >= PROCESS_LIMIT_ADDRESS - PROCESS_STACK_MAX && uStack < PROCESS_LIMIT_ADDRESS)
	{
		return NULL;
	}
	THREADSTART *pStart;
	__asm__ ("movq %%fs:%c1, %0" : "=r"(pStart) : "i"(__builtin_offsetof(THREADBASE, pStart)));
	return pStart;
}

void SetThreadData(void *pData, void (*pFree)(void *pData))
{
	THREADSTART *pStart = FindThisThread();
	if(!pStart)
	{
		gFirstThreadData = pData;
		return;
	}
	pStart->pFreeData = pFree;
	pStart->pData = pData;
}

void *GetThreadData(void)
{
	THREADSTART *pStart = FindThisThread();
	return pStart ? pStart->pData : gFirstThreadData;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint GetThreadId(void)
{
	return SysCall(SYS_THREAD_GETID);
}

void YieldThread(void)
{
	SysCall(SYS_THREAD_YIELD);
}

uint GetCpuCount(void)
{
	return SysCall(SYS_THREAD_CPUCOUNT);
}

uint GetCpuInfo(SYSCPUINFO *pOut, uint uMaxCount)
{
	return SysCall(SYS_CPU_GETINFO, (uintptr_t)pOut, uMaxCount);
}

bool GetInterruptInfo(uint uIndex, SYSINTERRUPTINFO *pOut)
{
	return SysCall(SYS_INTERRUPT_GETINFO, uIndex, (uintptr_t)pOut) != 0;
}

bool SetInterruptCpu(uint uIrq, uint uCpu)
{
	return SysCall(SYS_INTERRUPT_SETCPU, uIrq, uCpu) != 0;
}

uint GetCpuFeatures(void)
{
	return SysCall(SYS_CPU_GETFEATURES);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
