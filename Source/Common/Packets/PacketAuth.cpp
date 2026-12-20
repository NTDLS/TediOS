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

void PacketAuth::MakeChallenge(byte *pOut)
{
	GetRandomBytes(pOut, PACKET_CHALLENGE_SIZE);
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
