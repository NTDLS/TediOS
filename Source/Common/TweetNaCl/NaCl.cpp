////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TWEETNACL_NACL_CPP_
#define _TWEETNACL_NACL_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of NaCl.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../Application/API.h"
#include "NaCl.h"

extern "C" {
#include "tweetnacl.h"
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//TweetNaCl gets its random numbers here.
extern "C" void randombytes(unsigned char *pOut, unsigned long long uBytes)
{
	GetRandomBytes(pOut, (uint)uBytes);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Curve25519::MakeKeys(byte *pPublic, byte *pSecret)
{
	GetRandomBytes(pSecret, CURVE25519_SIZE);
	crypto_scalarmult_base(pPublic, pSecret);
}

bool Curve25519::GetSecret(const byte *pSecret, const byte *pOtherPublic, byte *pOut)
{
	static const byte Zeros[CURVE25519_SIZE] = { 0 };
	crypto_scalarmult(pOut, pSecret, pOtherPublic);
	return !SameBytes(pOut, Zeros, CURVE25519_SIZE);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Ed25519::MakeKeys(byte *pPublic, byte *pSecret)
{
	crypto_sign_keypair(pPublic, pSecret);
}

//TweetNaCl gives the signature and the message after each other, and wants them like that.
bool Ed25519::Sign(const byte *pSecret, const void *pMessage, size_t uBytes, byte *pSignature)
{
	byte *pSigned = (byte *)malloc(uBytes + ED25519_SIGNATURE);
	if(!pSigned)
	{
		return false;
	}
	unsigned long long uSigned;
	crypto_sign(pSigned, &uSigned, (const byte *)pMessage, uBytes, pSecret);
	memcpy(pSignature, pSigned, ED25519_SIGNATURE);
	free(pSigned);
	return true;
}

bool Ed25519::Verify(const byte *pPublic, const void *pMessage, size_t uBytes, const byte *pSignature)
{
	const size_t uSigned = uBytes + ED25519_SIGNATURE;
	byte *pSigned = (byte *)malloc(uSigned * 2);
	if(!pSigned)
	{
		return false;
	}
	memcpy(pSigned, pSignature, ED25519_SIGNATURE);
	memcpy(pSigned + ED25519_SIGNATURE, pMessage, uBytes);
	unsigned long long uMessage;
	const bool bGood = crypto_sign_open(pSigned + uSigned, &uMessage, pSigned, uSigned, pPublic) == 0;
	free(pSigned);
	return bGood;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Poly1305(const byte *pKey, const void *pMessage, size_t uBytes, byte *pOut)
{
	crypto_onetimeauth(pOut, (const byte *)pMessage, uBytes, pKey);
}

void Sha512(const void *pData, size_t uBytes, byte *pOut)
{
	crypto_hash(pOut, (const byte *)pData, uBytes);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SameBytes(const void *pOne, const void *pTwo, size_t uBytes)
{
	const byte *pA = (const byte *)pOne;
	const byte *pB = (const byte *)pTwo;
	byte uDifferent = 0;
	for(size_t uByte = 0; uByte < uBytes; uByte++)
	{
		uDifferent |= pA[uByte] ^ pB[uByte];
	}
	return uDifferent == 0;
}

void WipeBytes(void *pData, size_t uBytes)
{
	memset(pData, 0, uBytes);
	__asm__ volatile ("" : : "r" (pData) : "memory");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
