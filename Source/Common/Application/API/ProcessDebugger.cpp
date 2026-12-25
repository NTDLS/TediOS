////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_PROCESSDEBUGGER_CPP_
#define _API_PROCESSDEBUGGER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See ProcessDebugger.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../STDLib.H"
#include "ProcessDebugger.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ProcessDebugger::ProcessDebugger(void)
{
	this->uId = 0;
}

ProcessDebugger::~ProcessDebugger(void)
{
	this->End();
}

bool ProcessDebugger::Expect(const char *sPath)
{
	this->End();
	this->uId = SysCall(SYS_DEBUG_EXPECT, (uintptr_t)sPath);
	return this->uId != 0;
}

void ProcessDebugger::End(bool bTerminate)
{
	if(this->uId)
	{
		SysCall(SYS_DEBUG_END, this->uId, bTerminate);
		this->uId = 0;
	}
}

bool ProcessDebugger::Wait(uint uTimeout, DEBUGEVENT *pOut)
{
	return this->uId && SysCall(SYS_DEBUG_WAIT, this->uId, uTimeout, (uintptr_t)pOut) != 0;
}

bool ProcessDebugger::Continue(void)
{
	DEBUGCONTINUE How;
	memset(&How, 0, sizeof(How));
	return SysCall(SYS_DEBUG_CONTINUE, this->uId, (uintptr_t)&How) != 0;
}

bool ProcessDebugger::Step(uint uThread, ui64 uFrom, ui64 uTo, bool bOnly)
{
	DEBUGCONTINUE How;
	How.uThread = uThread;
	How.uFlags = DEBUGCONTINUE_STEP | (bOnly ? DEBUGCONTINUE_ONLY : 0);
	How.uFrom = uFrom;
	How.uTo = uTo;
	return SysCall(SYS_DEBUG_CONTINUE, this->uId, (uintptr_t)&How) != 0;
}

bool ProcessDebugger::Break(void)
{
	return SysCall(SYS_DEBUG_BREAK, this->uId) != 0;
}

uint ProcessDebugger::Read(ui64 uAddress, void *pOut, uint uBytes)
{
	uint uDone = 0;
	while(uDone < uBytes)
	{
		const uint uPart = (uBytes - uDone < DEBUG_MAX_DATA) ? uBytes - uDone : DEBUG_MAX_DATA;
		const uint uRead = SysCall(SYS_DEBUG_READ, this->uId, uAddress + uDone, (uintptr_t)pOut + uDone, uPart);
		uDone += uRead;
		if(uRead < uPart)
		{
			break;
		}
	}
	return uDone;
}

bool ProcessDebugger::Write(ui64 uAddress, const void *pIn, uint uBytes)
{
	return SysCall(SYS_DEBUG_WRITE, this->uId, uAddress, (uintptr_t)pIn, uBytes) != 0;
}

bool ProcessDebugger::GetRegisters(uint uThread, DEBUGREGISTERS *pOut)
{
	return SysCall(SYS_DEBUG_GETREGISTERS, this->uId, uThread, (uintptr_t)pOut) != 0;
}

bool ProcessDebugger::SetRegisters(uint uThread, const DEBUGREGISTERS *pIn)
{
	return SysCall(SYS_DEBUG_SETREGISTERS, this->uId, uThread, (uintptr_t)pIn) != 0;
}

uint ProcessDebugger::ListThreads(DEBUGTHREAD *pOut, uint uMaxCount)
{
	return SysCall(SYS_DEBUG_LISTTHREADS, this->uId, (uintptr_t)pOut, uMaxCount);
}

uint ProcessDebugger::ListModules(DEBUGMODULE *pOut, uint uMaxCount)
{
	return SysCall(SYS_DEBUG_LISTMODULES, this->uId, (uintptr_t)pOut, uMaxCount);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
