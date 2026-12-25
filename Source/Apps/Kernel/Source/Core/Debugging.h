////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DEBUGGING_H_
#define _DEBUGGING_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What a debugger needs from the kernel: a process that stops, that can be looked at and changed, and that goes on one instruction at a time.

    A debugger says with SYS_DEBUG_EXPECT which application it waits for. The next process with that file, which it starts itself or something that it
        started, stops before its first instruction. From then on, the debugger gets what happens in it as events:

        - A breakpoint is the instruction int 3 (0xCC), which the debugger writes over the first byte of another one. Code is shared by all processes that
            run it, so the page gets a copy of its own first: see Paging_WriteSpace().
        - A step uses the trap flag of the processor, which makes an exception after each instruction. The kernel goes on by itself while the address is in
            the range that the debugger gave, for example that of a line. That is much faster than asking the debugger each time.
        - What would end the process, like a page fault, stops it first. When it goes on, it ends.

    After an event, all threads of the process are stopped. A thread only stops where it would go back from the kernel to the process: then it has no lock of
        the kernel, and its registers are at the top of its kernel stack. One that waits in a system call goes on waiting, and stops after it. A thread
        that runs on another CPU gets there with the next interrupt of the timer.

    When the debugger ends, so do the processes that it debugs.

    The lock of the processes (gProcessLock) is for all of this. The threads wait for PROCESS::Resumed.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Loader.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

struct regs;

namespace Debugging {
	//For Loader.cpp and the interrupt handlers:
	void ProcessCreated(struct _tag_Process *pProcess);	//With gProcessLock. A debugger can wait for it.
	void ProcessEnded(struct _tag_Process *pProcess);	//With gProcessLock, by its last thread.
	void CloseProcess(uint uId);						//It was a debugger, maybe.
	uintptr_t ThreadStarts(uintptr_t uEntry, uintptr_t uStack, uintptr_t uArgument, bool bFirst);	//Right before its first instruction. Returns flags for StartUserMode().
	bool HandleTrap(struct regs *r);	//Exceptions 1 and 3 of a process. False if nobody debugs it.
	void BeforeCrash(const char *sReason, const struct regs *r, uintptr_t uFaultAddress);
	void BeforeReturn(void);			//On the way back to the process: waits here while it is stopped. After it, interrupts are off.

	//The system calls, see SYS_DEBUG_*:
	uint Expect(const char *sPath);
	bool Wait(uint uId, uint uTimeout, DEBUGEVENT *pOut);
	bool Continue(uint uId, const DEBUGCONTINUE *pIn);
	bool Break(uint uId);
	void End(uint uId, bool bKill);
	uint Read(uint uId, uintptr_t uAddress, void *pOut, uint uBytes);
	bool Write(uint uId, uintptr_t uAddress, const void *pIn, uint uBytes);
	bool GetRegisters(uint uId, uint uThread, DEBUGREGISTERS *pOut);
	bool SetRegisters(uint uId, uint uThread, const DEBUGREGISTERS *pIn);
	uint ListThreads(uint uId, DEBUGTHREAD *pOut, uint uMaxCount);
	uint ListModules(uint uId, DEBUGMODULE *pOut, uint uMaxCount);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
