# Cryptography

What [sshserv](../Guide/Applications.md#sshserv) is built on. Two libraries: name `TweetNaCl Crypto` in the `Build.bat`.

| Directory | What is in it |
|---|---|
| `TweetNaCl` | [TweetNaCl](https://tweetnacl.cr.yp.to/) by D. J. Bernstein and others, unchanged and in the public domain. `NaCl.h` and `Pbkdf2.h` are what applications use |
| `Crypto` | SHA-256 and ChaCha20. The kernel uses them too, for [random numbers](../API/System.md#random-numbers) |

`cryptotest` checks all of it with values from the standards, and displays how fast it is.

## Functions

| Function | Header | What it does |
|---|---|---|
| `Curve25519::MakeKeys(pPublic, pSecret)` | `TweetNaCl/NaCl.h` | A pair of keys to agree on a secret |
| `Curve25519::GetSecret(pSecret, pOtherPublic, pOut)` | | The secret, the same on both sides. `false` if the other key is not valid |
| `Ed25519::MakeKeys(pPublic, pSecret)` | | A pair of keys for signatures |
| `Ed25519::Sign(pSecret, pMessage, uBytes, pSignature)` | | Signs. `false` without memory |
| `Ed25519::Verify(pPublic, pMessage, uBytes, pSignature)` | | Whether the signature is right |
| `Poly1305(pKey, pMessage, uBytes, pOut)` | | A seal. Use a key only once |
| `Sha512(pData, uBytes, pOut)` | | A hash |
| `SameBytes(pOne, pTwo, uBytes)` | | Compares secrets: the time that it takes tells nothing about them |
| `WipeBytes(pData, uBytes)` | | Overwrites a secret. The compiler can leave out a `memset()` |
| `Pbkdf2(sPassword, pSalt, uSaltBytes, uRounds, pOut)` | `TweetNaCl/Pbkdf2.h` | What to store instead of a password |
| `ChaCha20(pKey, pNonce, uBlock, pIn, pOut, uBytes)` | `Crypto/ChaCha20.h` | Encrypts and decrypts. Never use a nonce twice with one key |
| `Sha256::Hash(pData, uBytes, pOut)` | `Crypto/Sha256.h` | A hash. An object with `Add()` and `Finish()` is for data in pieces |

The sizes are constants in the headers, like `CURVE25519_SIZE` and `SHA256_SIZE`. ChaCha20 does not notice changed data: that needs a seal
with Poly1305 too.

## Example

```cpp
#include "../../../Common/Application/API.h"
#include "../../../Common/TweetNaCl/NaCl.h"
#include "../../../Common/sprintf.H"

extern "C" int ApplicationMain(void)
{
	byte Public[ED25519_PUBLIC_KEY];
	byte Secret[ED25519_SECRET_KEY];
	byte Signature[ED25519_SIGNATURE];
	Ed25519::MakeKeys(Public, Secret);
	if(!Ed25519::Sign(Secret, "Hello", 5, Signature))
	{
		return 1;
	}
	printf("\n%s", Ed25519::Verify(Public, "Hello", 5, Signature) ? "Right" : "Wrong");	//Right
	printf("\n%s", Ed25519::Verify(Public, "Jello", 5, Signature) ? "Right" : "Wrong");	//Wrong
	WipeBytes(Secret, sizeof(Secret));
	return 0;
}
```

## Base64

`Source/Common/Base64.h`. Every application has it, nothing has to be named.

```cpp
char sText[BASE64_SIZE(32)];
ToBase64(uHash, 32, sText);
int iBytes = FromBase64(sText, strlen(sText), uHash, 32);		//32, or -1 if it is not valid or does not fit.
```
