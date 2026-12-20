////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _IMAGING_INFLATE_CPP_
#define _IMAGING_INFLATE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Inflate.h.

    Every Huffman code is decoded with a table of its first FAST_BITS bits, which finds most symbols at once; the
        longer codes are decoded a bit at a time, the canonical way: the codes of each length are consecutive numbers.
    Bits come from the input with the first one in the lowest bit, as deflate stores them. Huffman codes are stored
        with their first bit first, so the table is indexed by the code with its bits reversed.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../Application/API.h"
#include "Inflate.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_CODE_BITS		15
#define MAX_LENGTH_CODES	288
#define MAX_DISTANCE_CODES	30
#define FAST_BITS			9
#define FAST_SIZE			(1 << FAST_BITS)

//A Huffman code: how many codes there are of each length, the symbols in the order of their codes, and the table for
//the codes of up to FAST_BITS bits, each entry (symbol << 4) | length, or 0 for a longer code.
typedef struct _tag_Huffman_Code {
	ushort uCount[MAX_CODE_BITS + 1];
	ushort uSymbol[MAX_LENGTH_CODES];
	ushort uFast[FAST_SIZE];
} HUFFMANCODE;

typedef struct _tag_Inflate_State {
	const byte *pIn;
	uint uInSize;
	uint uInPosition;
	uint uBits;				//Bits read from the input but not used yet, the next one in the lowest bit.
	uint uBitCount;
	byte *pOut;
	uint uOutSize;
	uint uOutPosition;
	uint uError;			//INFLATE_*: once set, everything stops.
	HUFFMANCODE Lengths;	//Literals and lengths.
	HUFFMANCODE Distances;
} INFLATESTATE;

static const ushort gLengthBase[29] = {
	3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
static const byte gLengthExtra[29] = {
	0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
static const ushort gDistanceBase[30] = {
	1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145,
	8193, 12289, 16385, 24577};
static const byte gDistanceExtra[30] = {
	0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
//The order in which a dynamic block gives the lengths of the code lengths code.
static const byte gCodeLengthOrder[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Reads bytes until there are at least uCount bits, if the input has them. False if it does not.
static bool FillBits(INFLATESTATE *pState, uint uCount)
{
	while(pState->uBitCount < uCount)
	{
		if(pState->uInPosition >= pState->uInSize)
		{
			return false;
		}
		pState->uBits |= ((uint)pState->pIn[pState->uInPosition++]) << pState->uBitCount;
		pState->uBitCount += 8;
	}
	return true;
}

//The next uCount bits (up to 16), the first one in the lowest bit. 0 and INFLATE_TRUNCATED at the end of the input.
static uint GetBits(INFLATESTATE *pState, uint uCount)
{
	if(uCount == 0)
	{
		return 0;
	}
	if(!FillBits(pState, uCount))
	{
		pState->uError = INFLATE_TRUNCATED;
		return 0;
	}
	const uint uValue = pState->uBits & ((1u << uCount) - 1);
	pState->uBits >>= uCount;
	pState->uBitCount -= uCount;
	return uValue;
}

//Goes to the next byte boundary, and gives back the whole bytes that FillBits() read ahead.
static void AlignToByte(INFLATESTATE *pState)
{
	pState->uBits >>= pState->uBitCount & 7;
	pState->uBitCount -= pState->uBitCount & 7;
	pState->uInPosition -= pState->uBitCount / 8;
	pState->uBits = 0;
	pState->uBitCount = 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Makes a code from the length of the code of each symbol, 0 for a symbol that is not used. False if there are more
//codes of some length than fit. An incomplete code is fine: deflate uses them when there are one or no distances.
static bool BuildCode(HUFFMANCODE *pCode, const byte *pLengths, uint uSymbols)
{
	memset(pCode, 0, sizeof(HUFFMANCODE));
	for(uint uSymbol = 0; uSymbol < uSymbols; uSymbol++)
	{
		pCode->uCount[pLengths[uSymbol]]++;
	}
	pCode->uCount[0] = 0;

	int iLeft = 1;
	for(uint uLength = 1; uLength <= MAX_CODE_BITS; uLength++)
	{
		iLeft = (iLeft << 1) - pCode->uCount[uLength];
		if(iLeft < 0)
		{
			return false;
		}
	}

	//Where the symbols of each length start in uSymbol, and the first code of each length.
	ushort uOffset[MAX_CODE_BITS + 2];
	uint uNextCode[MAX_CODE_BITS + 1];
	uOffset[1] = 0;
	uint uCode = 0;
	for(uint uLength = 1; uLength <= MAX_CODE_BITS; uLength++)
	{
		uOffset[uLength + 1] = uOffset[uLength] + pCode->uCount[uLength];
		uCode = (uCode + pCode->uCount[uLength - 1]) << 1;
		uNextCode[uLength] = uCode;
	}

	for(uint uSymbol = 0; uSymbol < uSymbols; uSymbol++)
	{
		const uint uLength = pLengths[uSymbol];
		if(uLength == 0)
		{
			continue;
		}
		pCode->uSymbol[uOffset[uLength]++] = (ushort)uSymbol;

		const uint uThisCode = uNextCode[uLength]++;
		if(uLength <= FAST_BITS)
		{
			uint uReversed = 0;
			for(uint uBit = 0; uBit < uLength; uBit++)
			{
				uReversed |= ((uThisCode >> uBit) & 1) << (uLength - 1 - uBit);
			}
			for(uint uFill = uReversed; uFill < FAST_SIZE; uFill += (1u << uLength))
			{
				pCode->uFast[uFill] = (ushort)((uSymbol << 4) | uLength);
			}
		}
	}
	return true;
}

//The next symbol, or -1 if the bits are no code (the error is set).
static int Decode(INFLATESTATE *pState, const HUFFMANCODE *pCode)
{
	if(FillBits(pState, FAST_BITS) || pState->uBitCount > 0)
	{
		const uint uEntry = pCode->uFast[pState->uBits & (FAST_SIZE - 1)];
		const uint uLength = uEntry & 15;
		if(uEntry != 0 && uLength <= pState->uBitCount)
		{
			pState->uBits >>= uLength;
			pState->uBitCount -= uLength;
			return (int)(uEntry >> 4);
		}
	}

	//A longer code, or near the end of the input: a bit at a time.
	int iCode = 0;
	int iFirst = 0;
	int iIndex = 0;
	for(uint uLength = 1; uLength <= MAX_CODE_BITS; uLength++)
	{
		iCode |= (int)GetBits(pState, 1);
		if(pState->uError != INFLATE_OK)
		{
			return -1;
		}
		const int iCount = pCode->uCount[uLength];
		if(iCode - iCount < iFirst)
		{
			return pCode->uSymbol[iIndex + (iCode - iFirst)];
		}
		iIndex += iCount;
		iFirst = (iFirst + iCount) << 1;
		iCode <<= 1;
	}
	pState->uError = INFLATE_DAMAGED;
	return -1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A block that is not compressed.
static void InflateStored(INFLATESTATE *pState)
{
	AlignToByte(pState);
	if(pState->uInSize - pState->uInPosition < 4)
	{
		pState->uError = INFLATE_TRUNCATED;
		return;
	}
	const byte *pHeader = pState->pIn + pState->uInPosition;
	const uint uLength = pHeader[0] | (pHeader[1] << 8);
	const uint uComplement = pHeader[2] | (pHeader[3] << 8);
	pState->uInPosition += 4;
	if(uLength != (~uComplement & 0xFFFF))
	{
		pState->uError = INFLATE_DAMAGED;
		return;
	}
	if(pState->uInSize - pState->uInPosition < uLength)
	{
		pState->uError = INFLATE_TRUNCATED;
		return;
	}
	if(pState->uOutSize - pState->uOutPosition < uLength)
	{
		pState->uError = INFLATE_TOO_SMALL;
		return;
	}
	memcpy(pState->pOut + pState->uOutPosition, pState->pIn + pState->uInPosition, uLength);
	pState->uOutPosition += uLength;
	pState->uInPosition += uLength;
}

//The symbols of a block with the codes in pState, until the end of the block.
static void InflateCodes(INFLATESTATE *pState)
{
	for(;;)
	{
		const int iSymbol = Decode(pState, &pState->Lengths);
		if(iSymbol < 0)
		{
			return;
		}
		if(iSymbol < 256)
		{
			if(pState->uOutPosition >= pState->uOutSize)
			{
				pState->uError = INFLATE_TOO_SMALL;
				return;
			}
			pState->pOut[pState->uOutPosition++] = (byte)iSymbol;
			continue;
		}
		if(iSymbol == 256)
		{
			return;
		}

		//A copy of earlier output: its length, then how far back.
		const uint uLengthCode = (uint)iSymbol - 257;
		if(uLengthCode >= 29)
		{
			pState->uError = INFLATE_DAMAGED;
			return;
		}
		const uint uLength = gLengthBase[uLengthCode] + GetBits(pState, gLengthExtra[uLengthCode]);
		const int iDistanceCode = Decode(pState, &pState->Distances);
		if(iDistanceCode < 0)
		{
			return;
		}
		if(iDistanceCode >= MAX_DISTANCE_CODES)
		{
			pState->uError = INFLATE_DAMAGED;
			return;
		}
		const uint uDistance = gDistanceBase[iDistanceCode] + GetBits(pState, gDistanceExtra[iDistanceCode]);
		if(pState->uError != INFLATE_OK)
		{
			return;
		}
		if(uDistance > pState->uOutPosition)
		{
			pState->uError = INFLATE_DAMAGED;
			return;
		}
		if(pState->uOutSize - pState->uOutPosition < uLength)
		{
			pState->uError = INFLATE_TOO_SMALL;
			return;
		}

		//A byte at a time: the copy can overlap what it makes, like a run of one byte with a distance of 1.
		byte *pTo = pState->pOut + pState->uOutPosition;
		const byte *pFrom = pTo - uDistance;
		for(uint uByte = 0; uByte < uLength; uByte++)
		{
			pTo[uByte] = pFrom[uByte];
		}
		pState->uOutPosition += uLength;
	}
}

//A block with the codes that deflate defines.
static void InflateFixed(INFLATESTATE *pState)
{
	byte uLengths[MAX_LENGTH_CODES];
	uint uSymbol = 0;
	for(; uSymbol < 144; uSymbol++)
	{
		uLengths[uSymbol] = 8;
	}
	for(; uSymbol < 256; uSymbol++)
	{
		uLengths[uSymbol] = 9;
	}
	for(; uSymbol < 280; uSymbol++)
	{
		uLengths[uSymbol] = 7;
	}
	for(; uSymbol < MAX_LENGTH_CODES; uSymbol++)
	{
		uLengths[uSymbol] = 8;
	}
	BuildCode(&pState->Lengths, uLengths, MAX_LENGTH_CODES);
	for(uSymbol = 0; uSymbol < MAX_DISTANCE_CODES; uSymbol++)
	{
		uLengths[uSymbol] = 5;
	}
	BuildCode(&pState->Distances, uLengths, MAX_DISTANCE_CODES);
	InflateCodes(pState);
}

//A block with codes of its own, which it gives first, packed with a third code.
static void InflateDynamic(INFLATESTATE *pState)
{
	const uint uLengthCount = GetBits(pState, 5) + 257;
	const uint uDistanceCount = GetBits(pState, 5) + 1;
	const uint uCodeLengthCount = GetBits(pState, 4) + 4;
	if(pState->uError != INFLATE_OK)
	{
		return;
	}
	if(uLengthCount > 286 || uDistanceCount > MAX_DISTANCE_CODES)
	{
		pState->uError = INFLATE_DAMAGED;
		return;
	}

	byte uLengths[MAX_LENGTH_CODES + MAX_DISTANCE_CODES];
	memset(uLengths, 0, sizeof(uLengths));
	for(uint uIndex = 0; uIndex < uCodeLengthCount; uIndex++)
	{
		uLengths[gCodeLengthOrder[uIndex]] = (byte)GetBits(pState, 3);
	}
	//The code for the code lengths is built in the table of the distances, which comes later.
	if(pState->uError != INFLATE_OK || !BuildCode(&pState->Distances, uLengths, 19))
	{
		pState->uError = (pState->uError != INFLATE_OK) ? pState->uError : INFLATE_DAMAGED;
		return;
	}

	uint uIndex = 0;
	while(uIndex < uLengthCount + uDistanceCount)
	{
		const int iSymbol = Decode(pState, &pState->Distances);
		if(iSymbol < 0)
		{
			return;
		}
		if(iSymbol < 16)
		{
			uLengths[uIndex++] = (byte)iSymbol;
			continue;
		}
		byte uRepeat = 0;
		uint uCount;
		if(iSymbol == 16)
		{
			if(uIndex == 0)
			{
				pState->uError = INFLATE_DAMAGED;
				return;
			}
			uRepeat = uLengths[uIndex - 1];
			uCount = 3 + GetBits(pState, 2);
		}
		else if(iSymbol == 17)
		{
			uCount = 3 + GetBits(pState, 3);
		}
		else
		{
			uCount = 11 + GetBits(pState, 7);
		}
		if(pState->uError != INFLATE_OK)
		{
			return;
		}
		if(uIndex + uCount > uLengthCount + uDistanceCount)
		{
			pState->uError = INFLATE_DAMAGED;
			return;
		}
		while(uCount--)
		{
			uLengths[uIndex++] = uRepeat;
		}
	}

	//Without a code for the end of the block, the block can never end.
	if(uLengths[256] == 0
		|| !BuildCode(&pState->Lengths, uLengths, uLengthCount)
		|| !BuildCode(&pState->Distances, uLengths + uLengthCount, uDistanceCount))
	{
		pState->uError = INFLATE_DAMAGED;
		return;
	}
	InflateCodes(pState);
}

//The blocks, until the last one. *pConsumed is how much of the input they took, to the next whole byte.
static uint InflateBlocks(const byte *pIn, uint uInSize, byte *pOut, uint uOutSize, uint *pWritten, uint *pConsumed)
{
	INFLATESTATE *pState = (INFLATESTATE *)malloc(sizeof(INFLATESTATE));
	if(!pState)
	{
		*pWritten = 0;
		*pConsumed = 0;
		return INFLATE_NO_MEMORY;
	}
	memset(pState, 0, sizeof(INFLATESTATE));
	pState->pIn = pIn;
	pState->uInSize = uInSize;
	pState->pOut = pOut;
	pState->uOutSize = uOutSize;
	pState->uError = INFLATE_OK;

	uint uLast = 0;
	while(!uLast && pState->uError == INFLATE_OK)
	{
		uLast = GetBits(pState, 1);
		const uint uType = GetBits(pState, 2);
		if(pState->uError != INFLATE_OK)
		{
			break;
		}
		switch(uType)
		{
			case 0:
				InflateStored(pState);
				break;
			case 1:
				InflateFixed(pState);
				break;
			case 2:
				InflateDynamic(pState);
				break;
			default:
				pState->uError = INFLATE_DAMAGED;
				break;
		}
	}
	AlignToByte(pState);

	const uint uError = pState->uError;
	*pWritten = pState->uOutPosition;
	*pConsumed = pState->uInPosition;
	free(pState);
	return uError;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint Inflate(const byte *pIn, uint uInSize, byte *pOut, uint uOutSize, uint *pWritten)
{
	uint uConsumed;
	return InflateBlocks(pIn, uInSize, pOut, uOutSize, pWritten, &uConsumed);
}

uint ZlibInflate(const byte *pIn, uint uInSize, byte *pOut, uint uOutSize, uint *pWritten)
{
	*pWritten = 0;
	if(uInSize < 6)
	{
		return INFLATE_TRUNCATED;
	}
	//Method 8 (deflate) with a window of up to 32 KB, no preset dictionary, and a header check that works out.
	if((pIn[0] & 0x0F) != 8 || (pIn[0] >> 4) > 7 || (pIn[1] & 0x20) != 0 || ((pIn[0] << 8) | pIn[1]) % 31 != 0)
	{
		return INFLATE_DAMAGED;
	}

	uint uConsumed;
	const uint uError = InflateBlocks(pIn + 2, uInSize - 2, pOut, uOutSize, pWritten, &uConsumed);
	if(uError != INFLATE_OK)
	{
		return uError;
	}
	if(uInSize - 2 - uConsumed < 4)
	{
		return INFLATE_TRUNCATED;
	}
	const byte *pCheck = pIn + 2 + uConsumed;
	const uint uExpected = (pCheck[0] << 24) | (pCheck[1] << 16) | (pCheck[2] << 8) | pCheck[3];
	return (Adler32(1, pOut, *pWritten) == uExpected) ? INFLATE_OK : INFLATE_DAMAGED;
}

uint Adler32(uint uAdler, const byte *pData, uint uSize)
{
	uint uA = uAdler & 0xFFFF;
	uint uB = uAdler >> 16;
	while(uSize > 0)
	{
		//5552 bytes is the most before the sums can overflow.
		uint uChunk = (uSize < 5552) ? uSize : 5552;
		uSize -= uChunk;
		while(uChunk--)
		{
			uA += *pData++;
			uB += uA;
		}
		uA %= 65521;
		uB %= 65521;
	}
	return (uB << 16) | uA;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
