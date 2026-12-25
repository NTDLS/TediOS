////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PIPES_CPP_
#define _PIPES_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Pipes.h. They run on every CPU, with gPipesLock, which a thread gives back while it waits for text.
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
static INPUT *gInputs;
static uint gNextInput = 1;
MUTEX gPipesLock;	//For all of them. Code that has it does not kill processes, which can take gDisplayLock.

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

uint Pipes::Start(const char *sPath, const char *sArguments, uint uInputId, uint *pId)
{
	PIPE *pPipe = (PIPE *)calloc(1, sizeof(PIPE));
	if(!pPipe)
	{
		return PROCESS_NO_MEMORY;
	}
	pPipe->uReaderId = CurrentProcessId();
	pPipe->uWaiters = 1; //This thread: the other process can end before this is done.
	{
		MutexGuard Guard(&gPipesLock);
		pPipe->pNext = gPipes;
		gPipes = pPipe;
	}

	uint uId = 0;
	const uint uResult = StartApplication(sPath, sArguments, &uId, false, NULL, pPipe, uInputId);
	{
		MutexGuard Guard(&gPipesLock);
		pPipe->uWaiters--;
		if(uResult != PROCESS_EXITED)
		{
			Free(pPipe);
			return uResult;
		}
		pPipe->uWriterId = uId;
		FreeIfUnused(pPipe);
	}
	*pId = uId;
	return PROCESS_EXITED;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint Pipes::Read(uint uId, void *pOut, uint uBytes, uint uTimeout)
{
	MutexGuard Guard(&gPipesLock);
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
		Scheduler::Unlock(&gPipesLock);
		bStopped = (uTimeout != WAIT_FOREVER && uPassed >= uTimeout)
			|| Scheduler::Wait(&pPipe->Changed, uSeen, (uTimeout == WAIT_FOREVER) ? WAIT_FOREVER : uTimeout - uPassed, true) == WAKE_KILLED;
		Scheduler::Lock(&gPipesLock);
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
	uint uResult;
	{
		MutexGuard Guard(&gPipesLock);
		PIPE *pPipe = Find(uId);
		if(!pPipe)
		{
			return PROCESS_NOT_FOUND;
		}
		uResult = pPipe->bEnded ? pPipe->uResult : (uint)PROCESS_RUNNING;
		*pExitCode = pPipe->iExitCode;
		pPipe->uReaderId = 0;
		Scheduler::WakeAll(&pPipe->Changed);
		FreeIfUnused(pPipe);
	}
	if(uResult == PROCESS_RUNNING)
	{
		(void)KillProcess(uId);
	}
	return uResult;
}

//Closes one pipe that the process reads from. Returns false if there is none left. *pWriterId is the process to kill then, or 0.
static bool CloseOneReader(uint uProcessId, uint *pWriterId)
{
	MutexGuard Guard(&gPipesLock);
	PIPE *pPipe = gPipes;
	while(pPipe && pPipe->uReaderId != uProcessId)
	{
		pPipe = pPipe->pNext;
	}
	if(!pPipe)
	{
		return false;
	}
	*pWriterId = pPipe->bEnded ? 0 : pPipe->uWriterId;
	pPipe->uReaderId = 0;
	Scheduler::WakeAll(&pPipe->Changed);
	FreeIfUnused(pPipe);
	return true;
}

void Pipes::CloseReader(uint uProcessId)
{
	uint uWriterId;
	while(uProcessId && CloseOneReader(uProcessId, &uWriterId))
	{
		if(uWriterId)
		{
			(void)KillProcess(uWriterId);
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
	MutexGuard Guard(&gPipesLock);
	pPipe->cLast = uBytes ? pText[uBytes - 1] : pPipe->cLast;
	while(uBytes && pPipe->uReaderId)
	{
		const uint uSeen = pPipe->Changed.uGeneration;
		if(pPipe->uCount == PIPE_SIZE)
		{
			Scheduler::Unlock(&gPipesLock);
			const bool bKilled = Scheduler::Wait(&pPipe->Changed, uSeen, WAIT_FOREVER, true) == WAKE_KILLED;
			Scheduler::Lock(&gPipesLock);
			if(bKilled)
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

bool Pipes::IsLineStart(PIPE *pPipe)
{
	return pPipe->cLast == '\0' || pPipe->cLast == '\n';
}

uint Pipes::GetState(void)
{
	return (Current() ? PIPESTATE_OUTPUT : 0) | (CurrentProcess()->pInput ? PIPESTATE_INPUT : 0);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//An input that this process writes. NULL if there is none with that id.
static INPUT *FindInput(uint uId)
{
	const uint uOwnerId = CurrentProcessId();
	INPUT *pInput = gInputs;
	while(pInput && !(pInput->uId == uId && pInput->uOwnerId == uOwnerId && uOwnerId))
	{
		pInput = pInput->pNext;
	}
	return pInput;
}

//Once it is not written and not read any more.
static void FreeIfUnused(INPUT *pInput)
{
	if(pInput->uOwnerId || pInput->uReaders || pInput->uWaiters)
	{
		return;
	}
	for(INPUT **ppLink = &gInputs; *ppLink; ppLink = &(*ppLink)->pNext)
	{
		if(*ppLink == pInput)
		{
			*ppLink = pInput->pNext;
			break;
		}
	}
	free(pInput);
}

uint Pipes::CreateInput(uint uSize)
{
	uSize = (uSize < 1) ? 1 : (uSize > PIPE_MAX_INPUT) ? PIPE_MAX_INPUT : uSize;
	INPUT *pInput = (INPUT *)malloc(sizeof(INPUT) + uSize);
	if(!pInput)
	{
		return 0;
	}
	memset(pInput, 0, sizeof(INPUT));
	pInput->uSize = uSize;
	pInput->uOwnerId = CurrentProcessId();
	MutexGuard Guard(&gPipesLock);
	pInput->uId = gNextInput++;
	if(gNextInput == INPUT_OWN)
	{
		gNextInput = 1;
	}
	pInput->pNext = gInputs;
	gInputs = pInput;
	return pInput->uId;
}

bool Pipes::WriteInput(uint uId, const void *pIn, uint uBytes)
{
	MutexGuard Guard(&gPipesLock);
	INPUT *pInput = FindInput(uId);
	if(!pInput)
	{
		return false;
	}
	const byte *pFrom = (const byte *)pIn;
	bool bStopped = false;
	pInput->uWaiters++;
	while(uBytes && !bStopped)
	{
		if(!pInput->uOwnerId || pInput->bEnded || (pInput->bUsed && !pInput->uReaders)) //Another thread ended it, or nobody reads it any more.
		{
			break;
		}
		if(pInput->uCount == pInput->uSize)
		{
			const uint uSeen = pInput->Changed.uGeneration;
			Scheduler::Unlock(&gPipesLock);
			bStopped = Scheduler::Wait(&pInput->Changed, uSeen, WAIT_FOREVER, true) == WAKE_KILLED;
			Scheduler::Lock(&gPipesLock);
			continue;
		}
		const uint uAt = (uint)(((ui64)pInput->uFirst + pInput->uCount) % pInput->uSize);
		uint uPart = (uAt >= pInput->uFirst) ? pInput->uSize - uAt : pInput->uFirst - uAt;
		uPart = (uPart > uBytes) ? uBytes : uPart;
		memcpy(pInput->Data + uAt, pFrom, uPart);
		pInput->uCount += uPart;
		pFrom += uPart;
		uBytes -= uPart;
		Scheduler::WakeAll(&pInput->Changed);
	}
	pInput->uWaiters--;
	FreeIfUnused(pInput);
	return uBytes == 0;
}

uint Pipes::GetInput(void *pOut, uint uBytes)
{
	INPUT *pInput = CurrentProcess()->pInput; //It stays: the process only gives it back once all of its threads have ended.
	if(!pInput)
	{
		return 0;
	}
	MutexGuard Guard(&gPipesLock);
	while(!pInput->uCount && pInput->uOwnerId && !pInput->bEnded && uBytes)
	{
		const uint uSeen = pInput->Changed.uGeneration;
		Scheduler::Unlock(&gPipesLock);
		const bool bStopped = Scheduler::Wait(&pInput->Changed, uSeen, WAIT_FOREVER, true) == WAKE_KILLED;
		Scheduler::Lock(&gPipesLock);
		if(bStopped)
		{
			return 0;
		}
	}
	uint uDone = 0;
	while(uDone < uBytes && pInput->uCount)
	{
		uint uPart = pInput->uSize - pInput->uFirst; //Until the end of Data.
		uPart = (uPart > pInput->uCount) ? pInput->uCount : uPart;
		uPart = (uPart > uBytes - uDone) ? uBytes - uDone : uPart;
		memcpy((byte *)pOut + uDone, pInput->Data + pInput->uFirst, uPart);
		pInput->uFirst = (pInput->uFirst + uPart) % pInput->uSize;
		pInput->uCount -= uPart;
		uDone += uPart;
	}
	Scheduler::WakeAll(&pInput->Changed); //There is room again.
	return uDone;
}

static void EndInput(INPUT *pInput)
{
	pInput->uOwnerId = 0;
	Scheduler::WakeAll(&pInput->Changed);
	FreeIfUnused(pInput);
}

void Pipes::EndInput(uint uId)
{
	MutexGuard Guard(&gPipesLock);
	INPUT *pInput = FindInput(uId);
	if(pInput && !pInput->bUsed && !pInput->bEnded)
	{
		pInput->bEnded = true; //The process that it is for has not started yet.
		Scheduler::WakeAll(&pInput->Changed);
	}
	else if(pInput)
	{
		::EndInput(pInput);
	}
}

void Pipes::CloseInputs(uint uProcessId)
{
	MutexGuard Guard(&gPipesLock);
	INPUT *pNext;
	for(INPUT *pInput = gInputs; pInput; pInput = pNext)
	{
		pNext = pInput->pNext; //It can be freed now.
		if(uProcessId && pInput->uOwnerId == uProcessId)
		{
			::EndInput(pInput);
		}
	}
}

INPUT *Pipes::Attach(uint uId)
{
	MutexGuard Guard(&gPipesLock);
	INPUT *pInput = (uId == INPUT_OWN) ? CurrentProcess()->pInput : uId ? FindInput(uId) : NULL;
	if(pInput)
	{
		pInput->uReaders++;
		pInput->bUsed = true;
		if(pInput->bEnded && pInput->uOwnerId)
		{
			::EndInput(pInput); //Nobody needs it after this reader.
		}
	}
	return pInput;
}

void Pipes::Detach(INPUT *pInput)
{
	if(pInput)
	{
		MutexGuard Guard(&gPipesLock);
		pInput->uReaders--;
		Scheduler::WakeAll(&pInput->Changed); //The one that writes it can stop.
		FreeIfUnused(pInput);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Pipes::WriterEnded(PIPE *pPipe, uint uResult, int iExitCode)
{
	MutexGuard Guard(&gPipesLock);
	pPipe->bEnded = true;
	pPipe->uResult = uResult;
	pPipe->iExitCode = iExitCode;
	Scheduler::WakeAll(&pPipe->Changed);
	FreeIfUnused(pPipe);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
