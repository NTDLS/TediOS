////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TWEETNACL_PBKDF2_CPP_
#define _TWEETNACL_PBKDF2_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The function of Pbkdf2.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "NaCl.h"
#include "Pbkdf2.h"

extern "C" {
#include "tweetnacl.h"
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SHA512_BLOCK	128
#define SALT_MAX		64	//Longer ones are cut off.

static const byte gStart[SHA512_SIZE] = { //The state of SHA-512 before the first block.
	0x6A, 0x09, 0xE6, 0x67, 0xF3, 0xBC, 0xC9, 0x08, 0xBB, 0x67, 0xAE, 0x85, 0x84, 0xCA, 0xA7, 0x3B,
	0x3C, 0x6E, 0xF3, 0x72, 0xFE, 0x94, 0xF8, 0x2B, 0xA5, 0x4F, 0xF5, 0x3A, 0x5F, 0x1D, 0x36, 0xF1,
	0x51, 0x0E, 0x52, 0x7F, 0xAD, 0xE6, 0x82, 0xD1, 0x9B, 0x05, 0x68, 0x8C, 0x2B, 0x3E, 0x6C, 0x1F,
	0x1F, 0x83, 0xD9, 0xAB, 0xFB, 0x41, 0xBD, 0x6B, 0x5B, 0xE0, 0xCD, 0x19, 0x13, 0x7E, 0x21, 0x79
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The state after the first block of a hash in HMAC, which is the key with a fixed value over it. Each round starts with it.
static void StartHash(const byte *pKey, byte uOver, byte *pState)
{
	byte Block[SHA512_BLOCK];
	for(uint uByte = 0; uByte < SHA512_BLOCK; uByte++)
	{
		Block[uByte] = pKey[uByte] ^ uOver;
	}
	memcpy(pState, gStart, SHA512_SIZE);
	crypto_hashblocks(pState, Block, SHA512_BLOCK);
	WipeBytes(Block, sizeof(Block));
}

//The rest of such a hash: uBytes that fit in one block with the 1 bit and the length.
static void EndHash(const byte *pState, const byte *pData, uint uBytes, byte *pOut)
{
	byte Block[SHA512_BLOCK];
	memset(Block, 0, sizeof(Block));
	memcpy(Block, pData, uBytes);
	Block[uBytes] = 0x80;
	const uint uBits = (SHA512_BLOCK + uBytes) * 8;
	Block[SHA512_BLOCK - 2] = (byte)(uBits >> 8);
	Block[SHA512_BLOCK - 1] = (byte)uBits;
	byte State[SHA512_SIZE];
	memcpy(State, pState, SHA512_SIZE);
	crypto_hashblocks(State, Block, SHA512_BLOCK);
	memcpy(pOut, State, SHA512_SIZE);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Pbkdf2(const char *sPassword, const byte *pSalt, uint uSaltBytes, uint uRounds, byte *pOut)
{
	byte Key[SHA512_BLOCK];
	memset(Key, 0, sizeof(Key));
	const uint uLength = strlen(sPassword);
	if(uLength > SHA512_BLOCK)
	{
		Sha512(sPassword, uLength, Key);
	}
	else{
		memcpy(Key, sPassword, uLength);
	}
	byte Inner[SHA512_SIZE];
	byte Outer[SHA512_SIZE];
	StartHash(Key, 0x36, Inner);
	StartHash(Key, 0x5C, Outer);

	byte First[SALT_MAX + 4];
	const uint uSalt = (uSaltBytes < SALT_MAX) ? uSaltBytes : SALT_MAX;
	memcpy(First, pSalt, uSalt);
	First[uSalt] = 0; //The number of the block of the result: there is only the first.
	First[uSalt + 1] = 0;
	First[uSalt + 2] = 0;
	First[uSalt + 3] = 1;

	byte Round[SHA512_SIZE];
	EndHash(Inner, First, uSalt + 4, Round);
	EndHash(Outer, Round, SHA512_SIZE, Round);
	memcpy(pOut, Round, SHA512_SIZE);
	for(uint uRound = 1; uRound < uRounds; uRound++)
	{
		EndHash(Inner, Round, SHA512_SIZE, Round);
		EndHash(Outer, Round, SHA512_SIZE, Round);
		for(uint uByte = 0; uByte < PBKDF2_SIZE; uByte++)
		{
			pOut[uByte] ^= Round[uByte];
		}
	}
	WipeBytes(Key, sizeof(Key));
	WipeBytes(Inner, sizeof(Inner));
	WipeBytes(Outer, sizeof(Outer));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
