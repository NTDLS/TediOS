////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BASE64_CPP_
#define _BASE64_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Base64.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Base64.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static const char gDigits[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ToBase64(const void *pData, uint uBytes, char *sOut)
{
	const byte *pIn = (const byte *)pData;
	for(uint uAt = 0; uAt < uBytes; uAt += 3)
	{
		const uint uLeft = uBytes - uAt;
		const uint uThree = (pIn[uAt] << 16) | ((uLeft > 1) ? pIn[uAt + 1] << 8 : 0) | ((uLeft > 2) ? pIn[uAt + 2] : 0);
		*sOut++ = gDigits[uThree >> 18];
		*sOut++ = gDigits[(uThree >> 12) & 63];
		*sOut++ = (uLeft > 1) ? gDigits[(uThree >> 6) & 63] : '=';
		*sOut++ = (uLeft > 2) ? gDigits[uThree & 63] : '=';
	}
	*sOut = '\0';
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int FromBase64(const char *sText, uint uLength, byte *pOut, uint uMaxBytes)
{
	while(uLength && sText[uLength - 1] == '=')
	{
		uLength--;
	}
	uint uBits = 0, uBitCount = 0, uBytes = 0;
	for(uint uAt = 0; uAt < uLength; uAt++)
	{
		uint uDigit = 0;
		while(uDigit < 64 && gDigits[uDigit] != sText[uAt])
		{
			uDigit++;
		}
		if(uDigit == 64)
		{
			return -1;
		}
		uBits = (uBits << 6) | uDigit;
		uBitCount += 6;
		if(uBitCount >= 8)
		{
			if(uBytes == uMaxBytes)
			{
				return -1;
			}
			uBitCount -= 8;
			pOut[uBytes++] = (byte)(uBits >> uBitCount);
		}
	}
	return (int)uBytes;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
