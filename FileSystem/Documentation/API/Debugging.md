# Debugging

`API/ProcessDebugger.h`. `ProcessDebugger` stops another process, looks at its memory and registers, and lets it go on. The debugger of
[Visual Dev](../Guide/VisualDev.md#debugging) is made with it.

It knows nothing about source: only addresses. `Source\Apps\VisualDev\Debugger` has what finds the lines and variables.

## Example

It prints the addresses of the first 20 steps of an application, and lets it go on:

```cpp
#include "../../../Common/STDLib.H"
#include "../../../Common/Application/API.h"

extern "C" int ApplicationMain(void)
{
	char sPath[APPLICATION_MAX_PATH];
	uint uId;
	ProcessDebugger Target;
	if(!FindSystemFile("Apps\\IPConfig.bxe", sPath) || !Target.Expect(sPath) || StartApplication(sPath, "", &uId) != PROCESS_EXITED)
	{
		return 1;
	}
	DEBUGEVENT Event;
	uint uSteps = 0;
	while(Target.Wait(WAIT_FOREVER, &Event) && Event.uType != DEBUGEVENT_EXITED)
	{
		printf("%llX %s\n", Event.uAddress, Event.sReason);
		if(!((uSteps++ < 20) ? Target.Step(Event.uThread) : Target.Continue()))
		{
			break;
		}
	}
	return 0;
}
```

## Members

| Member | What it does |
|---|---|
| `Expect(sPath)` | Debugs the next process with this file. `sPath` is complete. `false` if 16 are debugged already |
| `Wait(uTimeout, &Event)` | The next thing that happens. `false` if the time was up. All threads of the process are stopped after it |
| `Continue()` | All threads go on |
| `Step(uThread, uFrom, uTo, bOnly)` | One instruction of this thread. With a range: until it is outside of it, so that a line with a loop is one step. `bOnly`: the other threads stay stopped |
| `Break()` | Stops it. `false` if it is stopped already |
| `End(bTerminate)` | Ends the process, or lets it go on by itself. Remove the breakpoints first then |
| `IsOpen()` | Between `Expect()` and `End()`, or the end of the process |
| `Read(uAddress, pOut, uBytes)` | Returns how many bytes there are. Memory that the process does not have is no error |
| `Write(uAddress, pIn, uBytes)` | Also to code, and to values that can not be changed otherwise |
| `GetRegisters(uThread, &Registers)`, `SetRegisters(uThread, &Registers)` | Those of the FPU can only be read, and none can be changed before the first instruction of a thread |
| `ListThreads(pOut, uMaxCount)` | The newest first |
| `ListModules(pOut, uMaxCount)` | The application, and then its libraries, with the place of each in the memory |

The process can be started in any way after `Expect()`: with `StartApplication()`, with [`PipedProcess`](Applications.md), or by another application that this one has started, like `Cmd`.
**It is terminated when the process that debugs it exits.**

## What happens

`DEBUGEVENT::uType`. `uThread` is the thread that it happened to, and `uAddress` where it is.

| Type | When |
|---|---|
| `DEBUGEVENT_STARTED` | It is loaded with its libraries, and has not executed anything yet. Set breakpoints now |
| `DEBUGEVENT_BREAKPOINT` | An `int 3` at `uAddress`. `rip` is behind it |
| `DEBUGEVENT_STEP` | The step is done. `uPrevious` is the address of its last instruction: that says whether it was a call or a return |
| `DEBUGEVENT_CRASH` | It has done something wrong, or has called `Abort()`: `sReason`. With `bMemory` it was an access to `uMemory`, with `bWrite` to write there. It is terminated when it continues |
| `DEBUGEVENT_BREAK` | `Break()`. A thread that waits in the kernel stays there: `DEBUGTHREAD::bInSystemCall`, with the registers of the system call |
| `DEBUGEVENT_EXITED` | `uResult` is one of `PROCESSRESULT`, with `iExitCode`. The object is closed |

## Breakpoints

A breakpoint is the byte 0xCC, `int 3`, instead of the first byte of an instruction. Applications share the memory of their code: the first `Write()` to a page gives the process a
copy of its own, so others that run the same file do not stop.

To go on after one: write the original byte back, set `uAddress` of the registers back by 1, make one `Step()` with `bOnly`, and write the 0xCC again. The other threads can not
run over the place in the meantime.
