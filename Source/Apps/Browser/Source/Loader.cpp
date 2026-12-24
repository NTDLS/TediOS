////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BROWSER_LOADER_CPP_
#define _BROWSER_LOADER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Loader.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"

#include "Connections.h"
#include "Loader.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define LOADER_STACK	(2 * THREAD_STACK_SIZE)	//An address has 2 KB, and there are several in HttpFetch(), below TLS.

#define CLEANUP_TIME	5000	//How often a thread without work closes old connections.

#define STATE_WAITING	0
#define STATE_RUNNING	1
#define STATE_DONE		2

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Loader::Loader(void)
{
	memset(&this->Lock, 0, sizeof(this->Lock));
	memset(&this->HasWork, 0, sizeof(this->HasWork));
	this->pFirst = NULL;
}

bool Loader::Start(void)
{
	uint uStarted = 0;
	for(uint uThread = 0; uThread < LOADER_THREADS; uThread++)
	{
		uint uId;
		uStarted += CreateThread(Loader::ThreadMain, this, &uId, LOADER_STACK) ? 1 : 0;
	}
	return uStarted > 0;
}

void Loader::Free(LOADJOB *pJob)
{
	free(pJob->sPost);
	delete pJob->pImage;
	delete pJob;
}

LOADJOB *Loader::Add(uint uKind, const char *sUrl, const char *sPost, bool bLocal, uint uIndex)
{
	LOADJOB *pJob = new LOADJOB;
	if(!pJob)
	{
		return NULL;
	}
	pJob->uKind = uKind;
	pJob->uIndex = uIndex;
	CopyText(pJob->sUrl, sizeof(pJob->sUrl), sUrl);
	pJob->sPost = sPost ? CopyString(sPost) : NULL;
	pJob->bLocal = bLocal;
	pJob->Progress.bCancel = false;
	pJob->Progress.uReceived = 0;
	pJob->Progress.uTotal = 0;
	pJob->pImage = NULL;
	pJob->uState = STATE_WAITING;
	pJob->pNext = NULL;

	MutexGuard Guard(&this->Lock);
	LOADJOB **ppLast = &this->pFirst;
	while(*ppLast)
	{
		ppLast = &(*ppLast)->pNext;
	}
	*ppLast = pJob;
	this->HasWork.Set();
	return pJob;
}

LOADJOB *Loader::TakeDone(void)
{
	MutexGuard Guard(&this->Lock);
	for(LOADJOB **ppJob = &this->pFirst; *ppJob; ppJob = &(*ppJob)->pNext)
	{
		LOADJOB *pJob = *ppJob;
		if(pJob->uState == STATE_DONE && !pJob->Progress.bCancel)
		{
			*ppJob = pJob->pNext;
			return pJob;
		}
	}
	return NULL;
}

//A job that runs belongs to its thread, which frees it when it sees that it was cancelled.
void Loader::CancelAll(void)
{
	MutexGuard Guard(&this->Lock);
	LOADJOB **ppJob = &this->pFirst;
	while(*ppJob)
	{
		LOADJOB *pJob = *ppJob;
		if(pJob->uState == STATE_RUNNING)
		{
			pJob->Progress.bCancel = true;
			ppJob = &pJob->pNext;
		}
		else{
			*ppJob = pJob->pNext;
			Free(pJob);
		}
	}
}

uint Loader::Pending(void)
{
	MutexGuard Guard(&this->Lock);
	uint uCount = 0;
	for(LOADJOB *pJob = this->pFirst; pJob; pJob = pJob->pNext)
	{
		uCount += pJob->Progress.bCancel ? 0 : 1;
	}
	return uCount;
}

uint Loader::Received(void)
{
	MutexGuard Guard(&this->Lock);
	uint uBytes = 0;
	for(LOADJOB *pJob = this->pFirst; pJob; pJob = pJob->pNext)
	{
		uBytes += pJob->Progress.bCancel ? 0 : pJob->Progress.uReceived;
	}
	return uBytes;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int Loader::ThreadMain(void *pArgument)
{
	((Loader *)pArgument)->Work();
	return 0;
}

//Each thread takes the first job that waits, until the process exits.
void Loader::Work(void)
{
	while(true)
	{
		this->Lock.Lock();
		LOADJOB *pJob = this->pFirst;
		while(pJob && pJob->uState != STATE_WAITING)
		{
			pJob = pJob->pNext;
		}
		if(pJob)
		{
			pJob->uState = STATE_RUNNING;
		}
		else{
			this->HasWork.Reset();
		}
		this->Lock.Unlock();

		if(!pJob)
		{
			if(!this->HasWork.Wait(CLEANUP_TIME))
			{
				Connections::CloseOld();
				Sleep(50); //If it was CTRL+C: the application is about to exit.
			}
			continue;
		}
		Run(pJob);

		this->Lock.Lock();
		pJob->uState = STATE_DONE;
		if(pJob->Progress.bCancel)
		{
			LOADJOB **ppJob = &this->pFirst;
			while(*ppJob != pJob)
			{
				ppJob = &(*ppJob)->pNext;
			}
			*ppJob = pJob->pNext;
			Free(pJob);
		}
		this->Lock.Unlock();
	}
}

void Loader::Run(LOADJOB *pJob)
{
	HttpResponse *pResponse = &pJob->Response;
	HttpFetch(pJob->sUrl, pJob->sPost, pJob->bLocal, pJob->uKind != LOAD_PAGE, &pJob->Progress, pResponse);
	if(pJob->uKind == LOAD_IMAGE && !pResponse->Failed() && pResponse->uStatus < 400)
	{
		Image *pImage = new Image();
		if(pImage && pImage->LoadMemory(pResponse->Body.Text(), pResponse->Body.Length()))
		{
			pJob->pImage = pImage;
		}
		else{
			delete pImage;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
