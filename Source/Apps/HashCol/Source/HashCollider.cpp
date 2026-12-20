////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _HASHCOLLIDER_CPP_
#define _HASHCOLLIDER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Reverse SHA1 lookup. Tries every text of printable characters, one length after the other, until it finds one
        with the requested hash.
    The texts of one length are split by their first character, over one thread for each CPU. Each thread takes the
        next first character that no thread has taken yet, and tries every text that starts with it. The thread of the
        application only waits for them, and displays how far they are. "abc" has the hash
        a9993e364706816aba3e25717850c26c9cd0d89d.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/Application/API.h"

#include "../../../Common/SHA1/SHA1.h"
#include "HashCollider.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define FIRST_CHARACTER		32	//Space.
#define LAST_CHARACTER		126	//~
#define CHARACTER_COUNT		(LAST_CHARACTER - FIRST_CHARACTER + 1)
#define PUBLISH_EVERY		1024	//Hashes between updates of the count, which the other CPUs read.
#define PROGRESS_INTERVAL	500		//Milliseconds.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool HashCollider::Initialize(const unsigned char *sHash)
{
	const uint uHashLength = strlen((const char *)sHash);
	if(uHashLength != 40)
	{
		printf("The hash length must be 40 characters, you supplied %u.\n", uHashLength);
		return false;
	}

	memset(this, 0, sizeof(HashCollider));
	char sPart[3] = {0, 0, 0};
	for(uint uPart = 0; uPart < 20; uPart++)
	{
		sPart[0] = sHash[uPart * 2];
		sPart[1] = sHash[uPart * 2 + 1];
		this->sGoalDigest[uPart] = HexToDec(sPart);
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Tries every text of the current length that starts with cFirst. False if it stopped without a match.
bool HashCollider::SearchPrefix(WORKER *pWorker, unsigned char cFirst)
{
	const uint uLength = this->uLength;
	unsigned char sText[HASHCOL_MAX_LENGTH + 1];
	unsigned char sDigest[20];
	SHA1_CTX Context;

	memset(sText, FIRST_CHARACTER, uLength);
	sText[0] = cFirst;
	sText[uLength] = '\0';

	uint uHashes = 0;
	for(;;)
	{
		SHA1Init(&Context);
		SHA1Update(&Context, sText, uLength);
		SHA1Final(sDigest, &Context);
		if(memcmp(sDigest, this->sGoalDigest, 20) == 0)
		{
			if(AtomicCompareSwap(&this->uFound, 0, 1) == 0)
			{
				memcpy(this->sFound, sText, uLength + 1);
			}
			this->uStop = 1;
			pWorker->uHashes += uHashes + 1;
			return true;
		}

		if(++uHashes == PUBLISH_EVERY)
		{
			pWorker->uHashes += uHashes;
			uHashes = 0;
			if(this->uStop)
			{
				return false;
			}
		}

		//The next text, the last character counts fastest. The first one stays.
		uint uPosition = uLength - 1;
		while(uPosition > 0 && sText[uPosition] == LAST_CHARACTER)
		{
			sText[uPosition--] = FIRST_CHARACTER;
		}
		if(uPosition == 0)
		{
			pWorker->uHashes += uHashes;
			return false;
		}
		sText[uPosition]++;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int HashCollider::WorkerThread(void *pArgument)
{
	WORKER *pWorker = (WORKER *)pArgument;
	HashCollider *pThis = pWorker->pOwner;
	while(!pThis->uStop)
	{
		const uint uFirst = AtomicAdd(&pThis->uNextFirst, 1);
		if(uFirst > LAST_CHARACTER)
		{
			break; //Every first character is taken.
		}
		if(pThis->SearchPrefix(pWorker, (unsigned char)uFirst))
		{
			break;
		}
	}
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void HashCollider::ShowProgress(uint uStart)
{
	uint uHashes = this->uTotalHashes;
	for(uint uWorker = 0; uWorker < this->uWorkers; uWorker++)
	{
		uHashes += this->Workers[uWorker].uHashes;
	}
	uint uTaken = this->uNextFirst - FIRST_CHARACTER;
	if(uTaken > CHARACTER_COUNT)
	{
		uTaken = CHARACTER_COUNT;
	}
	const uint uPassed = GetTickCount() - uStart;
	const uint uRate = (uPassed == 0) ? 0 : (uHashes < 4000000) ? (uHashes * 1000) / uPassed : (uHashes / uPassed) * 1000;
	printf("Length %u: %u of %u started, %u hashes, %u per second.  \r", this->uLength, uTaken, CHARACTER_COUNT,
		uHashes, uRate);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool HashCollider::Run(uint uMaxLength, uint uThreads)
{
	if(uMaxLength > HASHCOL_MAX_LENGTH)
	{
		uMaxLength = HASHCOL_MAX_LENGTH;
	}
	if(uThreads < 1)
	{
		uThreads = 1;
	}
	if(uThreads > HASHCOL_MAX_THREADS)
	{
		uThreads = HASHCOL_MAX_THREADS;
	}
	printf("Searching texts up to %u characters long with %u thread%s.\n", uMaxLength, uThreads, (uThreads == 1) ? "" : "s");

	Keyboard::KillCommand(false);
	const uint uStart = GetTickCount();
	for(this->uLength = 1; this->uLength <= uMaxLength && !this->uStop; this->uLength++)
	{
		this->uNextFirst = FIRST_CHARACTER;
		this->uWorkers = 0;
		for(uint uWorker = 0; uWorker < uThreads; uWorker++)
		{
			WORKER *pWorker = &this->Workers[this->uWorkers];
			pWorker->pOwner = this;
			pWorker->uHashes = 0;
			if(!CreateThread(WorkerThread, pWorker, &pWorker->uId))
			{
				break;
			}
			this->uWorkers++;
		}
		if(this->uWorkers == 0) //No memory for a thread: do it in this one.
		{
			this->Workers[0].pOwner = this;
			this->Workers[0].uHashes = 0;
			this->uWorkers = 1;
			(void)WorkerThread(&this->Workers[0]);
		}
		else{
			for(uint uWorker = 0; uWorker < this->uWorkers; uWorker++)
			{
				int iExitCode;
				while(WaitThread(this->Workers[uWorker].uId, PROGRESS_INTERVAL, &iExitCode) == PROCESS_RUNNING)
				{
					if(Keyboard::KillCommand())
					{
						this->uStop = 1;
					}
					this->ShowProgress(uStart);
				}
			}
		}
		this->ShowProgress(uStart);
		for(uint uWorker = 0; uWorker < this->uWorkers; uWorker++)
		{
			this->uTotalHashes += this->Workers[uWorker].uHashes;
		}
		this->uWorkers = 0;
		printf("\n");
	}

	const uint uPassed = GetTickCount() - uStart;
	printf("%u hashes in %u.%03u s.\n", this->uTotalHashes, uPassed / 1000, uPassed % 1000);
	if(this->uFound)
	{
		printf("Found perfect match: [%s]\n", this->sFound);
		return true;
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
