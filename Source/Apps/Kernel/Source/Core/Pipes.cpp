////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PIPES_CPP_
#define _PIPES_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Pipes.h. They only run on the first CPU, and only switch where they wait: see Scheduler.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/SysCall.H"

#include "Pipes.h"
#include "Loader.H"
#include "MemoryManager.h"

#include "../Drivers/Consoles.h"
#include "../Drivers/Timer.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static PIPE *gPipes;

static PIPE *Find(uint uId)
{
	const uint uReaderId = CurrentProcessId();
	PIPE *pPipe = gPipes;
	while(pPipe && !(pPipe->uWriterId == uId && pPipe->uReaderId == uReaderId && uId))
	{
		pPipe = pPipe->pNext;
	}
	return pPipe;
}

static void Free(PIPE *pPipe)
{
	for(PIPE **ppLink = &gPipes; *ppLink; ppLink = &(*ppLink)->pNext)
	{
		if(*ppLink == pPipe)
		{
			*ppLink = pPipe->pNext;
			break;
		}
	}
	if(pPipe->pInput)
	{
		free(pPipe->pInput);
	}
	free(pPipe);
}

//Once both ends are done with it.
static void FreeIfUnused(PIPE *pPipe)
{
	if(pPipe->bEnded && !pPipe->uReaderId && !pPipe->uWaiters)
	{
		Free(pPipe);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint Pipes::Start(const char *sPath, const char *sArguments, const void *pInput, uint uInputBytes, uint *pId)
{
	PIPE *pPipe = (PIPE *)calloc(1, sizeof(PIPE));
	if(!pPipe)
	{
		return PROCESS_NO_MEMORY;
	}
	if(uInputBytes)
	{
		pPipe->pInput = (byte *)malloc(uInputBytes);
		if(!pPipe->pInput)
		{
			free(pPipe);
			return PROCESS_NO_MEMORY;
		}
		memcpy(pPipe->pInput, pInput, uInputBytes);
		pPipe->uInputBytes = uInputBytes;
	}
	pPipe->uReaderId = CurrentProcessId();
	pPipe->pNext = gPipes;
	gPipes = pPipe;

	uint uId = 0;
	const uint uResult = StartApplication(sPath, sArguments, &uId, false, NULL, pPipe);
	if(uResult != PROCESS_EXITED)
	{
		Free(pPipe);
		return uResult;
	}
	pPipe->uWriterId = uId;
	*pId = uId;
	return PROCESS_EXITED;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint Pipes::Read(uint uId, void *pOut, uint uBytes, uint uTimeout)
{
	PIPE *pPipe = Find(uId);
	if(!pPipe || uBytes == 0)
	{
		return PIPE_ERROR;
	}

	const uint uStart = GetTickCount();
	bool bStopped = false;
	pPipe->uWaiters++;
	uint uSeen = pPipe->Changed.uGeneration;
	while(!pPipe->uCount && !pPipe->bEnded && pPipe->uReaderId && !bStopped)
	{
		const uint uPassed = GetTickCount() - uStart;
		bStopped = (uTimeout != WAIT_FOREVER && uPassed >= uTimeout)
			|| Scheduler::Wait(&pPipe->Changed, uSeen, (uTimeout == WAIT_FOREVER) ? WAIT_FOREVER : uTimeout - uPassed, true) == WAKE_KILLED;
		uSeen = pPipe->Changed.uGeneration;
	}
	pPipe->uWaiters--;
	if(!pPipe->uReaderId) //Another thread closed it.
	{
		FreeIfUnused(pPipe);
		return PIPE_ERROR;
	}
	if(!pPipe->uCount)
	{
		return pPipe->bEnded ? 0 : PIPE_TIMEOUT;
	}

	uint uDone = 0;
	while(uDone < uBytes && pPipe->uCount)
	{
		uint uPart = PIPE_SIZE - pPipe->uFirst; //Until the end of Text.
		uPart = (uPart > pPipe->uCount) ? pPipe->uCount : uPart;
		uPart = (uPart > uBytes - uDone) ? uBytes - uDone : uPart;
		memcpy((byte *)pOut + uDone, pPipe->Text + pPipe->uFirst, uPart);
		pPipe->uFirst = (pPipe->uFirst + uPart) % PIPE_SIZE;
		pPipe->uCount -= uPart;
		uDone += uPart;
	}
	Scheduler::WakeAll(&pPipe->Changed); //There is room again.
	return uDone;
}

uint Pipes::Close(uint uId, int *pExitCode)
{
	PIPE *pPipe = Find(uId);
	if(!pPipe)
	{
		return PROCESS_NOT_FOUND;
	}
	const uint uResult = pPipe->bEnded ? pPipe->uResult : (uint)PROCESS_RUNNING;
	*pExitCode = pPipe->iExitCode;
	if(!pPipe->bEnded)
	{
		(void)KillProcess(uId);
	}
	pPipe->uReaderId = 0;
	Scheduler::WakeAll(&pPipe->Changed);
	FreeIfUnused(pPipe);
	return uResult;
}

void Pipes::CloseReader(uint uProcessId)
{
	PIPE *pNext;
	for(PIPE *pPipe = gPipes; pPipe; pPipe = pNext)
	{
		pNext = pPipe->pNext;
		if(pPipe->uReaderId == uProcessId && uProcessId)
		{
			if(!pPipe->bEnded)
			{
				(void)KillProcess(pPipe->uWriterId);
			}
			pPipe->uReaderId = 0;
			Scheduler::WakeAll(&pPipe->Changed);
			FreeIfUnused(pPipe);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

PIPE *Pipes::Current(void)
{
	return Consoles::Current()->pPipe;
}

//The pipe stays meanwhile: the console only lets go of it when the process has exited.
void Pipes::Write(PIPE *pPipe, const char *pText, uint uBytes)
{
	while(uBytes && pPipe->uReaderId)
	{
		const uint uSeen = pPipe->Changed.uGeneration;
		if(pPipe->uCount == PIPE_SIZE)
		{
			if(Scheduler::Wait(&pPipe->Changed, uSeen, WAIT_FOREVER, true) == WAKE_KILLED)
			{
				return;
			}
			continue;
		}
		const uint uAt = (pPipe->uFirst + pPipe->uCount) % PIPE_SIZE;
		uint uPart = (uAt >= pPipe->uFirst) ? PIPE_SIZE - uAt : pPipe->uFirst - uAt;
		uPart = (uPart > uBytes) ? uBytes : uPart;
		memcpy(pPipe->Text + uAt, pText, uPart);
		pPipe->uCount += uPart;
		pText += uPart;
		uBytes -= uPart;
		Scheduler::WakeAll(&pPipe->Changed);
	}
}

uint Pipes::GetInput(void *pOut, uint uBytes)
{
	PIPE *pPipe = Current();
	if(!pPipe)
	{
		return 0;
	}
	const uint uLeft = pPipe->uInputBytes - pPipe->uInputRead;
	uBytes = (uBytes > uLeft) ? uLeft : uBytes;
	if(uBytes)
	{
		memcpy(pOut, pPipe->pInput + pPipe->uInputRead, uBytes);
		pPipe->uInputRead += uBytes;
	}
	return uBytes;
}

void Pipes::WriterEnded(PIPE *pPipe, uint uResult, int iExitCode)
{
	pPipe->bEnded = true;
	pPipe->uResult = uResult;
	pPipe->iExitCode = iExitCode;
	Scheduler::WakeAll(&pPipe->Changed);
	FreeIfUnused(pPipe);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
