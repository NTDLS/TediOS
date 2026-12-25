////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_PLANARCODEC_CPP_
#define _RDPSERV_PLANARCODEC_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of PlanarCodec.h.

    A row is made of segments. The first byte of each has two numbers of 4 bits: how many values follow, and how often the last one repeats after
        them. At the start of a row, that last one is 0.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "PlanarCodec.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define HEADER_NO_ALPHA		0x20
#define HEADER_RUNS			0x10

#define SHORTEST_RUN		3		//The numbers below it say that the run is a long one:
#define LONG_RUN			1		//	16 to 31,
#define LONGER_RUN			2		//	32 to 47.
#define MOST_IN_SEGMENT		15

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Planar_Output {
	byte *pAt;
	byte *pEnd;
} PLANAROUTPUT;

//False if there is no room for it.
static bool PutSegment(PLANAROUTPUT *pOut, const byte *pValues, uint uValues, uint uRun)
{
	if((uint)(pOut->pEnd - pOut->pAt) < uValues + 1)
	{
		return false;
	}
	*pOut->pAt++ = (byte)((uValues << 4) | uRun);
	for(uint uValue = 0; uValue < uValues; uValue++)
	{
		*pOut->pAt++ = pValues[uValue];
	}
	return true;
}

static bool PutRow(PLANAROUTPUT *pOut, const byte *pRow, uint uWidth)
{
	uint uStart = 0;	//Of the values that were not written yet.
	uint uAt = 0;
	byte uLast = 0;
	while(uAt < uWidth)
	{
		uint uRun = 0;
		while(uAt + uRun < uWidth && pRow[uAt + uRun] == uLast)
		{
			uRun++;
		}
		if(uRun < SHORTEST_RUN)
		{
			uLast = pRow[uAt++];
			if(uAt - uStart == MOST_IN_SEGMENT)
			{
				if(!PutSegment(pOut, pRow + uStart, MOST_IN_SEGMENT, 0))
				{
					return false;
				}
				uStart = uAt;
			}
			continue;
		}

		//What is left of the run after this segment is looked at again.
		const uint uValues = uAt - uStart;
		if(uValues == 0 && uRun > MOST_IN_SEGMENT)
		{
			uRun = (uRun > 47) ? 47 : uRun;
			const bool bLonger = uRun >= 32;
			if(!PutSegment(pOut, NULL, 0, 0))
			{
				return false;
			}
			pOut->pAt[-1] = (byte)(((uRun - (bLonger ? 32 : 16)) << 4) | (bLonger ? LONGER_RUN : LONG_RUN));
		}
		else{
			uRun = (uRun > MOST_IN_SEGMENT) ? MOST_IN_SEGMENT : uRun;
			if(!PutSegment(pOut, pRow + uStart, uValues, uRun))
			{
				return false;
			}
		}
		uAt += uRun;
		uStart = uAt;
	}
	return uStart == uAt || PutSegment(pOut, pRow + uStart, uAt - uStart, 0);
}

//One color, which is uShift bits up in a pixel.
static bool PutPlane(PLANAROUTPUT *pOut, const uint *pPixels, uint uStride, uint uWidth, uint uHeight, uint uPadded, uint uShift)
{
	byte uBefore[PLANAR_MAX_WIDTH] = { 0 };
	byte uRow[PLANAR_MAX_WIDTH];
	for(uint uLine = 0; uLine < uHeight; uLine++)
	{
		const uint *pLine = pPixels + (uHeight - 1 - uLine) * uStride;
		for(uint uColumn = 0; uColumn < uPadded; uColumn++)
		{
			const byte uValue = (byte)(pLine[(uColumn < uWidth) ? uColumn : uWidth - 1] >> uShift);
			const int iChange = (signed char)(uValue - uBefore[uColumn]);
			uRow[uColumn] = (uLine == 0) ? uValue : (byte)((iChange < 0) ? -iChange * 2 - 1 : iChange * 2);
			uBefore[uColumn] = uValue;
		}
		if(!PutRow(pOut, uRow, uPadded))
		{
			return false;
		}
	}
	return true;
}

uint PlanarCodec::Compress(const uint *pPixels, uint uStride, uint uWidth, uint uHeight, uint uPadded, bool bAlpha, byte *pOut, uint uSize)
{
	if(uSize == 0 || uWidth == 0 || uPadded > PLANAR_MAX_WIDTH)
	{
		return 0;
	}
	PLANAROUTPUT Out = { pOut, pOut + uSize };
	*Out.pAt++ = HEADER_RUNS | (bAlpha ? 0 : HEADER_NO_ALPHA);
	for(int iShift = bAlpha ? 24 : 16; iShift >= 0; iShift -= 8)
	{
		if(!PutPlane(&Out, pPixels, uStride, uWidth, uHeight, uPadded, (uint)iShift))
		{
			return 0;
		}
	}
	return (uint)(Out.pAt - pOut);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
