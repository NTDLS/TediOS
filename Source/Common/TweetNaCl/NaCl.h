////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TWEETNACL_NACL_H_
#define _TWEETNACL_NACL_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What applications use of TweetNaCl, the cryptography library by D. J. Bernstein and others:

        Curve25519: two sides agree on a secret over a connection that others can read. Each makes a pair of keys, sends the
            public one, and gets the same secret of its own secret key and the public key of the other.
        Ed25519: signatures. Who has the secret key can sign, everyone with the public key can check it.
        Poly1305: the seal of a message, with a key that is used only once.
        SHA-512: a hash.

    SHA-256 and ChaCha20 are in the directory Crypto, because the kernel uses them too. See Documentation/Libraries/Crypto.md.

    An application that uses it names both directories in its Build.bat: BuildApplication.bat "%~dp0" NAME TweetNaCl Crypto
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Types.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CURVE25519_SIZE			32	//Of both keys, and of the secret that comes out.
#define ED25519_PUBLIC_KEY		32
#define ED25519_SECRET_KEY		64	//The 32 random bytes, and the public key.
#define ED25519_SIGNATURE		64
#define POLY1305_KEY			32
#define POLY1305_SIZE			16
#define SHA512_SIZE				64

namespace Curve25519 {
	void MakeKeys(byte *pPublic, byte *pSecret);
	//False if the public key of the other side is one that gives everybody the same secret.
	bool GetSecret(const byte *pSecret, const byte *pOtherPublic, byte *pOut);
}

namespace Ed25519 {
	void MakeKeys(byte *pPublic, byte *pSecret);
	bool Sign(const byte *pSecret, const void *pMessage, size_t uBytes, byte *pSignature);	//False without memory.
	bool Verify(const byte *pPublic, const void *pMessage, size_t uBytes, const byte *pSignature);
}

void Poly1305(const byte *pKey, const void *pMessage, size_t uBytes, byte *pOut);
void Sha512(const void *pData, size_t uBytes, byte *pOut);

//Takes as long when the first byte differs as when the last one does, so that the time tells nothing.
bool SameBytes(const void *pOne, const void *pTwo, size_t uBytes);

//Writes zeros over a key that is not used any more. The compiler would leave out a memset() of it.
void WipeBytes(void *pData, size_t uBytes);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
