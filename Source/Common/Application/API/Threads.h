////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_THREADS_H_
#define _API_THREADS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Threads of a process: all threads share its memory, files and console, and run on every CPU at once. The
        process exits when ApplicationMain() returns or any thread calls Exit(), also while other threads still run.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SystemCall.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef int (*THREADPROC)(void *pArgument);

//Each of these changes a value in one step that no other CPU can come between, and returns what the value was.
inline uint AtomicSwap(volatile uint *pValue, uint uValue)
{
	__asm__ __volatile__ ("xchgl %0, %1" : "+r"(uValue), "+m"(*pValue) : : "memory"); //xchg always locks.
	return uValue;
}
inline uint AtomicCompareSwap(volatile uint *pValue, uint uExpected, uint uNew) //Only sets it if it was uExpected.
{
	uint uWas;
	__asm__ __volatile__ ("lock cmpxchgl %2, %1" : "=a"(uWas), "+m"(*pValue) : "r"(uNew), "0"(uExpected) : "memory");
	return uWas;
}
inline uint AtomicAdd(volatile uint *pValue, uint uAdd)
{
	__asm__ __volatile__ ("lock xaddl %0, %1" : "+r"(uAdd), "+m"(*pValue) : : "memory");
	return uAdd;
}

#define THREAD_STACK_SIZE	65536u //The default.

//Runs pProc(pArgument) in a new thread, with a stack from the heap. Returning from pProc ends the thread, like
//	ExitThread(). False if there was no memory.
bool CreateThread(THREADPROC pProc, void *pArgument, uint *pId, uint uStackSize = THREAD_STACK_SIZE);
void ExitThread(int iExitCode); //Does not return. Its stack is freed by WaitThread(), or with the application.
//PROCESS_EXITED with its exit code once the thread ended: then the id is gone, wait only once for each thread.
//	PROCESS_RUNNING if the time was up or CTRL+C came first, PROCESS_NOT_FOUND if there is no such thread.
uint WaitThread(uint uId, uint uTimeout, int *pExitCode);
uint GetThreadId(void);
//One pointer that each thread has for itself, NULL at the start. When the thread has ended, WaitThread() calls pFree with it, which can be NULL.
void SetThreadData(void *pData, void (*pFree)(void *pData) = NULL);
void *GetThreadData(void);
//For the start of an application with thread_local variables, before anything uses them: how they start, and their size with those that start as zeros.
//	Every thread gets a copy, this one at once. See link.ld.
void SetThreadVariables(const void *pStart, uint uStartBytes, uint uBytes, uint uAlignment);
void YieldThread(void); //Lets another thread run, if one is ready.
uint GetCpuCount(void); //How many threads can run at once.
uint GetCpuInfo(SYSCPUINFO *pOut, uint uMaxCount); //How long each CPU was idle. Returns their number, also those that did not fit.
bool GetInterruptInfo(uint uIndex, SYSINTERRUPTINFO *pOut); //Which interrupts there are, and how often each CPU got them. False after the last.
bool SetInterruptCpu(uint uIrq, uint uCpu); //That CPU handles the interrupts of a device from now on.
uint GetCpuFeatures(void); //CPUFEATURE_*, like CPUFEATURE_SSE2.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
