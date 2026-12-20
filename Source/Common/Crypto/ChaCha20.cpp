////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CRYPTO_CHACHA20_CPP_
#define _CRYPTO_CHACHA20_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The function of ChaCha20.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "ChaCha20.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#pragma GCC optimize ("O2") //Every byte of a connection goes through it.

static inline uint ReadWord(const byte *pIn)
{
	return pIn[0] | (pIn[1] << 8) | (pIn[2] << 16) | ((uint)pIn[3] << 24);
}

static inline uint RotateLeft(uint uValue, uint uBits)
{
	return (uValue << uBits) | (uValue >> (32 - uBits));
}

static inline void QuarterRound(uint *pA, uint *pB, uint *pC, uint *pD)
{
	*pA += *pB;
	*pD = RotateLeft(*pD ^ *pA, 16);
	*pC += *pD;
	*pB = RotateLeft(*pB ^ *pC, 12);
	*pA += *pB;
	*pD = RotateLeft(*pD ^ *pA, 8);
	*pC += *pD;
	*pB = RotateLeft(*pB ^ *pC, 7);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ChaCha20(const byte *pKey, const byte *pNonce, ui64 uBlock, const void *pIn, void *pOut, size_t uBytes)
{
	uint uState[16] = { 0x61707865, 0x3320646E, 0x79622D32, 0x6B206574 }; //"expand 32-byte k"
	for(uint uWord = 0; uWord < 8; uWord++)
	{
		uState[4 + uWord] = ReadWord(pKey + uWord * 4);
	}
	uState[14] = ReadWord(pNonce);
	uState[15] = ReadWord(pNonce + 4);

	const byte *pFrom = (const byte *)pIn;
	byte *pTo = (byte *)pOut;
	for(; uBytes > 0; uBlock++)
	{
		uState[12] = (uint)uBlock;
		uState[13] = (uint)(uBlock >> 32);
		uint x[16];
		memcpy(x, uState, sizeof(x));
		for(uint uRound = 0; uRound < 20; uRound += 2)
		{
			QuarterRound(&x[0], &x[4], &x[8], &x[12]);
			QuarterRound(&x[1], &x[5], &x[9], &x[13]);
			QuarterRound(&x[2], &x[6], &x[10], &x[14]);
			QuarterRound(&x[3], &x[7], &x[11], &x[15]);
			QuarterRound(&x[0], &x[5], &x[10], &x[15]);
			QuarterRound(&x[1], &x[6], &x[11], &x[12]);
			QuarterRound(&x[2], &x[7], &x[8], &x[13]);
			QuarterRound(&x[3], &x[4], &x[9], &x[14]);
		}
		const uint uPart = (uBytes < CHACHA20_BLOCK) ? (uint)uBytes : CHACHA20_BLOCK;
		for(uint uByte = 0; uByte < uPart; uByte++)
		{
			const uint uWord = uByte / 4;
			const byte uStream = (byte)((x[uWord] + uState[uWord]) >> ((uByte % 4) * 8));
			pTo[uByte] = pFrom ? (byte)(pFrom[uByte] ^ uStream) : uStream;
		}
		pFrom = pFrom ? pFrom + uPart : NULL;
		pTo += uPart;
		uBytes -= uPart;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
