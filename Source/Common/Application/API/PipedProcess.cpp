////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_PIPEDPROCESS_CPP_
#define _API_PIPEDPROCESS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of PipedProcess.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "PipedProcess.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ProcessInput::ProcessInput(void)
{
	this->uId = INPUT_NONE;
	this->bEnded = false;
}

ProcessInput::~ProcessInput(void)
{
	this->Close();
}

bool ProcessInput::Create(uint uSize)
{
	this->Close();
	this->uId = SysCall(SYS_INPUT_CREATE, uSize);
	return this->uId != INPUT_NONE;
}

bool ProcessInput::Write(const void *pIn, uint uBytes)
{
	return this->uId && !this->bEnded && SysCall(SYS_INPUT_WRITE, this->uId, (uintptr_t)pIn, uBytes) != 0;
}

//The id stays, because the process can start after this.
void ProcessInput::End(void)
{
	if(this->uId && !this->bEnded)
	{
		this->bEnded = true;
		SysCall(SYS_INPUT_END, this->uId);
	}
}

void ProcessInput::Close(void)
{
	this->End();
	if(this->uId)
	{
		SysCall(SYS_INPUT_END, this->uId); //If nobody had it. Otherwise it does not find it.
	}
	this->uId = INPUT_NONE;
	this->bEnded = false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

PipedProcess::PipedProcess(void)
{
	this->uId = 0;
}

PipedProcess::~PipedProcess(void)
{
	this->Close();
}

uint PipedProcess::Start(const char *sPath, const char *sArguments, const void *pInput, uint uInputBytes)
{
	ProcessInput Input;
	if(uInputBytes && (uInputBytes > PIPE_MAX_INPUT || !Input.Create(uInputBytes) || !Input.Write(pInput, uInputBytes)))
	{
		return PROCESS_NO_MEMORY;
	}
	return this->StartWithInput(sPath, sArguments, Input.Id());
}

uint PipedProcess::StartWithInput(const char *sPath, const char *sArguments, uint uInputId)
{
	this->Close();
	return SysCall(SYS_PIPE_START, (uintptr_t)sPath, (uintptr_t)sArguments, uInputId, (uintptr_t)&this->uId);
}

uint PipedProcess::Read(void *pOut, uint uBytes, uint uTimeout)
{
	return this->uId ? SysCall(SYS_PIPE_READ, this->uId, (uintptr_t)pOut, uBytes, uTimeout) : PIPE_ERROR;
}

uint PipedProcess::Close(int *pExitCode)
{
	int iExitCode = 0;
	const uint uResult = this->uId ? SysCall(SYS_PIPE_CLOSE, this->uId, (uintptr_t)&iExitCode) : (uint)PROCESS_NOT_FOUND;
	this->uId = 0;
	if(pExitCode)
	{
		*pExitCode = iExitCode;
	}
	return uResult;
}

uint GetPipeInput(void *pOut, uint uBytes)
{
	return SysCall(SYS_PIPE_GETINPUT, (uintptr_t)pOut, uBytes);
}

bool HasPipeInput(void)
{
	return (SysCall(SYS_PIPE_GETSTATE) & PIPESTATE_INPUT) != 0;
}

bool IsOutputPiped(void)
{
	return (SysCall(SYS_PIPE_GETSTATE) & PIPESTATE_OUTPUT) != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
