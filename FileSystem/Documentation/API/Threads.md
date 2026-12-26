# Threads

`API/Threads.h`, `API/Mutex.h`, `API/MutexGuard.h` and `API/Event.h`. The threads of a process run at the same time, on every CPU, and
share its memory, files and console.

```cpp
#include "../../../Common/Application/API.h"
#include "../../../Common/sprintf.H"

static Mutex gLock;					//These two work as globals.
static uint guTotal;

static int Count(void *pArgument)
{
	const uint uStep = (uint)pArgument;
	uint uSum = 0;
	for(uint uNumber = 0; uNumber < 1000000; uNumber += uStep)
	{
		uSum++;
	}
	MutexGuard Guard(&gLock);		//Until the end of the function.
	guTotal += uSum;
	return 0;
}

extern "C" int ApplicationMain(void)
{
	const uint uThreads = GetCpuCount();
	uint *pIds = (uint *)calloc(uThreads, sizeof(uint));
	for(uint uThread = 0; pIds && uThread < uThreads; uThread++)
	{
		CreateThread(Count, (void *)(uThread + 1), &pIds[uThread]);
	}
	for(uint uThread = 0; pIds && uThread < uThreads; uThread++)
	{
		int iExitCode;
		if(pIds[uThread])
		{
			WaitThread(pIds[uThread], WAIT_FOREVER, &iExitCode);
		}
	}
	printf("\n%u threads counted %u", uThreads, guTotal);
	free(pIds);
	return 0;
}
```

## Functions

| Function | What it does |
|---|---|
| `CreateThread(pFunction, pArgument, &uId, uStackSize = THREAD_STACK_SIZE)` | Runs `int Function(void *pArgument)` in a new thread. `false` if there is no memory |
| `WaitThread(uId, uTimeout, &iExitCode)` | Waits until it has ended, and frees it. `PROCESS_EXITED`, `PROCESS_RUNNING` if the time was up or after Ctrl+C, or `PROCESS_NOT_FOUND` |
| `ExitThread(iExitCode)` | Ends this thread, like returning from its function |
| `GetThreadId()` | The id of this thread |
| `SetThreadData(pData, pFree = NULL)`, `GetThreadData()` | One pointer that this thread has for itself, `NULL` at the start. `WaitThread()` calls `pFree(pData)` when the thread has ended. An application with [Newlib](../Libraries/Newlib.md) can not use it: `errno` is there |
| `YieldThread()` | Lets another thread run, if one is ready |
| `GetCpuCount()` | How many threads can run at once |
| `GetCpuInfo(pInfo, uMaxCount)` | Fills a `SYSCPUINFO` for each CPU, and returns how many there are: `uTime` and `uIdleTime`, in milliseconds since the start. The difference between two calls tells how busy it was |
| `GetInterruptInfo(uIndex, pInfo)` | Fills a `SYSINTERRUPTINFO`: a kind of interrupt, the CPU that gets it, and how often each CPU got it. False after the last |
| `SetInterruptCpu(uIrq, uCpu)` | That CPU handles the interrupts of a device from now on. False if that is not possible |
| `GetCpuFeatures()` | What applications can use: `CPUFEATURE_SSE2`, which every 64-bit processor has. The kernel keeps the SSE registers of every thread |

- The process exits when `ApplicationMain()` returns, or when any thread calls `Exit()`. Wait for your threads first.
- Wait once for each thread. Without that, its stack stays until the process exits.
- A stack is `THREAD_STACK_SIZE`, 64 KB, and at least 4 KB.
- There is no function that ends another thread. Use a variable that it looks at, or an `Event`.
- `malloc()`, `new` and `printf()` work in all threads. An object like a `File` is for one thread at a time.
- Threads do not touch [forms and controls](../Forms/Application.md#long-work).

## Variables of a thread

`thread_local` in C++, `_Thread_local` in C, and `__thread` in both give each thread its own copy of a global variable. This works in applications, not in libraries:

```cpp
static __thread uint guErrors;	//Each thread starts with 0.
```

The register FS holds an address that is different for each thread, and the compiler reads the variables just below it. `CreateThread()` reserves the memory and fills it
in, and calls [`SYS_THREAD_SETBASE`](SystemCalls.md). For the first thread, `SetThreadVariables()` does it before `main()`, so it needs [Newlib](../Libraries/Newlib.md).

## Mutex

Only one thread at a time can hold it.

| Member | What it does |
|---|---|
| `Lock()` | Waits until it is free, and takes it |
| `TryLock()` | Takes it if it is free, otherwise `false` |
| `Unlock()` | Gives it back. Only the thread that has it |

It is not recursive: a thread that locks it twice waits for itself, forever. `MutexGuard Guard(&Lock)` locks it, and unlocks it at the end of
the block.

## Event

A signal that stays on until it is reset. All threads that wait for it go on.

| Member | What it does |
|---|---|
| `Set()`, `Reset()` | Turns it on and off |
| `IsSet()` | It is on |
| `Wait(uTimeout = WAIT_FOREVER)` | Waits until it is on. `false` if the time was up, or after Ctrl+C |

A `Mutex` or `Event` that is not global or static starts with what was in its memory. Clear it: `memset(&Lock, 0, sizeof(Lock))`. A member of an
object needs that in the constructor.

## Atomic functions

Each changes a `volatile uint` in one step, and returns what it was:

| Function | What it does |
|---|---|
| `AtomicAdd(&uValue, uAdd)` | Adds |
| `AtomicSwap(&uValue, uNew)` | Sets it |
| `AtomicCompareSwap(&uValue, uExpected, uNew)` | Sets it only if it is `uExpected` |
