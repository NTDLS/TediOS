////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CRYPTOTEST_ENTRY_CPP_
#define _CRYPTOTEST_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Tests the cryptography in Common/Crypto and Common/TweetNaCl with the values that their standards publish, and the random
        numbers of the kernel. Then it measures how fast they are. Without a difference, it returns 0.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/Application/API.h"

#include "../../../Common/Crypto/ChaCha20.h"
#include "../../../Common/Crypto/Sha256.h"
#include "../../../Common/TweetNaCl/NaCl.h"
#include "../../../Common/TweetNaCl/Pbkdf2.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SPEED_BYTES		(4 * 1024 * 1024)
#define SPEED_ROUNDS	100000
#define RANDOM_BYTES	65536

static int gPassed;
static int gFailed;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Hex digits to bytes. Returns how many there are.
static uint FromHex(const char *sHex, byte *pOut)
{
	uint uBytes = 0;
	for(; sHex[0] && sHex[1]; sHex += 2)
	{
		uint uValue = 0;
		for(uint uDigit = 0; uDigit < 2; uDigit++)
		{
			const char cDigit = sHex[uDigit];
			uValue = uValue * 16 + ((cDigit <= '9') ? cDigit - '0' : cDigit - 'a' + 10);
		}
		pOut[uBytes++] = (byte)uValue;
	}
	return uBytes;
}

static void Check(const char *sName, bool bGood)
{
	gPassed += bGood ? 1 : 0;
	gFailed += bGood ? 0 : 1;
	if(!bGood)
	{
		printf("FAIL %s\n", sName);
	}
}

//The result must be the bytes of sExpected.
static void CheckBytes(const char *sName, const byte *pGot, const char *sExpected)
{
	byte Expected[256];
	const uint uBytes = FromHex(sExpected, Expected);
	Check(sName, SameBytes(pGot, Expected, uBytes));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void TestHashes(void)
{
	byte Result[SHA512_SIZE];
	Sha256::Hash("", 0, Result);
	CheckBytes("SHA-256 of nothing", Result, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
	Sha256::Hash("abc", 3, Result);
	CheckBytes("SHA-256 of abc", Result, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
	const char *sTwoBlocks = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
	Sha256::Hash(sTwoBlocks, strlen(sTwoBlocks), Result);
	CheckBytes("SHA-256 of 56 bytes", Result, "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");

	//A million times "a", in pieces of another size than its blocks.
	byte Piece[1000];
	memset(Piece, 'a', sizeof(Piece));
	Sha256 Hash;
	for(uint uPiece = 0; uPiece < 1000; uPiece++)
	{
		Hash.Add(Piece, sizeof(Piece));
	}
	Hash.Finish(Result);
	CheckBytes("SHA-256 of a million bytes", Result, "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");

	Sha512("abc", 3, Result);
	CheckBytes("SHA-512 of abc", Result, "ddaf35a193617abacc417349ae20413112e6fa4e89a97ea20a9eeee64b55d39a"
		"2192992a274fc1a836ba3c23a3feebbd454d4423643ce80e2a9ac94fa54ca49f");
}

static void TestPasswords(void)
{
	byte Result[PBKDF2_SIZE];
	Pbkdf2("password", (const byte *)"salt", 4, 1, Result);
	CheckBytes("PBKDF2, 1 round", Result, "867f70cf1ade02cff3752599a3a53dc4af34c7a669815ae5d513554e1c8cf252"
		"c02d470a285a0501bad999bfe943c08f050235d7d68b1da55e63f73b60a57fce");
	Pbkdf2("password", (const byte *)"salt", 4, 4096, Result);
	CheckBytes("PBKDF2, 4096 rounds", Result, "d197b1b33db0143e018b12f3d1d1479e6cdebdcc97c5c0f87f6902e072f457b5"
		"143f30602641b3d55cd335988cb36b84376060ecd532e039b742a239434af2d5");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void TestCiphers(void)
{
	byte Key[CHACHA20_KEY];
	byte Nonce[CHACHA20_NONCE];
	byte Text[256];

	//RFC 8439, appendix A.1: the first two.
	memset(Key, 0, sizeof(Key));
	memset(Nonce, 0, sizeof(Nonce));
	ChaCha20(Key, Nonce, 0, NULL, Text, CHACHA20_BLOCK);
	CheckBytes("ChaCha20, block 0", Text, "76b8e0ada0f13d90405d6ae55386bd28bdd219b8a08ded1aa836efcc8b770dc7"
		"da41597c5157488d7724e03fb8d84a376a43b8f41518a11cc387b669b2ee6586");
	ChaCha20(Key, Nonce, 1, NULL, Text, CHACHA20_BLOCK);
	CheckBytes("ChaCha20, block 1", Text, "9f07e7be5551387a98ba977c732d080dcb0f29a048e3656912c6533e32ee7aed"
		"29b721769ce64e43d57133b074d839d531ed1f28510afb45ace10a1f4b794d6f");

	//RFC 8439, 2.4.2. Also that the same call decrypts.
	const char *sPlain = "Ladies and Gentlemen of the class of '99: If I could offer you only one tip for the future, "
		"sunscreen would be it.";
	const uint uPlain = strlen(sPlain);
	FromHex("000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f", Key);
	FromHex("0000004a00000000", Nonce);
	ChaCha20(Key, Nonce, 1, sPlain, Text, uPlain);
	CheckBytes("ChaCha20, a text", Text, "6e2e359a2568f98041ba0728dd0d6981e97e7aec1d4360c20a27afccfd9fae0b"
		"f91b65c5524733ab8f593dabcd62b3571639d624e65152ab8f530c359f0861d807ca0dbf500d6a6156a38e088a22b65e"
		"52bc514d16ccf806818ce91ab77937365af90bbf74a35be6b40b8eedf2785e42874d");
	ChaCha20(Key, Nonce, 1, Text, Text, uPlain);
	Check("ChaCha20, decrypting", SameBytes(Text, sPlain, uPlain));

	//RFC 8439, 2.5.2.
	const char *sMessage = "Cryptographic Forum Research Group";
	FromHex("85d6be7857556d337f4452fe42d506a80103808afb0db2fd4abff6af4149f51b", Key);
	Poly1305(Key, sMessage, strlen(sMessage), Text);
	CheckBytes("Poly1305", Text, "a8061dc1305136c6c22b8baf0c0127a9");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void TestKeyExchange(void)
{
	//RFC 7748, 6.1: Alice and Bob.
	byte Secret[CURVE25519_SIZE];
	byte Public[CURVE25519_SIZE];
	byte Result[CURVE25519_SIZE];
	FromHex("77076d0a7318a57d3c16c17251b26645df4c2f87ebc0992ab177fba51db92c2a", Secret);
	FromHex("de9edb7d7b7dc1b4d35b61c2ece435373f8343c85b78674dadfc7e146f882b4f", Public);
	Check("Curve25519 takes the key", Curve25519::GetSecret(Secret, Public, Result));
	CheckBytes("Curve25519", Result, "4a5d9d5ba4ce2de1728e3bf480350f25e07e21c947d19e3376f09b3c1e161742");
	memset(Public, 0, sizeof(Public));
	Check("Curve25519 refuses a weak key", !Curve25519::GetSecret(Secret, Public, Result));

	byte OtherSecret[CURVE25519_SIZE];
	byte OtherPublic[CURVE25519_SIZE];
	byte OtherResult[CURVE25519_SIZE];
	Curve25519::MakeKeys(Public, Secret);
	Curve25519::MakeKeys(OtherPublic, OtherSecret);
	Curve25519::GetSecret(Secret, OtherPublic, Result);
	Curve25519::GetSecret(OtherSecret, Public, OtherResult);
	Check("Curve25519 with new keys", SameBytes(Result, OtherResult, CURVE25519_SIZE));
}

static void TestSignatures(void)
{
	//RFC 8032, 7.1: the second and third.
	byte Secret[ED25519_SECRET_KEY];
	byte Signature[ED25519_SIGNATURE];
	byte Message[64];
	FromHex("4ccd089b28ff96da9db6c346ec114e0f5b8a319f35aba624da8cf6ed4fb8a6fb"
		"3d4017c3e843895a92b70aa74d1b7ebc9c982ccf2ec4968cc0cd55f12af4660c", Secret);
	FromHex("72", Message);
	Ed25519::Sign(Secret, Message, 1, Signature);
	CheckBytes("Ed25519, 1 byte", Signature, "92a009a9f0d4cab8720e820b5f642540a2b27b5416503f8fb3762223ebdb69da"
		"085ac1e43e15996e458f3613d0f11d8c387b2eaeb4302aeeb00d291612bb0c00");
	FromHex("c5aa8df43f9f837bedb7442f31dcb7b166d38535076f094b85ce3a2e0b4458f7"
		"fc51cd8e6218a1a38da47ed00230f0580816ed13ba3303ac5deb911548908025", Secret);
	FromHex("af82", Message);
	Ed25519::Sign(Secret, Message, 2, Signature);
	CheckBytes("Ed25519, 2 bytes", Signature, "6291d657deec24024827e69c3abe01a30ce548a284743a445e3680d7db5ac3ac"
		"18ff9b538d16f290ae67f760984dc6594a7c15e9716ed28dc027beceea1ec40a");

	byte Public[ED25519_PUBLIC_KEY];
	Ed25519::MakeKeys(Public, Secret);
	GetRandomBytes(Message, sizeof(Message));
	Ed25519::Sign(Secret, Message, sizeof(Message), Signature);
	Check("Ed25519 with new keys", Ed25519::Verify(Public, Message, sizeof(Message), Signature));
	Message[40] ^= 1;
	Check("Ed25519 refuses another message", !Ed25519::Verify(Public, Message, sizeof(Message), Signature));
	Message[40] ^= 1;
	Signature[5] ^= 1;
	Check("Ed25519 refuses another signature", !Ed25519::Verify(Public, Message, sizeof(Message), Signature));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Good numbers have about as many of each value. This does not prove that they are good, only that nothing is very wrong.
static void TestRandom(void)
{
	byte *pRandom = (byte *)malloc(RANDOM_BYTES);
	uint uCounts[256];
	memset(uCounts, 0, sizeof(uCounts));
	GetRandomBytes(pRandom, RANDOM_BYTES);
	for(uint uByte = 0; uByte < RANDOM_BYTES; uByte++)
	{
		uCounts[pRandom[uByte]]++;
	}
	uint uLow = RANDOM_BYTES, uHigh = 0;
	for(uint uValue = 0; uValue < 256; uValue++)
	{
		uLow = (uCounts[uValue] < uLow) ? uCounts[uValue] : uLow;
		uHigh = (uCounts[uValue] > uHigh) ? uCounts[uValue] : uHigh;
	}
	Check("Random: each value as often", uLow > 170 && uHigh < 342); //256 on average, a standard deviation of 16.
	byte Other[32];
	GetRandomBytes(Other, sizeof(Other));
	Check("Random: never the same", !SameBytes(Other, pRandom, sizeof(Other)));
	free(pRandom);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void ShowSpeed(const char *sName, uint uStart)
{
	uint uTime = GetTickCount() - uStart;
	uTime = uTime ? uTime : 1;
	printf("  %s %u MB per second\n", sName, (uint)((ui64)SPEED_BYTES * 1000 / uTime / (1024 * 1024)));
}

static void Measure(void)
{
	byte *pData = (byte *)calloc(SPEED_BYTES, 1);
	byte Key[64];
	byte Secret[ED25519_SECRET_KEY];
	GetRandomBytes(Key, sizeof(Key));

	uint uStart = GetTickCount();
	ChaCha20(Key, Key + CHACHA20_KEY, 0, pData, pData, SPEED_BYTES);
	ShowSpeed("ChaCha20:       ", uStart);
	uStart = GetTickCount();
	Poly1305(Key, pData, SPEED_BYTES, Key);
	ShowSpeed("Poly1305:       ", uStart);
	uStart = GetTickCount();
	Sha256::Hash(pData, SPEED_BYTES, Key);
	ShowSpeed("SHA-256:        ", uStart);

	uStart = GetTickCount();
	for(uint uTime = 0; uTime < 10; uTime++)
	{
		Curve25519::MakeKeys(Key, Secret);
	}
	uint uTime = GetTickCount() - uStart;
	printf("  Curve25519:      %u.%u ms\n", uTime / 10, uTime % 10);
	Ed25519::MakeKeys(Key, Secret);
	uStart = GetTickCount();
	for(uint uTime = 0; uTime < 10; uTime++)
	{
		Ed25519::Sign(Secret, Key, 32, Key);
	}
	uTime = GetTickCount() - uStart;
	printf("  Ed25519:         %u.%u ms\n", uTime / 10, uTime % 10);
	uStart = GetTickCount();
	Pbkdf2("password", (const byte *)"salt", 4, SPEED_ROUNDS, Key);
	printf("  PBKDF2:          %u ms for %u rounds\n", GetTickCount() - uStart, SPEED_ROUNDS);
	free(pData);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	printf("\n");
	TestHashes();
	TestPasswords();
	TestCiphers();
	TestKeyExchange();
	TestSignatures();
	TestRandom();
	printf("%d tests passed, %d failed.\n", gPassed, gFailed);
	Measure();
	return gFailed ? 1 : 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
