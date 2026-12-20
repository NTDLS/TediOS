////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _HASHCOLLIDER_H_
#define _HASHCOLLIDER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Types.H"
#include "../../../Common/Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define HASHCOL_MAX_LENGTH	8
#define HASHCOL_MAX_THREADS	16

class HashCollider {
public:
	bool Initialize(const unsigned char *sHash);
	bool Run(uint uMaxLength, uint uThreads); //False if there was no match, or CTRL+C came first.

private:
	struct WORKER {
		HashCollider *pOwner;
		volatile uint uHashes;
		uint uId;
	};

	static int WorkerThread(void *pArgument);
	bool SearchPrefix(WORKER *pWorker, unsigned char cFirst);
	void ShowProgress(uint uStart);

	unsigned char sGoalDigest[20];
	uint uLength;					//Of the texts that are tried now.
	volatile uint uNextFirst;		//The first character that the next free thread takes on.
	volatile uint uStop;			//1 once one thread found it, or CTRL+C came.
	volatile uint uFound;
	unsigned char sFound[HASHCOL_MAX_LENGTH + 1];
	WORKER Workers[HASHCOL_MAX_THREADS];
	uint uWorkers;
	uint uTotalHashes;				//Of the lengths that are done.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
