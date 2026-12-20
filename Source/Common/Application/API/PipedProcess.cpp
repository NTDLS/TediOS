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
	this->Close();
	return SysCall(SYS_PIPE_START, (uintptr_t)sPath, (uintptr_t)sArguments, (uintptr_t)pInput, uInputBytes, (uintptr_t)&this->uId);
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

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
