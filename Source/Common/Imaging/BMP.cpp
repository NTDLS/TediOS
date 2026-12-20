////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _IMAGING_BMP_CPP_
#define _IMAGING_BMP_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of BMP.h.

    A BMP file is a header of 14 bytes, which says where the pixels are, then one that starts with its own size and says what the
        picture is like, then the masks or the palette if it has them. The rows go from the bottom up, unless the height is
        negative, and each is filled up to a multiple of 4 bytes.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "BMP.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define FILE_HEADER_SIZE	14
#define CORE_HEADER_SIZE	12		//The old one, of OS/2.
#define INFO_HEADER_SIZE	40		//Newer ones are larger and start the same.
#define ALPHA_HEADER_SIZE	56		//From here on the header has a mask for alpha.

#define BMP_RGB				0
#define BMP_RLE8			1
#define BMP_RLE4			2
#define BMP_BITFIELDS		3
#define BMP_ALPHABITFIELDS	6

typedef struct _tag_BMP_Mask {
	uint uMask;
	uint uShift;	//To the lowest bit of it.
	uint uMaximum;	//The value with all bits set, after uShift. At most 255, the lower bits are cut off.
} BMPMASK;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint ReadUShort(const byte *pData)
{
	return pData[0] | ((uint)pData[1] << 8);
}

static uint ReadUInt(const byte *pData)
{
	return pData[0] | ((uint)pData[1] << 8) | ((uint)pData[2] << 16) | ((uint)pData[3] << 24);
}

static void SetMask(BMPMASK *pMask, uint uMask)
{
	pMask->uMask = uMask;
	pMask->uShift = 0;
	pMask->uMaximum = uMask;
	while(pMask->uMaximum && (!(pMask->uMaximum & 1) || pMask->uMaximum > 255))
	{
		pMask->uMaximum >>= 1;
		pMask->uShift++;
	}
}

//0 to 255.
static uint MaskValue(const BMPMASK *pMask, uint uPixel)
{
	return pMask->uMaximum ? ((uPixel & pMask->uMask) >> pMask->uShift) * 255 / pMask->uMaximum : 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool IsBMP(const byte *pData, uint uSize)
{
	return pData && uSize >= FILE_HEADER_SIZE + CORE_HEADER_SIZE && pData[0] == 'B' && pData[1] == 'M';
}

uint DecodeBMP(const byte *pData, uint uSize, Image *pImage)
{
	const uint uPixels = ReadUInt(pData + 10);
	const uint uHeader = ReadUInt(pData + FILE_HEADER_SIZE);
	const byte *pHeader = pData + FILE_HEADER_SIZE;
	const bool bCore = (uHeader == CORE_HEADER_SIZE);
	if((!bCore && uHeader < INFO_HEADER_SIZE) || uHeader > uSize - FILE_HEADER_SIZE)
	{
		return IMAGE_ERROR_DAMAGED;
	}

	const int iWidth = bCore ? (int)ReadUShort(pHeader + 4) : (int)ReadUInt(pHeader + 4);
	int iHeight = bCore ? (int)ReadUShort(pHeader + 6) : (int)ReadUInt(pHeader + 8);
	const uint uBits = ReadUShort(pHeader + (bCore ? 10 : 14));
	const uint uCompression = bCore ? BMP_RGB : ReadUInt(pHeader + 16);
	uint uColors = bCore ? 0 : ReadUInt(pHeader + 32);
	if(iWidth <= 0 || iWidth > IMAGE_MAX_SIZE || iHeight == 0 || iHeight > IMAGE_MAX_SIZE || iHeight < -IMAGE_MAX_SIZE)
	{
		return IMAGE_ERROR_SIZE;
	}
	const bool bTopDown = (iHeight < 0);
	iHeight = bTopDown ? -iHeight : iHeight;

	const bool bMasks = (uCompression == BMP_BITFIELDS || uCompression == BMP_ALPHABITFIELDS);
	if(uBits != 1 && uBits != 4 && uBits != 8 && uBits != 16 && uBits != 24 && uBits != 32)
	{
		return IMAGE_ERROR_UNSUPPORTED;
	}
	if(uCompression != BMP_RGB && !(bMasks && (uBits == 16 || uBits == 32)))
	{
		return IMAGE_ERROR_UNSUPPORTED;
	}

	//The masks are in the header, or after the one of 40 bytes: that is the same place.
	uint uNext = FILE_HEADER_SIZE + uHeader;
	BMPMASK Masks[4]; //Red, green, blue and alpha.
	SetMask(&Masks[0], (uBits == 16) ? 0x7C00 : 0xFF0000);
	SetMask(&Masks[1], (uBits == 16) ? 0x03E0 : 0x00FF00);
	SetMask(&Masks[2], (uBits == 16) ? 0x001F : 0x0000FF);
	SetMask(&Masks[3], 0);
	if(bMasks)
	{
		const bool bAlpha = (uCompression == BMP_ALPHABITFIELDS || uHeader >= ALPHA_HEADER_SIZE);
		const uint uCount = bAlpha ? 4 : 3;
		const uint uMasksEnd = FILE_HEADER_SIZE + INFO_HEADER_SIZE + uCount * 4;
		if(uMasksEnd > uSize)
		{
			return IMAGE_ERROR_DAMAGED;
		}
		for(uint uMask = 0; uMask < uCount; uMask++)
		{
			SetMask(&Masks[uMask], ReadUInt(pHeader + INFO_HEADER_SIZE + uMask * 4));
		}
		uNext = (uMasksEnd > uNext) ? uMasksEnd : uNext;
	}

	uint uPalette[256];
	memset(uPalette, 0, sizeof(uPalette));
	if(uBits <= 8)
	{
		const uint uMaximum = 1u << uBits;
		const uint uEntry = bCore ? 3 : 4;
		uColors = (uColors == 0 || uColors > uMaximum) ? uMaximum : uColors;
		if(uColors * uEntry > uSize - uNext)
		{
			return IMAGE_ERROR_DAMAGED;
		}
		for(uint uColor = 0; uColor < uMaximum; uColor++)
		{
			const byte *pColor = pData + uNext + uColor * uEntry;
			uPalette[uColor] = (uColor < uColors) ? ARGB(255, pColor[2], pColor[1], pColor[0]) : ARGB(255, 0, 0, 0);
		}
	}

	const uint uRow = (((uint)iWidth * uBits + 31) / 32) * 4;
	if(uPixels > uSize || uRow * (uint)iHeight > uSize - uPixels)
	{
		return IMAGE_ERROR_DAMAGED;
	}
	if(!pImage->Create(iWidth, iHeight))
	{
		return pImage->Error();
	}

	uint uAllAlpha = 0;
	for(int iRow = 0; iRow < iHeight; iRow++)
	{
		const byte *pRow = pData + uPixels + (uint)iRow * uRow;
		uint *pOut = pImage->Pixels() + (bTopDown ? iRow : iHeight - 1 - iRow) * iWidth;
		for(int iX = 0; iX < iWidth; iX++)
		{
			switch(uBits)
			{
				case 24:
					pOut[iX] = ARGB(255, pRow[iX * 3 + 2], pRow[iX * 3 + 1], pRow[iX * 3]);
					break;
				case 16:
				case 32:
				{
					const uint uPixel = (uBits == 16) ? ReadUShort(pRow + iX * 2) : ReadUInt(pRow + iX * 4);
					const uint uAlpha = Masks[3].uMask ? MaskValue(&Masks[3], uPixel) : 255;
					uAllAlpha |= uAlpha;
					pOut[iX] = ARGB(uAlpha, MaskValue(&Masks[0], uPixel), MaskValue(&Masks[1], uPixel), MaskValue(&Masks[2], uPixel));
					break;
				}
				default: //The first pixel is in the highest bits.
				{
					const uint uBit = (uint)iX * uBits;
					pOut[iX] = uPalette[(pRow[uBit / 8] >> (8 - uBits - (uBit % 8))) & ((1u << uBits) - 1)];
					break;
				}
			}
		}
	}

	if(Masks[3].uMask && !uAllAlpha)
	{
		//Applications that know no alpha leave it 0: the picture is not meant to be invisible.
		for(uint uPixel = 0; uPixel < (uint)iWidth * (uint)iHeight; uPixel++)
		{
			pImage->Pixels()[uPixel] |= 0xFF000000u;
		}
	}
	return IMAGE_OK;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
