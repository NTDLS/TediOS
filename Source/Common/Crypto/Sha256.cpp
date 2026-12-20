////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CRYPTO_SHA256_CPP_
#define _CRYPTO_SHA256_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Sha256.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "Sha256.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#pragma GCC optimize ("O2") //Also in the kernel, for its random numbers.

static const uint gRounds[64] = { //From the cube roots of the first 64 primes.
	0x428A2F98, 0x71374491, 0xB5C0FBCF, 0xE9B5DBA5, 0x3956C25B, 0x59F111F1, 0x923F82A4, 0xAB1C5ED5,
	0xD807AA98, 0x12835B01, 0x243185BE, 0x550C7DC3, 0x72BE5D74, 0x80DEB1FE, 0x9BDC06A7, 0xC19BF174,
	0xE49B69C1, 0xEFBE4786, 0x0FC19DC6, 0x240CA1CC, 0x2DE92C6F, 0x4A7484AA, 0x5CB0A9DC, 0x76F988DA,
	0x983E5152, 0xA831C66D, 0xB00327C8, 0xBF597FC7, 0xC6E00BF3, 0xD5A79147, 0x06CA6351, 0x14292967,
	0x27B70A85, 0x2E1B2138, 0x4D2C6DFC, 0x53380D13, 0x650A7354, 0x766A0ABB, 0x81C2C92E, 0x92722C85,
	0xA2BFE8A1, 0xA81A664B, 0xC24B8B70, 0xC76C51A3, 0xD192E819, 0xD6990624, 0xF40E3585, 0x106AA070,
	0x19A4C116, 0x1E376C08, 0x2748774C, 0x34B0BCB5, 0x391C0CB3, 0x4ED8AA4A, 0x5B9CCA4F, 0x682E6FF3,
	0x748F82EE, 0x78A5636F, 0x84C87814, 0x8CC70208, 0x90BEFFFA, 0xA4506CEB, 0xBEF9A3F7, 0xC67178F2
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static inline uint RotateRight(uint uValue, uint uBits)
{
	return (uValue >> uBits) | (uValue << (32 - uBits));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Sha256::Start(void)
{
	static const uint uStart[8] = {
		0x6A09E667, 0xBB67AE85, 0x3C6EF372, 0xA54FF53A, 0x510E527F, 0x9B05688C, 0x1F83D9AB, 0x5BE0CD19
	};
	memcpy(this->uState, uStart, sizeof(this->uState));
	this->uTotal = 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Mixes SHA256_BLOCK bytes into the state.
void Sha256::Block(const byte *pIn)
{
	uint uWords[64];
	for(uint uWord = 0; uWord < 16; uWord++, pIn += 4)
	{
		uWords[uWord] = ((uint)pIn[0] << 24) | (pIn[1] << 16) | (pIn[2] << 8) | pIn[3];
	}
	for(uint uWord = 16; uWord < 64; uWord++)
	{
		const uint uA = uWords[uWord - 15];
		const uint uB = uWords[uWord - 2];
		uWords[uWord] = uWords[uWord - 16] + uWords[uWord - 7] + (RotateRight(uA, 7) ^ RotateRight(uA, 18) ^ (uA >> 3))
			+ (RotateRight(uB, 17) ^ RotateRight(uB, 19) ^ (uB >> 10));
	}

	uint a = this->uState[0], b = this->uState[1], c = this->uState[2], d = this->uState[3];
	uint e = this->uState[4], f = this->uState[5], g = this->uState[6], h = this->uState[7];
	for(uint uRound = 0; uRound < 64; uRound++)
	{
		const uint uOne = h + (RotateRight(e, 6) ^ RotateRight(e, 11) ^ RotateRight(e, 25)) + ((e & f) ^ (~e & g))
			+ gRounds[uRound] + uWords[uRound];
		const uint uTwo = (RotateRight(a, 2) ^ RotateRight(a, 13) ^ RotateRight(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
		h = g;
		g = f;
		f = e;
		e = d + uOne;
		d = c;
		c = b;
		b = a;
		a = uOne + uTwo;
	}
	this->uState[0] += a;
	this->uState[1] += b;
	this->uState[2] += c;
	this->uState[3] += d;
	this->uState[4] += e;
	this->uState[5] += f;
	this->uState[6] += g;
	this->uState[7] += h;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Sha256::Add(const void *pData, size_t uBytes)
{
	const byte *pIn = (const byte *)pData;
	size_t uUsed = this->uTotal % SHA256_BLOCK;
	this->uTotal += uBytes;
	while(uBytes > 0)
	{
		if(uUsed == 0 && uBytes >= SHA256_BLOCK)
		{
			this->Block(pIn);
			pIn += SHA256_BLOCK;
			uBytes -= SHA256_BLOCK;
			continue;
		}
		const size_t uPart = (uBytes < SHA256_BLOCK - uUsed) ? uBytes : SHA256_BLOCK - uUsed;
		memcpy(this->Buffer + uUsed, pIn, uPart);
		pIn += uPart;
		uBytes -= uPart;
		uUsed += uPart;
		if(uUsed == SHA256_BLOCK)
		{
			this->Block(this->Buffer);
			uUsed = 0;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Sha256::Finish(byte *pOut)
{
	//A 1 bit, zeros until 8 bytes of the block are left, and the number of bits.
	static const byte Padding[SHA256_BLOCK] = { 0x80 };
	const ui64 uBits = this->uTotal * 8;
	const size_t uUsed = this->uTotal % SHA256_BLOCK;
	this->Add(Padding, (uUsed < 56) ? 56 - uUsed : 120 - uUsed);
	byte Length[8];
	for(uint uByte = 0; uByte < 8; uByte++)
	{
		Length[uByte] = (byte)(uBits >> (56 - uByte * 8));
	}
	this->Add(Length, sizeof(Length));
	for(uint uByte = 0; uByte < SHA256_SIZE; uByte++)
	{
		pOut[uByte] = (byte)(this->uState[uByte / 4] >> (24 - (uByte % 4) * 8));
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Sha256::Hash(const void *pData, size_t uBytes, byte *pOut)
{
	Sha256 All;
	All.Add(pData, uBytes);
	All.Finish(pOut);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
