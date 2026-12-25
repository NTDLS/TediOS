////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_PROCESSDEBUGGER_H_
#define _API_PROCESSDEBUGGER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Stops another process, looks at its memory and registers, and lets it go on. For debuggers like that of Visual Dev:

        ProcessDebugger Target;
        DEBUGEVENT Event;
        if(Target.Expect(sPath) && StartApplication(sPath, "", &uId) == PROCESS_EXITED)
        {
            while(Target.Wait(WAIT_FOREVER, &Event) && Event.uType != DEBUGEVENT_EXITED)
            {
                //It is stopped now, see DEBUGEVENTTYPE in Common/SysCall.H for why.
                Target.Continue();
            }
        }

    It can be any process that is started after Expect(), by this application or by one that it started: with PipedProcess, or in a window of Cmd. A
        breakpoint is the byte 0xCC, written over the first one of an instruction. Everything else than Wait() and Break() only works while the process is
        stopped.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SystemCall.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class ProcessDebugger {
public:
	ProcessDebugger(void);
	~ProcessDebugger(void);				//Terminates the process.

	bool Expect(const char *sPath);		//The complete path of the application. It stops before its first instruction: DEBUGEVENT_STARTED.
	bool IsOpen(void) const { return this->uId != 0; }
	void End(bool bTerminate = true);	//Without that it goes on by itself: remove the breakpoints first.

	bool Wait(uint uTimeout, DEBUGEVENT *pOut);	//The next thing that happens. False if the time was up.
	bool Continue(void);
	bool Step(uint uThread, ui64 uFrom = 0, ui64 uTo = 0, bool bOnly = false);	//One instruction, or until it leaves this range. bOnly: the other threads stay stopped.
	bool Break(void);					//Stops it: DEBUGEVENT_BREAK.

	uint Read(ui64 uAddress, void *pOut, uint uBytes);	//Returns how many bytes are there.
	bool Write(ui64 uAddress, const void *pIn, uint uBytes);
	bool GetRegisters(uint uThread, DEBUGREGISTERS *pOut);
	bool SetRegisters(uint uThread, const DEBUGREGISTERS *pIn);
	uint ListThreads(DEBUGTHREAD *pOut, uint uMaxCount);
	uint ListModules(DEBUGMODULE *pOut, uint uMaxCount);	//The application and its libraries, at most BINARY_MAX_LIBRARIES + 1.

private:
	ProcessDebugger(const ProcessDebugger &);
	ProcessDebugger &operator=(const ProcessDebugger &);

	uint uId;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
