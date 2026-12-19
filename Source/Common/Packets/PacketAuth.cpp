////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PACKETS_PACKETAUTH_CPP_
#define _PACKETS_PACKETAUTH_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of PacketAuth.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../SHA1/SHA1.h"
#include "PacketAuth.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static inline uint ReadTsc(void)
{
	uint uLow, uHigh;
	__asm__ __volatile__ ("rdtsc" : "=a"(uLow), "=d"(uHigh));
	return uLow ^ (uHigh << 16);
}

void PacketAuth::MakeChallenge(byte *pOut)
{
	//Not a strong source of chance, but it never repeats: the cycle counter, the time and a hash over them.
	uint Seed[4];
	Seed[0] = ReadTsc();
	Seed[1] = GetTickCount();
	Seed[2] = GetProgramId();
	Seed[3] = ReadTsc() * 2654435761u;
	SHA1_CTX Context;
	SHA1Init(&Context);
	SHA1Update(&Context, (unsigned char *)Seed, sizeof(Seed));
	SHA1Final(pOut, &Context); //The 20 bytes. SimpleSHA1() would write 41: the hash as text.
}

void PacketAuth::Answer(const byte *pChallenge, const char *sPassword, byte *pOut)
{
	SHA1_CTX Context;
	SHA1Init(&Context);
	SHA1Update(&Context, (unsigned char *)pChallenge, PACKET_CHALLENGE_SIZE);
	SHA1Update(&Context, (unsigned char *)sPassword, strlen(sPassword));
	SHA1Final(pOut, &Context);
}

bool PacketAuth::Check(const byte *pChallenge, const char *sPassword, const byte *pAnswer)
{
	byte Expected[PACKET_ANSWER_SIZE];
	PacketAuth::Answer(pChallenge, sPassword, Expected);
	byte uDifference = 0;
	for(uint uByte = 0; uByte < PACKET_ANSWER_SIZE; uByte++)
	{
		uDifference |= Expected[uByte] ^ pAnswer[uByte];
	}
	return uDifference == 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
