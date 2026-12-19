////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _IMAGING_PNG_CPP_
#define _IMAGING_PNG_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of PNG.h, after the specification of PNG (ISO/IEC 15948).

    A PNG file is a signature of 8 bytes, then chunks: a length, a type of 4 letters, the data, and a CRC-32 of the type
        and the data. IHDR comes first and says the size and kind of the picture, PLTE has the palette, tRNS the
        transparency, and the IDAT chunks together are zlib data of the rows. Each row starts with a byte that says how
        it was filtered: as it is, or as the difference to the pixel on the left, the one above, or a mix of them.
    An interlaced picture (Adam7) has seven smaller pictures after each other, each with every so many pixels.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../Crc32.h"
#include "Inflate.h"
#include "PNG.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define COLOR_GRAY			0
#define COLOR_RGB			2
#define COLOR_PALETTE		3
#define COLOR_GRAY_ALPHA	4
#define COLOR_RGBA			6

typedef struct _tag_PNG_Info {
	uint uWidth;
	uint uHeight;
	uint uDepth;			//Bits per sample: 1, 2, 4, 8 or 16.
	uint uColorType;		//COLOR_*.
	uint uChannels;			//Samples per pixel.
	bool bInterlaced;
	uint uPalette[256];		//ARGB, with the alpha of tRNS.
	uint uPaletteCount;
	bool bTransparent;		//tRNS gives a color that is transparent, for gray and RGB.
	uint uTransparent[3];	//That color: gray, or red, green and blue, as samples of uDepth bits.
} PNGINFO;

//Adam7: where each of the seven passes starts, and every how many pixels it has one.
static const byte gPassX[7] = {0, 4, 0, 2, 0, 1, 0};
static const byte gPassY[7] = {0, 0, 4, 0, 2, 0, 1};
static const byte gPassStepX[7] = {8, 8, 4, 4, 2, 2, 1};
static const byte gPassStepY[7] = {8, 8, 8, 4, 4, 2, 2};

static const byte gSignature[8] = {137, 'P', 'N', 'G', 13, 10, 26, 10};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool IsPNG(const byte *pData, uint uSize)
{
	if(!pData || uSize < sizeof(gSignature))
	{
		return false;
	}
	for(uint uByte = 0; uByte < sizeof(gSignature); uByte++)
	{
		if(pData[uByte] != gSignature[uByte])
		{
			return false;
		}
	}
	return true;
}

static uint ReadUInt(const byte *pData)
{
	return (((uint)pData[0]) << 24) | (((uint)pData[1]) << 16) | (((uint)pData[2]) << 8) | pData[3];
}

static bool IsChunk(const byte *pType, const char *sType)
{
	return pType[0] == sType[0] && pType[1] == sType[1] && pType[2] == sType[2] && pType[3] == sType[3];
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint ReadHeader(const byte *pData, uint uLength, PNGINFO *pInfo)
{
	if(uLength != 13)
	{
		return IMAGE_ERROR_DAMAGED;
	}
	pInfo->uWidth = ReadUInt(pData);
	pInfo->uHeight = ReadUInt(pData + 4);
	pInfo->uDepth = pData[8];
	pInfo->uColorType = pData[9];
	if(pData[10] != 0 || pData[11] != 0 || pData[12] > 1)	//Compression, filter method, interlace.
	{
		return IMAGE_ERROR_UNSUPPORTED;
	}
	pInfo->bInterlaced = pData[12] == 1;

	const uint uDepth = pInfo->uDepth;
	const bool bAnyDepth = uDepth == 1 || uDepth == 2 || uDepth == 4 || uDepth == 8 || uDepth == 16;
	const bool bWholeBytes = uDepth == 8 || uDepth == 16;
	switch(pInfo->uColorType)
	{
		case COLOR_GRAY:
			pInfo->uChannels = 1;
			return bAnyDepth ? IMAGE_OK : IMAGE_ERROR_DAMAGED;
		case COLOR_RGB:
			pInfo->uChannels = 3;
			return bWholeBytes ? IMAGE_OK : IMAGE_ERROR_DAMAGED;
		case COLOR_PALETTE:
			pInfo->uChannels = 1;
			return (bAnyDepth && uDepth != 16) ? IMAGE_OK : IMAGE_ERROR_DAMAGED;
		case COLOR_GRAY_ALPHA:
			pInfo->uChannels = 2;
			return bWholeBytes ? IMAGE_OK : IMAGE_ERROR_DAMAGED;
		case COLOR_RGBA:
			pInfo->uChannels = 4;
			return bWholeBytes ? IMAGE_OK : IMAGE_ERROR_DAMAGED;
	}
	return IMAGE_ERROR_DAMAGED;
}

static uint ReadTransparency(const byte *pData, uint uLength, PNGINFO *pInfo)
{
	switch(pInfo->uColorType)
	{
		case COLOR_PALETTE:
			if(uLength > pInfo->uPaletteCount)
			{
				return IMAGE_ERROR_DAMAGED;
			}
			for(uint uIndex = 0; uIndex < uLength; uIndex++)
			{
				pInfo->uPalette[uIndex] = (pInfo->uPalette[uIndex] & 0x00FFFFFF) | (((uint)pData[uIndex]) << 24);
			}
			return IMAGE_OK;
		case COLOR_GRAY:
			if(uLength != 2)
			{
				return IMAGE_ERROR_DAMAGED;
			}
			pInfo->uTransparent[0] = (pData[0] << 8) | pData[1];
			pInfo->bTransparent = true;
			return IMAGE_OK;
		case COLOR_RGB:
			if(uLength != 6)
			{
				return IMAGE_ERROR_DAMAGED;
			}
			for(uint uSample = 0; uSample < 3; uSample++)
			{
				pInfo->uTransparent[uSample] = (pData[uSample * 2] << 8) | pData[uSample * 2 + 1];
			}
			pInfo->bTransparent = true;
			return IMAGE_OK;
	}
	return IMAGE_OK;	//Not allowed with an alpha channel, which says it already: skipped.
}

//The size of the rows of a picture of uWidth x uHeight pixels after inflating: each with its filter byte.
static uint RawSize(const PNGINFO *pInfo, uint uWidth, uint uHeight)
{
	if(uWidth == 0 || uHeight == 0)
	{
		return 0;
	}
	return uHeight * (1 + ((uWidth * pInfo->uChannels * pInfo->uDepth + 7) / 8));
}

static uint PassWidth(const PNGINFO *pInfo, uint uPass)
{
	return (pInfo->uWidth > gPassX[uPass]) ? (pInfo->uWidth - gPassX[uPass] + gPassStepX[uPass] - 1) / gPassStepX[uPass] : 0;
}

static uint PassHeight(const PNGINFO *pInfo, uint uPass)
{
	return (pInfo->uHeight > gPassY[uPass]) ? (pInfo->uHeight - gPassY[uPass] + gPassStepY[uPass] - 1) / gPassStepY[uPass] : 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static byte Paeth(byte uLeft, byte uUp, byte uUpLeft)
{
	const int iEstimate = (int)uLeft + (int)uUp - (int)uUpLeft;
	const int iLeft = (iEstimate > uLeft) ? iEstimate - uLeft : uLeft - iEstimate;
	const int iUp = (iEstimate > uUp) ? iEstimate - uUp : uUp - iEstimate;
	const int iUpLeft = (iEstimate > uUpLeft) ? iEstimate - uUpLeft : uUpLeft - iEstimate;
	if(iLeft <= iUp && iLeft <= iUpLeft)
	{
		return uLeft;
	}
	return (iUp <= iUpLeft) ? uUp : uUpLeft;
}

//Undoes the filter of a row in place. pPrevious is the row above, after its own filter was undone; NULL for the first.
static bool Unfilter(byte uFilter, byte *pRow, const byte *pPrevious, uint uBytes, uint uPixelBytes)
{
	switch(uFilter)
	{
		case 0:
			return true;
		case 1:
			for(uint uByte = uPixelBytes; uByte < uBytes; uByte++)
			{
				pRow[uByte] += pRow[uByte - uPixelBytes];
			}
			return true;
		case 2:
			if(pPrevious)
			{
				for(uint uByte = 0; uByte < uBytes; uByte++)
				{
					pRow[uByte] += pPrevious[uByte];
				}
			}
			return true;
		case 3:
			for(uint uByte = 0; uByte < uBytes; uByte++)
			{
				const uint uLeft = (uByte >= uPixelBytes) ? pRow[uByte - uPixelBytes] : 0;
				const uint uUp = pPrevious ? pPrevious[uByte] : 0;
				pRow[uByte] += (byte)((uLeft + uUp) >> 1);
			}
			return true;
		case 4:
			for(uint uByte = 0; uByte < uBytes; uByte++)
			{
				const byte uLeft = (uByte >= uPixelBytes) ? pRow[uByte - uPixelBytes] : 0;
				const byte uUp = pPrevious ? pPrevious[uByte] : 0;
				const byte uUpLeft = (pPrevious && uByte >= uPixelBytes) ? pPrevious[uByte - uPixelBytes] : 0;
				pRow[uByte] += Paeth(uLeft, uUp, uUpLeft);
			}
			return true;
	}
	return false;
}

//Sample uIndex of a row, of uDepth bits, as it is stored.
static uint GetSample(const byte *pRow, uint uIndex, uint uDepth)
{
	switch(uDepth)
	{
		case 8:
			return pRow[uIndex];
		case 16:
			return (((uint)pRow[uIndex * 2]) << 8) | pRow[uIndex * 2 + 1];
	}
	const uint uBit = uIndex * uDepth;
	const uint uShift = 8 - uDepth - (uBit & 7);
	return (pRow[uBit >> 3] >> uShift) & ((1u << uDepth) - 1);
}

//A sample of uDepth bits as 8 bits: 1 becomes 255 for 1 bit, 15 becomes 255 for 4 bits.
static uint ToByte(uint uSample, uint uDepth)
{
	switch(uDepth)
	{
		case 1:
			return uSample * 255;
		case 2:
			return uSample * 85;
		case 4:
			return uSample * 17;
		case 16:
			return uSample >> 8;
	}
	return uSample;
}

//The pixels of a row, to every uStep-th pixel of pOut. False if a palette index is not in the palette.
static bool ConvertRow(const PNGINFO *pInfo, const byte *pRow, uint uWidth, uint *pOut, uint uStep)
{
	const uint uDepth = pInfo->uDepth;
	for(uint uPixel = 0; uPixel < uWidth; uPixel++, pOut += uStep)
	{
		switch(pInfo->uColorType)
		{
			case COLOR_GRAY:
			{
				const uint uGray = GetSample(pRow, uPixel, uDepth);
				const uint uValue = ToByte(uGray, uDepth);
				const uint uAlpha = (pInfo->bTransparent && uGray == pInfo->uTransparent[0]) ? 0 : 255;
				*pOut = ARGB(uAlpha, uValue, uValue, uValue);
				break;
			}
			case COLOR_RGB:
			{
				const uint uRed = GetSample(pRow, uPixel * 3, uDepth);
				const uint uGreen = GetSample(pRow, uPixel * 3 + 1, uDepth);
				const uint uBlue = GetSample(pRow, uPixel * 3 + 2, uDepth);
				const bool bClear = pInfo->bTransparent && uRed == pInfo->uTransparent[0]
					&& uGreen == pInfo->uTransparent[1] && uBlue == pInfo->uTransparent[2];
				*pOut = ARGB(bClear ? 0 : 255, ToByte(uRed, uDepth), ToByte(uGreen, uDepth), ToByte(uBlue, uDepth));
				break;
			}
			case COLOR_PALETTE:
			{
				const uint uIndex = GetSample(pRow, uPixel, uDepth);
				if(uIndex >= pInfo->uPaletteCount)
				{
					return false;
				}
				*pOut = pInfo->uPalette[uIndex];
				break;
			}
			case COLOR_GRAY_ALPHA:
			{
				const uint uValue = ToByte(GetSample(pRow, uPixel * 2, uDepth), uDepth);
				*pOut = ARGB(ToByte(GetSample(pRow, uPixel * 2 + 1, uDepth), uDepth), uValue, uValue, uValue);
				break;
			}
			default:	//COLOR_RGBA
				*pOut = ARGB(ToByte(GetSample(pRow, uPixel * 4 + 3, uDepth), uDepth),
					ToByte(GetSample(pRow, uPixel * 4, uDepth), uDepth),
					ToByte(GetSample(pRow, uPixel * 4 + 1, uDepth), uDepth),
					ToByte(GetSample(pRow, uPixel * 4 + 2, uDepth), uDepth));
				break;
		}
	}
	return true;
}

//Undoes the filters of the rows of one picture (or pass) of uWidth x uHeight pixels, and puts them in the image.
//Returns the bytes it took from pRaw, or 0 if it is damaged.
static uint ReadPass(const PNGINFO *pInfo, byte *pRaw, uint uWidth, uint uHeight, Image *pImage,
	uint uStartX, uint uStartY, uint uStepX, uint uStepY)
{
	const uint uRowBytes = (uWidth * pInfo->uChannels * pInfo->uDepth + 7) / 8;
	const uint uPixelBytes = (pInfo->uChannels * pInfo->uDepth + 7) / 8;
	const byte *pPrevious = NULL;
	byte *pRow = pRaw;
	for(uint uLine = 0; uLine < uHeight; uLine++)
	{
		const byte uFilter = *pRow++;
		if(!Unfilter(uFilter, pRow, pPrevious, uRowBytes, uPixelBytes))
		{
			return 0;
		}
		uint *pOut = pImage->Pixels() + ((uStartY + uLine * uStepY) * pImage->Width()) + uStartX;
		if(!ConvertRow(pInfo, pRow, uWidth, pOut, uStepX))
		{
			return 0;
		}
		pPrevious = pRow;
		pRow += uRowBytes;
	}
	return (uint)(pRow - pRaw);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint DecodePNG(const byte *pData, uint uSize, Image *pImage)
{
	if(!IsPNG(pData, uSize))
	{
		return IMAGE_ERROR_FORMAT;
	}
	PNGINFO *pInfo = (PNGINFO *)calloc(1, sizeof(PNGINFO));
	if(!pInfo)
	{
		return IMAGE_ERROR_MEMORY;
	}

	//The chunks: the header, the palette and transparency, and how much compressed data the IDAT chunks have.
	uint uError = IMAGE_OK;
	uint uPackedSize = 0;
	bool bHeader = false;
	bool bEnd = false;
	uint uPosition = sizeof(gSignature);
	while(!bEnd && uError == IMAGE_OK)
	{
		if(uSize - uPosition < 12)
		{
			uError = IMAGE_ERROR_DAMAGED;
			break;
		}
		const uint uLength = ReadUInt(pData + uPosition);
		const byte *pType = pData + uPosition + 4;
		const byte *pChunk = pType + 4;
		if(uLength > uSize - uPosition - 12 || Crc32(0, pType, uLength + 4) != ReadUInt(pChunk + uLength))
		{
			uError = IMAGE_ERROR_DAMAGED;
			break;
		}

		if(!bHeader)
		{
			uError = IsChunk(pType, "IHDR") ? ReadHeader(pChunk, uLength, pInfo) : IMAGE_ERROR_DAMAGED;
			bHeader = true;
		}
		else if(IsChunk(pType, "PLTE"))
		{
			if(uLength % 3 != 0 || uLength == 0 || uLength > 768)
			{
				uError = IMAGE_ERROR_DAMAGED;
			}
			pInfo->uPaletteCount = uLength / 3;
			for(uint uIndex = 0; uIndex < pInfo->uPaletteCount; uIndex++)
			{
				pInfo->uPalette[uIndex] = ARGB(255, pChunk[uIndex * 3], pChunk[uIndex * 3 + 1], pChunk[uIndex * 3 + 2]);
			}
		}
		else if(IsChunk(pType, "tRNS"))
		{
			uError = ReadTransparency(pChunk, uLength, pInfo);
		}
		else if(IsChunk(pType, "IDAT"))
		{
			if(uPackedSize + uLength < uPackedSize)
			{
				uError = IMAGE_ERROR_DAMAGED;
			}
			uPackedSize += uLength;
		}
		else if(IsChunk(pType, "IEND"))
		{
			bEnd = true;
		}
		else if(!(pType[0] & 0x20))
		{
			uError = IMAGE_ERROR_UNSUPPORTED;	//A critical chunk (upper case first letter) that it does not know.
		}
		uPosition += 12 + uLength;
	}
	if(uError == IMAGE_OK && (uPackedSize == 0 || (pInfo->uColorType == COLOR_PALETTE && pInfo->uPaletteCount == 0)))
	{
		uError = IMAGE_ERROR_DAMAGED;
	}
	if(uError == IMAGE_OK && !pImage->Allocate((int)(pInfo->uWidth > IMAGE_MAX_SIZE ? 0 : pInfo->uWidth),
		(int)(pInfo->uHeight > IMAGE_MAX_SIZE ? 0 : pInfo->uHeight)))
	{
		uError = pImage->Error();
	}

	//The size of the rows, which the image size limits: a pixel is at most 8 bytes, and each row has one more.
	uint uRawSize = 0;
	if(uError == IMAGE_OK)
	{
		if(pInfo->bInterlaced)
		{
			for(uint uPass = 0; uPass < 7; uPass++)
			{
				uRawSize += RawSize(pInfo, PassWidth(pInfo, uPass), PassHeight(pInfo, uPass));
			}
		}
		else
		{
			uRawSize = RawSize(pInfo, pInfo->uWidth, pInfo->uHeight);
		}
	}

	//The IDAT chunks together, inflated into the rows.
	byte *pPacked = (uError == IMAGE_OK) ? (byte *)malloc(uPackedSize) : NULL;
	byte *pRaw = (uError == IMAGE_OK) ? (byte *)malloc(uRawSize) : NULL;
	if(uError == IMAGE_OK && (!pPacked || !pRaw))
	{
		uError = IMAGE_ERROR_MEMORY;
	}
	if(uError == IMAGE_OK)
	{
		uint uCopied = 0;
		for(uPosition = sizeof(gSignature); uCopied < uPackedSize; )
		{
			const uint uLength = ReadUInt(pData + uPosition);
			if(IsChunk(pData + uPosition + 4, "IDAT"))
			{
				memcpy(pPacked + uCopied, pData + uPosition + 8, uLength);
				uCopied += uLength;
			}
			uPosition += 12 + uLength;
		}
		uint uWritten;
		const uint uInflated = ZlibInflate(pPacked, uPackedSize, pRaw, uRawSize, &uWritten);
		if(uInflated == INFLATE_NO_MEMORY)
		{
			uError = IMAGE_ERROR_MEMORY;
		}
		else if(uInflated != INFLATE_OK || uWritten != uRawSize)
		{
			uError = IMAGE_ERROR_DAMAGED;
		}
	}
	free(pPacked);

	//The filters and the pixels.
	if(uError == IMAGE_OK)
	{
		if(pInfo->bInterlaced)
		{
			byte *pPass = pRaw;
			for(uint uPass = 0; uPass < 7 && uError == IMAGE_OK; uPass++)
			{
				const uint uWidth = PassWidth(pInfo, uPass);
				const uint uHeight = PassHeight(pInfo, uPass);
				if(uWidth == 0 || uHeight == 0)
				{
					continue;
				}
				const uint uUsed = ReadPass(pInfo, pPass, uWidth, uHeight, pImage,
					gPassX[uPass], gPassY[uPass], gPassStepX[uPass], gPassStepY[uPass]);
				uError = (uUsed != 0) ? IMAGE_OK : IMAGE_ERROR_DAMAGED;
				pPass += uUsed;
			}
		}
		else if(!ReadPass(pInfo, pRaw, pInfo->uWidth, pInfo->uHeight, pImage, 0, 0, 1, 1))
		{
			uError = IMAGE_ERROR_DAMAGED;
		}
	}
	free(pRaw);
	free(pInfo);
	if(uError != IMAGE_OK)
	{
		pImage->Clear();
	}
	pImage->uError = uError;
	return uError;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
