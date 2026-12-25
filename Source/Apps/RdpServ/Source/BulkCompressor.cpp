////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_BULKCOMPRESSOR_CPP_
#define _RDPSERV_BULKCOMPRESSOR_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of BulkCompressor.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "BulkCompressor.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SHORTEST_MATCH	3
#define MOST_TRIES		12		//Places to look at for each match.
#define GOOD_MATCH		64		//Bytes. Then it does not look further.

//Bits, the first one is the highest of the first byte.
typedef struct _tag_Bit_Output {
	byte *pAt;
	byte *pEnd;
	ui64 uBits;
	uint uCount;
	bool bFull;
} BITOUTPUT;

//At most 32 bits.
static void PutBits(BITOUTPUT *pOut, uint uValue, uint uCount)
{
	pOut->uBits = (pOut->uBits << uCount) | uValue;
	pOut->uCount += uCount;
	while(pOut->uCount >= 8)
	{
		if(pOut->pAt == pOut->pEnd)
		{
			pOut->bFull = true;
			pOut->uCount = 0;
			return;
		}
		pOut->uCount -= 8;
		*pOut->pAt++ = (byte)(pOut->uBits >> pOut->uCount);
	}
}

static void PutByte(BITOUTPUT *pOut, byte uByte)
{
	if(uByte < 0x80)
	{
		PutBits(pOut, uByte, 8);
		return;
	}
	PutBits(pOut, 0x100 | (uByte & 0x7F), 9);
}

//How far back, and how long. A length from 2^n on is n - 1 ones, a zero, and its lower n bits.
static void PutMatch(BITOUTPUT *pOut, uint uBack, uint uLength)
{
	if(uBack < 64)
	{
		PutBits(pOut, (0x1F << 6) | uBack, 11);
	}
	else if(uBack < 320)
	{
		PutBits(pOut, (0x1E << 8) | (uBack - 64), 13);
	}
	else if(uBack < 2368)
	{
		PutBits(pOut, (0x0E << 11) | (uBack - 320), 15);
	}
	else{
		PutBits(pOut, (0x06 << 16) | (uBack - 2368), 19);
	}
	if(uLength == SHORTEST_MATCH)
	{
		PutBits(pOut, 0, 1);
		return;
	}
	uint uPower = 2;
	while(uLength >> (uPower + 1))
	{
		uPower++;
	}
	PutBits(pOut, ((1u << (uPower - 1)) - 1) << 1, uPower);
	PutBits(pOut, uLength - (1u << uPower), uPower);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

BulkCompressor::BulkCompressor(void)
{
	this->Forget();
}

void BulkCompressor::Forget(void)
{
	this->uAt = 0;
	this->bForget = true;
	memset(this->uLast, 0, sizeof(this->uLast));
}

static inline uint Hash(const byte *pBytes)
{
	const uint uThree = pBytes[0] | (pBytes[1] << 8) | (pBytes[2] << 16);
	return (uThree * 2654435761u) >> 18; //14 bits: BULK_HASHES.
}

//Puts the place uAt in the lists, for the matches after it.
void BulkCompressor::Remember(void)
{
	ushort *pLast = &this->uLast[Hash(this->Memory + this->uAt)];
	this->uBefore[this->uAt] = *pLast;
	*pLast = (ushort)(this->uAt + 1);
}

//The longest one that it finds for what is at uAt. The lists can have places of older packets: those after uAt do not count.
uint BulkCompressor::FindMatch(uint uEnd, uint *pWhere) const
{
	const byte *pHere = this->Memory + this->uAt;
	const uint uMost = uEnd - this->uAt;
	uint uBest = 0;
	uint uPlace = this->uLast[Hash(pHere)];
	for(uint uTry = 0; uTry < MOST_TRIES && uPlace && uPlace - 1 < this->uAt; uTry++)
	{
		const byte *pThere = this->Memory + uPlace - 1;
		if(pThere[uBest] == pHere[uBest])
		{
			uint uLength = 0;
			while(uLength < uMost && pThere[uLength] == pHere[uLength])
			{
				uLength++;
			}
			if(uLength > uBest)
			{
				uBest = uLength;
				*pWhere = uPlace - 1;
				if(uBest == uMost || uBest >= GOOD_MATCH)
				{
					break;
				}
			}
		}
		const uint uNext = this->uBefore[uPlace - 1];
		if(uNext >= uPlace)
		{
			break; //They go back. This one is from before the memory started again.
		}
		uPlace = uNext;
	}
	return (uBest >= SHORTEST_MATCH) ? uBest : 0;
}

uint BulkCompressor::Compress(const byte *pIn, uint uBytes, byte *pOut, uint uSize, uint *pFlags)
{
	if(uBytes < SHORTEST_MATCH || uBytes >= BULK_MEMORY / 2)
	{
		return 0;
	}
	const uint uOldAt = this->uAt;
	const bool bFront = this->uAt + uBytes >= BULK_MEMORY - 1;
	if(bFront)
	{
		this->uAt = 0;
		memset(this->uLast, 0, sizeof(this->uLast));
	}
	const uint uEnd = this->uAt + uBytes;
	memcpy(this->Memory + this->uAt, pIn, uBytes);

	BITOUTPUT Out = { pOut, pOut + ((uSize < uBytes) ? uSize : uBytes - 1), 0, 0, false };
	while(this->uAt < uEnd && !Out.bFull)
	{
		uint uWhere = 0;
		const bool bThree = this->uAt + SHORTEST_MATCH <= uEnd;
		uint uLength = bThree ? this->FindMatch(uEnd, &uWhere) : 0;
		if(!uLength)
		{
			PutByte(&Out, this->Memory[this->uAt]);
			uLength = 1;
		}
		else{
			PutMatch(&Out, this->uAt - uWhere, uLength);
		}
		for(; uLength; uLength--, this->uAt++)
		{
			if(this->uAt + SHORTEST_MATCH <= uEnd)
			{
				this->Remember();
			}
		}
	}
	if(Out.uCount)
	{
		PutBits(&Out, 0, 8 - Out.uCount);
	}
	if(Out.bFull)
	{
		//The client will not have it in its memory.
		if(bFront)
		{
			memset(this->uLast, 0, sizeof(this->uLast));
		}
		this->uAt = uOldAt;
		return 0;
	}
	*pFlags = BULK_64K | BULK_COMPRESSED | (this->bForget ? BULK_FORGET : 0) | ((bFront || this->bForget) ? BULK_FRONT : 0);
	this->bForget = false;
	return (uint)(Out.pAt - pOut);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
