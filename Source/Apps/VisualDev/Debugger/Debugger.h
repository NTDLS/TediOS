////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DEBUGGER_H_
#define _DEBUGGER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Debugs an application by its source: breakpoints on lines, steps from line to line, and the functions that called each other.

        Debugger Target;
        Target.ToggleBreakpoint("C:\\Projects\\Hello\\Source\\Main.cpp", 12);
        if(Target.Start("C:\\Projects\\Hello\\Bin\\Hello.bxe", DEBUG_GO))
        {
            //Start the application now, in any way: with PipedProcess, or in a window of Cmd.
            //Then call Poll() often, for example with a Timer. When it returns true, look at State().
        }

    The kernel does the difficult part, see API/ProcessDebugger.h. It only knows addresses. What a line, a call and a variable are is in DebugFile.

    A step is not one instruction. The kernel lets the thread go on while it is in the code of the line. When it leaves that:
        - By a call: a step over runs until the call has returned, with a breakpoint of its own at that place. A step into goes on to the first statement of
            the function. Without source for the function, or when it is one of the SDK like those of the C++ library, it is a step over.
        - To the middle of another line, for example when a loop starts again: it goes on to the start of a line.
        - By a return: the step is done, in the middle of the line with the call.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Application/API/ProcessDebugger.h"

#include "DebugValue.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

enum DEBUGSTATE {
	DEBUG_NONE = 0,		//Nothing is debugged.
	DEBUG_STARTING,		//It waits for the process.
	DEBUG_RUNNING,
	DEBUG_STOPPED		//Everything can be looked at.
};

enum DEBUGOPERATION {
	DEBUG_GO = 0,
	DEBUG_STEP_INTO,
	DEBUG_STEP_OVER,
	DEBUG_STEP_OUT
};

typedef struct _tag_Breakpoint {
	String Path;			//Complete.
	uint uLine;				//The next one with code, once something is debugged. See HaveLinesMoved().
	bool bPlaced;			//There is code for it, while something is debugged.
	List<ui64> Addresses;	//In the memory.
} BREAKPOINT;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Debugger : public DebugProcess {
public:
	Debugger(void);
	virtual ~Debugger(void);

	//It debugs the next process with this application that is started. A step stops it at its first statement.
	bool Start(const char *sPath, DEBUGOPERATION eOperation);
	void Stop(void);					//Terminates it.
	bool Poll(void);					//True if State() is another one, or if it has stopped again.
	DEBUGSTATE State(void) const { return this->eState; }
	const String &Path(void) const { return this->Application; }

	//While it is stopped:
	void Continue(DEBUGOPERATION eOperation);
	bool RunTo(const char *sPath, uint uLine);	//False if there is no code. Also as the first thing after Start(): then it waits until then.
	//While it runs:
	void Break(void);

	const String &Reason(void) const { return this->Why; }	//Why it has stopped. Empty after a step.
	bool HasCrashed(void) const { return this->bCrashed; }
	String TakeMessages(void);			//Lines about what happened, since the last call.

	//Breakpoints, at any time.
	uint BreakpointCount(void) const { return this->Breakpoints.Count(); }
	const BREAKPOINT &BreakpointAt(uint uIndex) const { return this->Breakpoints[uIndex]; }
	bool HasBreakpoint(const char *sPath, uint uLine) const;
	void ToggleBreakpoint(const char *sPath, uint uLine);
	void SetBreakpoints(const char *sPath, const List<uint> &Lines);	//All of this file.
	void RemoveBreakpoints(void);
	bool HaveLinesMoved(void);			//Since the last call: breakpoints of lines without code are at another line now.

	//Threads, and the functions that called each other. The first one is where the thread is.
	uint Thread(void) const { return this->uThread; }
	List<DEBUGTHREAD> Threads(void);
	List<STACKFRAME> CallStack(uint uThread);

	virtual uint ReadMemory(ui64 uAddress, void *pOut, uint uBytes);
	virtual bool WriteMemory(ui64 uAddress, const void *pIn, uint uBytes);
	virtual bool WriteRegister(uint uThread, uint uRegister, ui64 uValue);
	virtual uint FileCount(void) const { return this->Modules.Count(); }
	virtual const DebugFile *FileAtIndex(uint uIndex) const { return this->Modules[uIndex].pFile; }
	virtual const DebugFile *FileAt(ui64 uAddress) const;

private:
	typedef struct _tag_Module { String Name; ui64 uStart; ui64 uEnd; DebugFile *pFile; } MODULE;
	typedef struct _tag_Planted_Code { ui64 uAddress; byte uOriginal; } PLANTEDCODE;

	void Message(const char *sFormat, ...) __attribute__((format(printf, 2, 3)));
	void LoadModules(void);
	void CloseModules(void);
	void PlaceBreakpoint(BREAKPOINT *pBreakpoint);
	void BreakpointsChanged(void);
	void Plant(void);
	bool IsPlanted(ui64 uAddress) const;
	bool IsBreakpoint(ui64 uAddress) const;
	bool FindLine(ui64 uAddress, LINEINFO *pOut, const DebugFile **ppFile = NULL) const;
	bool IsOwn(const LINEINFO &Line) const { return Line.uLine && (!Line.bSystem || this->bInSystem); }
	void FillFrame(STACKFRAME *pFrame);
	bool ReadFrame(uint uThread, STACKFRAME *pOut);

	void Handle(const DEBUGEVENT *pEvent);
	void HasStopped(const char *sReason);
	void Resume(void);
	bool StepOff(uint uThread, DEBUGEVENT *pEvent);
	void HandleBreakpoint(const DEBUGEVENT *pEvent);
	void StepHasLeft(ui64 uAddress, ui64 uPrevious);
	void EnterFunction(ui64 uAddress);
	void Land(ui64 uAddress);
	void RunToSource(void);
	void RunToReturn(ui64 uAddress, ui64 uStack);
	void StepLine(const LINEINFO &Line, const DebugFile *pFile);

	ProcessDebugger Kernel;
	DEBUGSTATE eState;
	String Application;
	String Why;
	String Messages;
	bool bCrashed;
	bool bApplyOnly;			//Break() was only for changing the breakpoints.
	List<MODULE> Modules;
	List<BREAKPOINT> Breakpoints;
	bool bLinesMoved;
	List<PLANTEDCODE> Planted;	//Where an int 3 is in the code now.

	uint uThread;				//The one that has stopped, or that a step is for.
	DEBUGOPERATION eOperation;
	bool bStepping;				//The kernel makes steps from uStepStart to uStepEnd. Otherwise it runs.
	ui64 uStepStart;
	ui64 uStepEnd;
	ui64 uStepFrame;			//The CFA of the function in which the step started.
	String StepPath;			//The line in which it started.
	uint uStepLine;
	bool bInSystem;				//It started in the code of the SDK. Otherwise the steps go over that.
	bool bInLinkage;			//A step into goes through a stub to the function of a library.
	ui64 uCallReturn;			//Where the call that it follows returns to, and rsp after that.
	ui64 uCallStack;
	List<ui64> Targets;			//"Run to cursor", for any thread.
	ui64 uReturn;				//A breakpoint of a step, 0 for none: only for uThread, and when rsp is at least uReturnStack.
	ui64 uReturnStack;
	bool bStopAtReturn;			//The step is done there. Otherwise it goes on.
	String TargetPath;			//RunTo() before the process has started.
	uint uTargetLine;
	uint uOperationStart;		//GetTickCount()
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
