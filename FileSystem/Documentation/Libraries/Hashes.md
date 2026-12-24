# SHA1 and CRC-32

## SHA1

`Source/Common/SHA1`. Name `SHA1` in the `Build.bat`.

```cpp
#include "../../../Common/Application/API.h"
#include "../../../Common/SHA1/SHA1.h"
#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"

extern "C" int ApplicationMain(void)
{
	//A short text.
	const unsigned char sText[] = "abc";
	unsigned char sHash[41];
	SimpleSHA1(sText, strlen((const char *)sText), sHash);
	printf("\n%s", sHash);							//A9993E36...

	//A file, in pieces.
	File In("C:\\KERNEL.BIN", FILE_READ);
	byte uBuffer[4096];
	uint uBytes;
	SHA1_CTX Context;
	SHA1Init(&Context);
	while(In.IsOpen() && (uBytes = In.Read(uBuffer, sizeof(uBuffer))) != 0 && uBytes != FILE_ERROR)
	{
		SHA1Update(&Context, uBuffer, uBytes);
	}
	unsigned char uDigest[20];
	SHA1Final(uDigest, &Context);
	ToString(uDigest, sHash);
	printf("\n%s", sHash);
	return 0;
}
```

| Function | What it does |
|---|---|
| `SimpleSHA1(sInput, iLength, sOut)` | The hash as text. `sOut` needs 41 characters |
| `SHA1Init(&Context)`, `SHA1Update(&Context, pData, uBytes)`, `SHA1Final(uDigest, &Context)` | The hash of data in pieces, 20 bytes |
| `ToString(uDigest, sOut)` | The 20 bytes as 40 hexadecimal digits |
| `SHA1Transform(uState, uBuffer)` | One block of 64 bytes, for the library itself and `hashcol` |

The data is only read, never changed.

SHA1 is not safe against someone who makes two files with the same hash on purpose. It is fine to check that a file arrived whole.

## CRC-32

`Source/Common/Crc32.h`. Every application has it, nothing has to be named.

```cpp
uint Crc32(uint uCrc, const byte *pData, uint uSize);
```

The checksum of PNG pictures and zip files. Start with 0, and pass the result again to go on with more data:

```cpp
uint uCrc = Crc32(0, pFirst, uFirstSize);
uCrc = Crc32(uCrc, pSecond, uSecondSize);
```
