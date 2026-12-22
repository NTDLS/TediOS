////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _KERNEL_RANDOM_CPP_
#define _KERNEL_RANDOM_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Random.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/Crypto/ChaCha20.h"
#include "../../../../Common/Crypto/Sha256.h"

#include "Processor.h"
#include "Random.h"
#include "Scheduler.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define EVENTS			64
#define CPUID_RDRAND	(1u << 30)	//In ecx of function 1.
#define HARDWARE_WORDS	4			//Of 8 bytes, from rdrand.
#define RDRAND_TRIES	10			//It can be empty for a moment.

static volatile ui64 gEvents[EVENTS];	//A circle. Two CPUs can write the same one: then one event is lost, which does not matter.
static volatile uint gEventCount;
static byte gKey[CHACHA20_KEY];			//From the previous request.
static ui64 gRequests;
static MUTEX gRandomLock;				//For the key: two processes must not get the same numbers.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static inline ui64 Cycles(void)
{
	uint uLow, uHigh;
	__asm__ volatile ("rdtsc" : "=a" (uLow), "=d" (uHigh));
	return ((ui64)uHigh << 32) | uLow;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//A circle keeps something of every older event too: its place is rotated, not overwritten.
void Random::AddInterrupt(uint uNumber)
{
	volatile ui64 *pEvent = &gEvents[gEventCount++ % EVENTS];
	*pEvent = ((*pEvent << 7) | (*pEvent >> 57)) ^ Cycles() ^ ((ui64)uNumber << 56);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The random numbers of the processor itself. They are only mixed in, so it does not matter how good they are.
static void AddHardware(Sha256 *pHash)
{
	cpu_info_t Info;
	CPU->ID(1, &Info);
	if(!(Info.cpuid_ecx & CPUID_RDRAND))
	{
		return;
	}
	for(uint uWord = 0; uWord < HARDWARE_WORDS; uWord++)
	{
		ui64 uValue = 0;
		byte bValid = 0;
		for(uint uTry = 0; uTry < RDRAND_TRIES && !bValid; uTry++)
		{
			__asm__ volatile ("rdrand %0; setc %1" : "=r" (uValue), "=qm" (bValid) : : "cc");
		}
		pHash->Add(&uValue, sizeof(uValue));
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Random::Get(void *pOut, size_t uBytes)
{
	MutexGuard Guard(&gRandomLock);
	Sha256 Hash;
	const ui64 uNow[2] = { Cycles(), ++gRequests };
	Hash.Add(gKey, sizeof(gKey));
	Hash.Add((const void *)gEvents, sizeof(gEvents));
	Hash.Add(uNow, sizeof(uNow));
	AddHardware(&Hash);
	byte Key[SHA256_SIZE];
	Hash.Finish(Key);

	//The first block of the stream is for the next key, the rest for the process.
	static const byte Nonce[CHACHA20_NONCE] = { 0 };
	ChaCha20(Key, Nonce, 0, NULL, gKey, sizeof(gKey));
	ChaCha20(Key, Nonce, 1, NULL, pOut, uBytes);
	memset(Key, 0, sizeof(Key));
	__asm__ volatile ("" : : "r" (Key) : "memory"); //Else the compiler leaves the memset() out.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
