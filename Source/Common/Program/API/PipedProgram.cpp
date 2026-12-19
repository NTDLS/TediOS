////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_PIPEDPROGRAM_CPP_
#define _API_PIPEDPROGRAM_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of PipedProgram.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "PipedProgram.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

PipedProgram::PipedProgram(void)
{
	this->uId = 0;
}

PipedProgram::~PipedProgram(void)
{
	this->Close();
}

uint PipedProgram::Start(const char *sPath, const char *sArguments, const void *pInput, uint uInputBytes)
{
	this->Close();
	return SysCall(SYS_PIPE_START, (uint)sPath, (uint)sArguments, (uint)pInput, uInputBytes, (uint)&this->uId);
}

uint PipedProgram::Read(void *pOut, uint uBytes, uint uTimeout)
{
	return this->uId ? SysCall(SYS_PIPE_READ, this->uId, (uint)pOut, uBytes, uTimeout) : PIPE_ERROR;
}

uint PipedProgram::Close(int *pExitCode)
{
	int iExitCode = 0;
	const uint uResult = this->uId ? SysCall(SYS_PIPE_CLOSE, this->uId, (uint)&iExitCode) : (uint)PROGRAM_NOT_FOUND;
	this->uId = 0;
	if(pExitCode)
	{
		*pExitCode = iExitCode;
	}
	return uResult;
}

uint GetPipeInput(void *pOut, uint uBytes)
{
	return SysCall(SYS_PIPE_GETINPUT, (uint)pOut, uBytes);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
