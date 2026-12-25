////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DEBUGGER_CPP_
#define _DEBUGGER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See Debugger.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"

#include "Debugger.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CODE_BREAKPOINT		0xCC	//int 3
#define MAX_FRAMES			200
#define MAX_THREADS			64
#define MAX_CALL_BYTES		15		//Of the instruction.
#define STEP_TIMEOUT		500		//Milliseconds for one instruction. A system call can wait for another thread, which is stopped.
#define QUICK_TIME			150		//So long after a command, Poll() waits for what happens next.
#define POLL_WAIT			15

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Debugger::Debugger(void)
{
	this->eState = DEBUG_NONE;
	this->bCrashed = false;
	this->bApplyOnly = false;
	this->uThread = 0;
	this->eOperation = DEBUG_GO;
	this->bStepping = false;
	this->uStepStart = 0;
	this->uStepEnd = 0;
	this->uStepFrame = 0;
	this->uStepLine = 0;
	this->bLinesMoved = false;
	this->bInSystem = false;
	this->bInLinkage = false;
	this->uCallReturn = 0;
	this->uCallStack = 0;
	this->uReturn = 0;
	this->uReturnStack = 0;
	this->bStopAtReturn = false;
	this->uTargetLine = 0;
	this->uOperationStart = 0;
}

Debugger::~Debugger(void)
{
	this->Stop();
}

void Debugger::Message(const char *sFormat, ...)
{
	char sText[500];
	va_list args;
	va_start(args, sFormat);
	vsnprintf(sText, sizeof(sText), sFormat, args);
	va_end(args);
	this->Messages += sText;
	this->Messages += "\n";
}

String Debugger::TakeMessages(void)
{
	const String Taken = this->Messages;
	this->Messages = "";
	return Taken;
}

bool Debugger::Start(const char *sPath, DEBUGOPERATION eOperation)
{
	this->Stop();
	if(!this->Kernel.Expect(sPath))
	{
		return false;
	}
	this->Application = sPath;
	this->eOperation = eOperation;
	this->bStepping = false;
	this->bCrashed = false;
	this->bApplyOnly = false;
	this->Why = "";
	this->Targets.Clear();
	this->uReturn = 0;
	this->TargetPath = "";
	this->eState = DEBUG_STARTING;
	return true;
}

void Debugger::Stop(void)
{
	this->Kernel.End(true);
	this->CloseModules();
	this->eState = DEBUG_NONE;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The application and its libraries.

void Debugger::CloseModules(void)
{
	for(uint uModule = 0; uModule < this->Modules.Count(); uModule++)
	{
		delete this->Modules[uModule].pFile;
	}
	this->Modules.Clear();
	this->Planted.Clear();
	for(uint uBreakpoint = 0; uBreakpoint < this->Breakpoints.Count(); uBreakpoint++)
	{
		this->Breakpoints[uBreakpoint].bPlaced = false;
		this->Breakpoints[uBreakpoint].Addresses.Clear();
	}
}

void Debugger::LoadModules(void)
{
	DEBUGMODULE *pModules = new DEBUGMODULE[BINARY_MAX_LIBRARIES + 1];
	uint uCount = this->Kernel.ListModules(pModules, BINARY_MAX_LIBRARIES + 1);
	uCount = (uCount > BINARY_MAX_LIBRARIES + 1) ? BINARY_MAX_LIBRARIES + 1 : uCount;
	const int iName = LastIndexOf(this->Application.Text(), '\\');
	for(uint uModule = 0; uModule < uCount; uModule++)
	{
		MODULE Module;
		Module.Name = pModules[uModule].sName;
		Module.uStart = pModules[uModule].uStart;
		Module.uEnd = pModules[uModule].uStart + pModules[uModule].uBytes;
		Module.pFile = new DebugFile();
		String Path = this->Application;
		bool bLoaded;
		if(uModule)
		{
			//Where the kernel looks for it.
			Path = this->Application.Start(iName + 1) + Module.Name;
			bLoaded = Module.pFile->Load(Path.Text(), pModules[uModule].uAddress);
			if(!bLoaded)
			{
				char sSystem[APPLICATION_MAX_PATH];
				delete Module.pFile;
				Module.pFile = new DebugFile();
				bLoaded = FindSystemFile((String(LIBRARY_DIRECTORY "\\") + Module.Name).Text(), sSystem) && Module.pFile->Load(sSystem, pModules[uModule].uAddress);
			}
		}
		else{
			bLoaded = Module.pFile->Load(Path.Text(), 0);
			if(bLoaded && !Module.pFile->HasSource())
			{
				this->Message("%s has no debug information: it can not be stopped at a line. Build it with \"Debug information\" in the project settings.", Path.Text() + iName + 1);
			}
		}
		if(!bLoaded)
		{
			this->Message("The file of %s can not be read.", uModule ? Module.Name.Text() : this->Application.Text());
		}
		this->Modules.Add(Module);
	}
	delete[] pModules;
	for(uint uBreakpoint = 0; uBreakpoint < this->Breakpoints.Count(); uBreakpoint++)
	{
		this->PlaceBreakpoint(&this->Breakpoints[uBreakpoint]);
	}
}

const DebugFile *Debugger::FileAt(ui64 uAddress) const
{
	for(uint uModule = 0; uModule < this->Modules.Count(); uModule++)
	{
		if(uAddress >= this->Modules[uModule].uStart && uAddress < this->Modules[uModule].uEnd)
		{
			return this->Modules[uModule].pFile;
		}
	}
	return NULL;
}

//The addresses of the line are those in the memory. False if there is no source for it.
bool Debugger::FindLine(ui64 uAddress, LINEINFO *pOut, const DebugFile **ppFile) const
{
	const DebugFile *pFile = this->FileAt(uAddress);
	if(!pFile || !pFile->FindOwnLine(uAddress - pFile->Base(), pOut))
	{
		return false;
	}
	pOut->uStart += pFile->Base();
	pOut->uEnd += pFile->Base();
	if(ppFile)
	{
		*ppFile = pFile;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Breakpoints.

void Debugger::PlaceBreakpoint(BREAKPOINT *pBreakpoint)
{
	pBreakpoint->Addresses.Clear();
	uint uBest = 0;
	for(uint uModule = 0; uModule < this->Modules.Count(); uModule++)
	{
		const DebugFile *pFile = this->Modules[uModule].pFile;
		uint uLine = pBreakpoint->uLine;
		const List<ui64> Addresses = pFile->AddressesOf(pBreakpoint->Path.Text(), &uLine);
		if(!Addresses.Count() || (uBest && uLine > uBest))
		{
			continue;
		}
		if(uLine < uBest)
		{
			pBreakpoint->Addresses.Clear();
		}
		uBest = uLine;
		for(uint uAddress = 0; uAddress < Addresses.Count(); uAddress++)
		{
			pBreakpoint->Addresses.Add(Addresses[uAddress] + pFile->Base());
		}
	}
	pBreakpoint->bPlaced = pBreakpoint->Addresses.Count() > 0;
	if(pBreakpoint->bPlaced && uBest != pBreakpoint->uLine)
	{
		pBreakpoint->uLine = uBest;
		this->bLinesMoved = true;
	}
}

bool Debugger::HaveLinesMoved(void)
{
	const bool bMoved = this->bLinesMoved;
	this->bLinesMoved = false;
	return bMoved;
}

bool Debugger::HasBreakpoint(const char *sPath, uint uLine) const
{
	for(uint uBreakpoint = 0; uBreakpoint < this->Breakpoints.Count(); uBreakpoint++)
	{
		if(this->Breakpoints[uBreakpoint].uLine == uLine && this->Breakpoints[uBreakpoint].Path.IsSameName(sPath))
		{
			return true;
		}
	}
	return false;
}

//When it runs, it is stopped for a moment: Handle() goes on.
void Debugger::BreakpointsChanged(void)
{
	if(this->eState == DEBUG_RUNNING && !this->bApplyOnly)
	{
		this->bApplyOnly = this->Kernel.Break();
	}
}

void Debugger::ToggleBreakpoint(const char *sPath, uint uLine)
{
	List<uint> Lines;
	bool bThere = false;
	for(uint uBreakpoint = 0; uBreakpoint < this->Breakpoints.Count(); uBreakpoint++)
	{
		const BREAKPOINT &Breakpoint = this->Breakpoints[uBreakpoint];
		if(Breakpoint.Path.IsSameName(sPath))
		{
			if(Breakpoint.uLine == uLine)
			{
				bThere = true;
			}
			else{
				Lines.Add(Breakpoint.uLine);
			}
		}
	}
	if(!bThere)
	{
		Lines.Add(uLine);
	}
	this->SetBreakpoints(sPath, Lines);
}

void Debugger::SetBreakpoints(const char *sPath, const List<uint> &Lines)
{
	List<BREAKPOINT> New;
	uint uSame = 0, uBefore = 0;
	for(uint uBreakpoint = 0; uBreakpoint < this->Breakpoints.Count(); uBreakpoint++)
	{
		if(!this->Breakpoints[uBreakpoint].Path.IsSameName(sPath))
		{
			New.Add(this->Breakpoints[uBreakpoint]);
		}
		else{
			uBefore++;
		}
	}
	for(uint uLine = 0; uLine < Lines.Count(); uLine++)
	{
		uSame += this->HasBreakpoint(sPath, Lines[uLine]) ? 1 : 0;
		BREAKPOINT Breakpoint;
		Breakpoint.Path = sPath;
		Breakpoint.uLine = Lines[uLine];
		Breakpoint.bPlaced = false;
		this->PlaceBreakpoint(&Breakpoint);
		New.Add(Breakpoint);
	}
	if(uSame == uBefore && uSame == Lines.Count())
	{
		return;
	}
	this->Breakpoints = New;
	this->BreakpointsChanged();
}

void Debugger::RemoveBreakpoints(void)
{
	if(this->Breakpoints.Count())
	{
		this->Breakpoints.Clear();
		this->BreakpointsChanged();
	}
}

bool Debugger::IsBreakpoint(ui64 uAddress) const
{
	for(uint uBreakpoint = 0; uBreakpoint < this->Breakpoints.Count(); uBreakpoint++)
	{
		const List<ui64> &Addresses = this->Breakpoints[uBreakpoint].Addresses;
		for(uint uIndex = 0; uIndex < Addresses.Count(); uIndex++)
		{
			if(Addresses[uIndex] == uAddress)
			{
				return true;
			}
		}
	}
	return false;
}

bool Debugger::IsPlanted(ui64 uAddress) const
{
	for(uint uCode = 0; uCode < this->Planted.Count(); uCode++)
	{
		if(this->Planted[uCode].uAddress == uAddress)
		{
			return true;
		}
	}
	return false;
}

//Makes the code of the process have an int 3 at all places that need one, and at no other.
void Debugger::Plant(void)
{
	List<ui64> Wanted;
	for(uint uBreakpoint = 0; uBreakpoint < this->Breakpoints.Count(); uBreakpoint++)
	{
		Wanted.Add(this->Breakpoints[uBreakpoint].Addresses);
	}
	Wanted.Add(this->Targets);
	if(this->uReturn)
	{
		Wanted.Add(this->uReturn);
	}
	List<PLANTEDCODE> Kept;
	for(uint uCode = 0; uCode < this->Planted.Count(); uCode++)
	{
		bool bWanted = false;
		for(uint uAddress = 0; uAddress < Wanted.Count() && !bWanted; uAddress++)
		{
			bWanted = Wanted[uAddress] == this->Planted[uCode].uAddress;
		}
		if(bWanted)
		{
			Kept.Add(this->Planted[uCode]);
		}
		else{
			(void)this->Kernel.Write(this->Planted[uCode].uAddress, &this->Planted[uCode].uOriginal, 1);
		}
	}
	this->Planted = Kept;
	for(uint uAddress = 0; uAddress < Wanted.Count(); uAddress++)
	{
		const byte uBreakpoint = CODE_BREAKPOINT;
		PLANTEDCODE Code;
		Code.uAddress = Wanted[uAddress];
		if(!this->IsPlanted(Code.uAddress) && this->Kernel.Read(Code.uAddress, &Code.uOriginal, 1) == 1 && this->Kernel.Write(Code.uAddress, &uBreakpoint, 1))
		{
			this->Planted.Add(Code);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The memory, without the breakpoints.

uint Debugger::ReadMemory(ui64 uAddress, void *pOut, uint uBytes)
{
	const uint uRead = this->Kernel.Read(uAddress, pOut, uBytes);
	for(uint uCode = 0; uCode < this->Planted.Count(); uCode++)
	{
		const PLANTEDCODE &Code = this->Planted[uCode];
		if(Code.uAddress >= uAddress && Code.uAddress - uAddress < uRead)
		{
			((byte *)pOut)[Code.uAddress - uAddress] = Code.uOriginal;
		}
	}
	return uRead;
}

bool Debugger::WriteMemory(ui64 uAddress, const void *pIn, uint uBytes)
{
	return this->Kernel.Write(uAddress, pIn, uBytes);
}

bool Debugger::WriteRegister(uint uThread, uint uRegister, ui64 uValue)
{
	DEBUGREGISTERS Registers;
	if(uRegister > REGISTER_ADDRESS || !this->Kernel.GetRegisters(uThread, &Registers))
	{
		return false;
	}
	if(uRegister == REGISTER_ADDRESS)
	{
		Registers.uAddress = uValue;
	}
	else{
		Registers.uGeneral[uRegister] = uValue;
	}
	return this->Kernel.SetRegisters(uThread, &Registers);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Threads and frames.

List<DEBUGTHREAD> Debugger::Threads(void)
{
	List<DEBUGTHREAD> List;
	DEBUGTHREAD Threads[MAX_THREADS];
	const uint uCount = this->Kernel.ListThreads(Threads, MAX_THREADS);
	for(uint uThread = (uCount < MAX_THREADS) ? uCount : MAX_THREADS; uThread > 0; uThread--)	//The first one first.
	{
		List.Add(Threads[uThread - 1]);
	}
	return List;
}

//Everything that follows from the address of a frame.
void Debugger::FillFrame(STACKFRAME *pFrame)
{
	pFrame->pFile = this->FileAt(pFrame->uAddress);
	pFrame->pFunction = NULL;
	pFrame->Function = "";
	pFrame->Module = "";
	pFrame->Path = "";
	pFrame->uLine = 0;
	pFrame->uOffset = 0;
	pFrame->bSystem = false;
	if(!pFrame->pFile)
	{
		return;
	}
	for(uint uModule = 0; uModule < this->Modules.Count(); uModule++)
	{
		if(this->Modules[uModule].pFile == pFrame->pFile)
		{
			pFrame->Module = this->Modules[uModule].Name;
		}
	}
	const ui64 uAddress = pFrame->uAddress - pFrame->pFile->Base() - (pFrame->bCall ? 1 : 0);
	pFrame->pFunction = pFrame->pFile->FindFunction(uAddress);
	pFrame->Function = pFrame->pFile->FunctionName(uAddress, &pFrame->uOffset);
	LINEINFO Line;
	if(pFrame->pFile->FindOwnLine(uAddress, &Line) && Line.uLine)
	{
		pFrame->Path = pFrame->pFile->FilePath(Line.uFile);
		pFrame->uLine = Line.uLine;
		pFrame->bSystem = Line.bSystem;
	}
}

//Where a thread is.
bool Debugger::ReadFrame(uint uThread, STACKFRAME *pOut)
{
	DEBUGREGISTERS Registers;
	memset(&pOut->Registers, 0, sizeof(pOut->Registers));
	if(!this->Kernel.GetRegisters(uThread, &Registers))
	{
		return false;
	}
	for(uint uRegister = 0; uRegister < DEBUG_REGISTERS; uRegister++)
	{
		pOut->Registers.uValue[uRegister] = Registers.uGeneral[uRegister];
		memcpy(&pOut->Registers.uValue[REGISTER_ADDRESS + 1 + uRegister], Registers.Xmm[uRegister], sizeof(ui64));
	}
	pOut->Registers.uValue[REGISTER_ADDRESS] = Registers.uAddress;
	for(uint uRegister = 0; uRegister < REGISTERS; uRegister++)
	{
		pOut->Registers.bKnown[uRegister] = true;
	}
	pOut->uThread = uThread;
	pOut->uAddress = Registers.uAddress;
	pOut->bCall = false;
	pOut->uCfa = 0;
	this->FillFrame(pOut);
	if(!pOut->pFile || !pOut->pFile->FindFrame(&pOut->Registers, false, this, &pOut->uCfa))
	{
		pOut->uCfa = 0;
	}
	return true;
}

List<STACKFRAME> Debugger::CallStack(uint uThread)
{
	List<STACKFRAME> Frames;
	STACKFRAME Frame;
	if(!this->ReadFrame(uThread, &Frame))
	{
		return Frames;
	}
	for(;;)
	{
		Frames.Add(Frame);
		ui64 uCfa = 0;
		STACKFRAME Caller = Frame;
		if(Frames.Count() == MAX_FRAMES)
		{
			break;
		}
		if(!Frame.pFile)
		{
			//A call of an address that is no code: what called it is on the stack.
			ui64 uReturn;
			if(Frames.Count() > 1 || !this->ReadAddress(Frame.Registers.uValue[REGISTER_RSP], &uReturn) || !this->FileAt(uReturn))
			{
				break;
			}
			Caller.Registers.uValue[REGISTER_ADDRESS] = uReturn;
			Caller.Registers.uValue[REGISTER_RSP] += 8;
		}
		else if(!Frame.pFile->Unwind(&Caller.Registers, Frame.bCall, this, &uCfa) || Caller.Registers.uValue[REGISTER_RSP] <= Frame.Registers.uValue[REGISTER_RSP]
			|| !this->FileAt(Caller.Registers.uValue[REGISTER_ADDRESS] - 1))
		{
			break;
		}
		Caller.uAddress = Caller.Registers.uValue[REGISTER_ADDRESS];
		Caller.bCall = true;
		this->FillFrame(&Caller);
		if(!Caller.pFile || !Caller.pFile->FindFrame(&Caller.Registers, true, this, &Caller.uCfa))
		{
			Caller.uCfa = 0;
		}
		Frame = Caller;
	}
	return Frames;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//What happens in the process.

bool Debugger::Poll(void)
{
	while(this->eState == DEBUG_STARTING || this->eState == DEBUG_RUNNING)
	{
		const bool bQuick = this->eState == DEBUG_RUNNING && GetTickCount() - this->uOperationStart < QUICK_TIME;
		DEBUGEVENT Event;
		if(!this->Kernel.Wait(bQuick ? POLL_WAIT : 0, &Event))
		{
			if(!bQuick)
			{
				return false;
			}
			continue;
		}
		const DEBUGSTATE eBefore = this->eState;
		this->Handle(&Event);
		if(this->eState != eBefore)
		{
			return true;
		}
		if(!bQuick)
		{
			return false;	//The window needs its turn too.
		}
	}
	return false;
}

void Debugger::HasStopped(const char *sReason)
{
	this->eState = DEBUG_STOPPED;
	this->Why = sReason;
	this->bStepping = false;
	this->bInLinkage = false;
	this->uReturn = 0;
	this->Targets.Clear();
	this->Plant();
	if(*sReason)
	{
		this->Message("%s", sReason);
	}
}

//Goes on with what it was doing.
void Debugger::Resume(void)
{
	this->Plant();
	if(this->bStepping)
	{
		(void)this->Kernel.Step(this->uThread, this->uStepStart, this->uStepEnd);
	}
	else{
		(void)this->Kernel.Continue();
	}
	this->eState = DEBUG_RUNNING;
}

//Executes the instruction at a breakpoint, while all other threads are stopped. False if something else happened, which is in *pEvent.
bool Debugger::StepOff(uint uThread, DEBUGEVENT *pEvent)
{
	DEBUGREGISTERS Registers;
	if(!this->Kernel.GetRegisters(uThread, &Registers))
	{
		return true;
	}
	PLANTEDCODE Code;
	Code.uAddress = 0;
	for(uint uCode = 0; uCode < this->Planted.Count(); uCode++)
	{
		if(this->Planted[uCode].uAddress == Registers.uAddress)
		{
			Code = this->Planted[uCode];
		}
	}
	if(!Code.uAddress)
	{
		return true;
	}
	(void)this->Kernel.Write(Code.uAddress, &Code.uOriginal, 1);
	bool bDone = false;
	if(this->Kernel.Step(uThread, 0, 0, true))
	{
		if(!this->Kernel.Wait(STEP_TIMEOUT, pEvent))
		{
			(void)this->Kernel.Break();	//It waits in a system call for another thread.
			(void)this->Kernel.Wait(WAIT_FOREVER, pEvent);
		}
		bDone = pEvent->uType == DEBUGEVENT_STEP || pEvent->uType == DEBUGEVENT_BREAK;
	}
	const byte uBreakpoint = CODE_BREAKPOINT;
	(void)this->Kernel.Write(Code.uAddress, &uBreakpoint, 1);
	return bDone;
}

void Debugger::Handle(const DEBUGEVENT *pEvent)
{
	switch(pEvent->uType)
	{
		case DEBUGEVENT_STARTED:
		{
			this->uThread = pEvent->uThread;
			this->LoadModules();
			if(!this->TargetPath.IsEmpty())
			{
				BREAKPOINT Target;
				Target.Path = this->TargetPath;
				Target.uLine = this->uTargetLine;
				this->PlaceBreakpoint(&Target);
				this->Targets = Target.Addresses;
				this->TargetPath = "";
			}
			else if(this->eOperation != DEBUG_GO && this->Modules.Count())
			{
				const DebugFile *pFile = this->Modules[0].pFile;
				const DEBUGFUNCTION *pMain = pFile->FindFunction("main");
				pMain = pMain ? pMain : pFile->FindFunction("ApplicationMain");
				if(pMain)
				{
					this->Targets.Add(pFile->SkipPrologue(pMain->uStart) + pFile->Base());
				}
			}
			this->eOperation = DEBUG_GO;
			this->uOperationStart = GetTickCount();
			this->Resume();
			break;
		}
		case DEBUGEVENT_BREAKPOINT:
			this->HandleBreakpoint(pEvent);
			break;
		case DEBUGEVENT_STEP:
			if(this->bStepping && pEvent->uThread == this->uThread)
			{
				this->StepHasLeft(pEvent->uAddress, pEvent->uPrevious);
			}
			else{
				this->Resume();
			}
			break;
		case DEBUGEVENT_BREAK:
			if(this->bApplyOnly)
			{
				this->bApplyOnly = false;
				this->Resume();
				return;
			}
			this->uThread = pEvent->uThread;
			this->HasStopped("Stopped by Break.");
			break;
		case DEBUGEVENT_CRASH:
		{
			char sReason[200];
			if(pEvent->bMemory)
			{
				snprintf(sReason, sizeof(sReason), "%s: it tried to %s memory at 0x%llX, which it can not use.", pEvent->sReason, pEvent->bWrite ? "write to" : "read", pEvent->uMemory);
			}
			else{
				snprintf(sReason, sizeof(sReason), "%s. When it continues, it is terminated.", pEvent->sReason);
			}
			this->uThread = pEvent->uThread;
			this->bCrashed = true;
			this->HasStopped(sReason);
			break;
		}
		case DEBUGEVENT_EXITED:
			if(pEvent->uResult == PROCESS_EXITED)
			{
				this->Message("The application has exited with code %d.", pEvent->iExitCode);
			}
			else{
				this->Message((pEvent->uResult == PROCESS_CRASHED) ? "The application has crashed." : "The application was terminated.");
			}
			this->Kernel.End(false);
			this->CloseModules();
			this->eState = DEBUG_NONE;
			break;
	}
}

void Debugger::HandleBreakpoint(const DEBUGEVENT *pEvent)
{
	this->bApplyOnly = false;	//If it was wanted: HasStopped() and Resume() do it.
	DEBUGREGISTERS Registers;
	if(!this->IsPlanted(pEvent->uAddress) || !this->Kernel.GetRegisters(pEvent->uThread, &Registers))
	{
		this->uThread = pEvent->uThread;
		this->HasStopped("The application has a breakpoint of its own here.");
		return;
	}
	//It executes the real instruction when it goes on.
	Registers.uAddress = pEvent->uAddress;
	(void)this->Kernel.SetRegisters(pEvent->uThread, &Registers);

	bool bTarget = false;
	for(uint uTarget = 0; uTarget < this->Targets.Count(); uTarget++)
	{
		bTarget = bTarget || this->Targets[uTarget] == pEvent->uAddress;
	}
	const bool bBreakpoint = this->IsBreakpoint(pEvent->uAddress);
	if(bBreakpoint || bTarget)
	{
		this->uThread = pEvent->uThread;
		this->HasStopped(bBreakpoint ? "Breakpoint." : "");
		return;
	}
	if(pEvent->uAddress == this->uReturn && pEvent->uThread == this->uThread && Registers.uGeneral[REGISTER_RSP] >= this->uReturnStack)
	{
		const bool bStop = this->bStopAtReturn;
		this->uReturn = 0;
		if(bStop)
		{
			this->HasStopped("");
		}
		else if(this->eOperation != DEBUG_STEP_OUT && pEvent->uAddress >= this->uStepStart && pEvent->uAddress < this->uStepEnd)
		{
			this->bStepping = true;	//The rest of the line.
			this->Resume();
		}
		else{
			this->Land(pEvent->uAddress);
		}
		return;
	}
	//The same code in another thread, or in a call of the function by itself.
	DEBUGEVENT Event;
	if(this->StepOff(pEvent->uThread, &Event))
	{
		this->Resume();
	}
	else{
		this->Handle(&Event);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Steps.

void Debugger::RunToReturn(ui64 uAddress, ui64 uStack)
{
	this->uReturn = uAddress;
	this->uReturnStack = uStack;
	this->bStopAtReturn = false;
	this->bStepping = false;
	this->Resume();
}

void Debugger::StepLine(const LINEINFO &Line, const DebugFile *pFile)
{
	this->uStepStart = Line.uStart;
	this->uStepEnd = Line.uEnd;
	this->uStepLine = Line.uLine;
	this->StepPath = pFile->FilePath(Line.uFile);
	this->bStepping = true;
	this->Resume();
}

//The thread is not in the code of the line any more.
void Debugger::StepHasLeft(ui64 uAddress, ui64 uPrevious)
{
	DEBUGREGISTERS Registers;
	ui64 uTop = 0;
	if(!this->Kernel.GetRegisters(this->uThread, &Registers))
	{
		this->HasStopped("");
		return;
	}
	if(this->bInLinkage)
	{
		this->EnterFunction(uAddress);
		return;
	}
	if(this->ReadAddress(Registers.uGeneral[REGISTER_RSP], &uTop) && uTop > uPrevious && uTop - uPrevious <= MAX_CALL_BYTES && uTop != uAddress)
	{
		//It is the first instruction of a function: the return address is on the top of the stack.
		this->uCallReturn = uTop;
		this->uCallStack = Registers.uGeneral[REGISTER_RSP] + sizeof(ui64);
		if(this->eOperation == DEBUG_STEP_INTO)
		{
			this->EnterFunction(uAddress);
		}
		else{
			this->RunToReturn(this->uCallReturn, this->uCallStack);
		}
		return;
	}
	this->Land(uAddress);
}

//A step into has followed a call to here.
void Debugger::EnterFunction(ui64 uAddress)
{
	const DebugFile *pFile = this->FileAt(uAddress);
	this->bInLinkage = false;
	if(pFile && pFile->IsLinkage(uAddress - pFile->Base()))
	{
		this->bInLinkage = true;
		this->bStepping = true;
		this->uStepStart = 0;	//One instruction.
		this->uStepEnd = 0;
		this->Resume();
		return;
	}
	LINEINFO Line;
	if(!pFile || !pFile->FindFunction(uAddress - pFile->Base()) || !this->FindLine(uAddress, &Line) || !this->IsOwn(Line))
	{
		//Without source: over it. uStepStart is not that of the line after a stub, so Land() looks where it is.
		this->RunToReturn(this->uCallReturn, this->uCallStack);
		return;
	}
	const ui64 uStatement = pFile->SkipPrologue(uAddress - pFile->Base()) + pFile->Base();
	if(uStatement == uAddress)
	{
		this->HasStopped("");
		return;
	}
	this->RunToReturn(uStatement, 0);
	this->bStopAtReturn = true;
}

//The thread is somewhere else than in the line of the step. Is that the end of it?
void Debugger::Land(ui64 uAddress)
{
	LINEINFO Line;
	const DebugFile *pFile;
	if(!this->FindLine(uAddress, &Line, &pFile) || (Line.bSystem && !this->bInSystem))
	{
		this->RunToSource();
		return;
	}
	DEBUGREGISTERS Registers;
	const bool bReturned = this->eOperation == DEBUG_STEP_OUT || !this->Kernel.GetRegisters(this->uThread, &Registers)
		|| (this->uStepFrame && Registers.uGeneral[REGISTER_RSP] >= this->uStepFrame);
	const bool bSameLine = Line.uLine == this->uStepLine && this->StepPath.IsSameName(pFile->FilePath(Line.uFile));
	if(!Line.uLine || (!bReturned && (!Line.bStart || bSameLine)))
	{
		const uint uFirstLine = this->uStepLine;
		const String FirstPath = this->StepPath;
		this->StepLine(Line, pFile);
		if(!bSameLine)
		{
			this->uStepLine = uFirstLine;	//When it comes back to that one, it is still the same step.
			this->StepPath = FirstPath;
		}
		return;
	}
	this->HasStopped("");
}

//There is no source here: goes on to the first caller that has it. Without one, it just runs.
void Debugger::RunToSource(void)
{
	const List<STACKFRAME> Frames = this->CallStack(this->uThread);
	for(uint uFrame = 1; uFrame < Frames.Count(); uFrame++)
	{
		LINEINFO Line;
		if(this->FindLine(Frames[uFrame].uAddress - 1, &Line) && this->IsOwn(Line))
		{
			this->eOperation = DEBUG_STEP_OUT;	//It is done when it is there.
			this->RunToReturn(Frames[uFrame].uAddress, Frames[uFrame].Registers.uValue[REGISTER_RSP]);
			return;
		}
	}
	this->eOperation = DEBUG_GO;
	this->bStepping = false;
	this->Resume();
}

void Debugger::Continue(DEBUGOPERATION eOperation)
{
	if(this->eState != DEBUG_STOPPED)
	{
		return;
	}
	this->eOperation = eOperation;
	this->uOperationStart = GetTickCount();
	this->bStepping = false;
	this->bInLinkage = false;
	this->Why = "";
	this->eState = DEBUG_RUNNING;
	if(this->bCrashed)
	{
		this->Resume();	//That ends it.
		return;
	}
	STACKFRAME Frame;
	if(!this->ReadFrame(this->uThread, &Frame))
	{
		this->Resume();
		return;
	}
	this->uStepFrame = Frame.uCfa;
	if(eOperation == DEBUG_STEP_OUT)
	{
		const List<STACKFRAME> Frames = this->CallStack(this->uThread);
		if(Frames.Count() > 1)
		{
			this->uReturn = Frames[1].uAddress;
			this->uReturnStack = Frames[1].Registers.uValue[REGISTER_RSP];
			this->bStopAtReturn = false;
		}
	}
	this->Plant();
	LINEINFO Line;
	const DebugFile *pFile = NULL;
	const bool bStepLine = (eOperation == DEBUG_STEP_INTO || eOperation == DEBUG_STEP_OVER) && this->FindLine(Frame.uAddress, &Line, &pFile);
	LINEINFO Here;
	this->bInSystem = this->FindLine(Frame.uAddress, &Here) && Here.bSystem;
	if((eOperation == DEBUG_STEP_INTO || eOperation == DEBUG_STEP_OVER) && !bStepLine)
	{
		this->RunToSource();
		return;
	}
	if(bStepLine)
	{
		this->uStepStart = Line.uStart;
		this->uStepEnd = Line.uEnd;
		this->uStepLine = Line.uLine;
		this->StepPath = pFile->FilePath(Line.uFile);
		this->bStepping = true;
	}
	//The breakpoint where it is now has done its work.
	if(this->IsPlanted(Frame.uAddress))
	{
		DEBUGEVENT Event;
		if(!this->StepOff(this->uThread, &Event))
		{
			this->Handle(&Event);
			return;
		}
		DEBUGREGISTERS Registers;
		if(this->Kernel.GetRegisters(this->uThread, &Registers))
		{
			if(bStepLine && (Registers.uAddress < Line.uStart || Registers.uAddress >= Line.uEnd))
			{
				this->StepHasLeft(Registers.uAddress, Frame.uAddress);
				return;
			}
			if(this->uReturn == Registers.uAddress)	//It was the last instruction of the function.
			{
				this->uReturn = 0;
				this->Land(Registers.uAddress);
				return;
			}
		}
	}
	this->Resume();
}

bool Debugger::RunTo(const char *sPath, uint uLine)
{
	if(this->eState == DEBUG_STARTING)
	{
		this->TargetPath = sPath;
		this->uTargetLine = uLine;
		return true;
	}
	BREAKPOINT Target;
	Target.Path = sPath;
	Target.uLine = uLine;
	this->PlaceBreakpoint(&Target);
	if(this->eState != DEBUG_STOPPED || !Target.bPlaced)
	{
		return false;
	}
	this->Targets = Target.Addresses;
	this->Continue(DEBUG_GO);
	return true;
}

void Debugger::Break(void)
{
	if(this->eState == DEBUG_RUNNING)
	{
		this->bApplyOnly = false;
		(void)this->Kernel.Break();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
