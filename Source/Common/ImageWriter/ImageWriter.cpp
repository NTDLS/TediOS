////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _IMAGEWRITER_IMAGEWRITER_CPP_
#define _IMAGEWRITER_IMAGEWRITER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of ImageWriter.h. See PNG.cpp and BMP.cpp in "../Imaging" for how these files look.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../Crc32.h"
#include "../Zip/ZlibSetup.h"
#include "ImageWriter.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define OUTPUT_SIZE		32768	//Written at once, and the largest IDAT chunk.
#define PNG_FILTERS		5

static const char *sNoMemory = "There is not enough memory to save it.";

//The file, written in large pieces.
typedef struct _tag_Output {
	File Target;
	byte *pBuffer;
	uint uUsed;
	const char *sError;		//NULL as long as everything went well.
} OUTPUT;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void Flush(OUTPUT *pOutput)
{
	if(pOutput->uUsed && !pOutput->sError && pOutput->Target.Write(pOutput->pBuffer, pOutput->uUsed) != pOutput->uUsed)
	{
		pOutput->sError = FileSystem::LastErrorText(); //At once, closing the file changes it.
	}
	pOutput->uUsed = 0;
}

static void Write(OUTPUT *pOutput, const byte *pData, uint uBytes)
{
	while(uBytes > 0)
	{
		const uint uRoom = OUTPUT_SIZE - pOutput->uUsed;
		const uint uPart = (uBytes < uRoom) ? uBytes : uRoom;
		memcpy(pOutput->pBuffer + pOutput->uUsed, pData, uPart);
		pOutput->uUsed += uPart;
		pData += uPart;
		uBytes -= uPart;
		if(pOutput->uUsed == OUTPUT_SIZE)
		{
			Flush(pOutput);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//PNG:

static void SetUInt(byte *pOut, uint uValue)
{
	pOut[0] = (byte)(uValue >> 24);
	pOut[1] = (byte)(uValue >> 16);
	pOut[2] = (byte)(uValue >> 8);
	pOut[3] = (byte)uValue;
}

static void WriteChunk(OUTPUT *pOutput, const char *sType, const byte *pData, uint uBytes)
{
	byte Head[8];
	byte Check[4];
	SetUInt(Head, uBytes);
	memcpy(Head + 4, sType, 4);
	SetUInt(Check, Crc32(Crc32(0, Head + 4, 4), pData, uBytes));
	Write(pOutput, Head, sizeof(Head));
	Write(pOutput, pData, uBytes);
	Write(pOutput, Check, sizeof(Check));
}

static int Absolute(int iValue)
{
	return (iValue < 0) ? -iValue : iValue;
}

//What each filter takes off a byte: nothing, the one on the left, the one above, the middle of both, or the closest of three.
static byte Predict(uint uFilter, int iLeft, int iAbove, int iCorner)
{
	switch(uFilter)
	{
		case 1:	return (byte)iLeft;
		case 2:	return (byte)iAbove;
		case 3:	return (byte)((iLeft + iAbove) / 2);
		case 4:
		{
			const int iToLeft = Absolute(iAbove - iCorner);
			const int iToAbove = Absolute(iLeft - iCorner);
			const int iToCorner = Absolute(iLeft + iAbove - 2 * iCorner);
			return (byte)((iToLeft <= iToAbove && iToLeft <= iToCorner) ? iLeft : (iToAbove <= iToCorner) ? iAbove : iCorner);
		}
	}
	return 0;
}

//The row with the filter that makes the smallest numbers, which usually compress best. pOut[0] is the number of the filter.
static void FilterRow(const byte *pRow, const byte *pAbove, uint uBytes, uint uPixelSize, byte *pTry, byte *pOut)
{
	uint uBest = 0xFFFFFFFF;
	for(uint uFilter = 0; uFilter < PNG_FILTERS; uFilter++)
	{
		uint uSum = 0;
		pTry[0] = (byte)uFilter;
		for(uint uByte = 0; uByte < uBytes; uByte++)
		{
			const int iLeft = (uByte >= uPixelSize) ? pRow[uByte - uPixelSize] : 0;
			const int iCorner = (uByte >= uPixelSize) ? pAbove[uByte - uPixelSize] : 0;
			const byte uValue = (byte)(pRow[uByte] - Predict(uFilter, iLeft, pAbove[uByte], iCorner));
			pTry[uByte + 1] = uValue;
			uSum += (uValue < 128) ? uValue : 256 - uValue;
		}
		if(uSum < uBest)
		{
			uBest = uSum;
			memcpy(pOut, pTry, uBytes + 1);
		}
	}
}

static voidpf WriterAlloc(voidpf pUser, uInt uCount, uInt uSize)
{
	(void)pUser;
	return calloc(uCount, uSize);
}

static void WriterFree(voidpf pUser, voidpf pAddress)
{
	(void)pUser;
	free(pAddress);
}

static void WritePNG(OUTPUT *pOutput, const Image *pImage)
{
	const uint uWidth = (uint)pImage->Width();
	const uint uHeight = (uint)pImage->Height();
	const uint *pPixels = pImage->Pixels();
	bool bAlpha = false;
	for(uint uPixel = 0; uPixel < uWidth * uHeight && !bAlpha; uPixel++)
	{
		bAlpha = ARGB_ALPHA(pPixels[uPixel]) != 255;
	}

	static const byte Signature[8] = {137, 'P', 'N', 'G', 13, 10, 26, 10};
	byte Header[13];
	SetUInt(Header, uWidth);
	SetUInt(Header + 4, uHeight);
	Header[8] = 8;					//Bits per sample.
	Header[9] = bAlpha ? 6 : 2;		//RGBA or RGB.
	Header[10] = Header[11] = Header[12] = 0;
	Write(pOutput, Signature, sizeof(Signature));
	WriteChunk(pOutput, "IHDR", Header, sizeof(Header));

	//This row, the one above, and two with a filter: one to try and the best one.
	const uint uPixelSize = bAlpha ? 4 : 3;
	const uint uRow = uWidth * uPixelSize;
	byte *pRows = (byte *)calloc(4, uRow + 1);
	byte *pPacked = (byte *)malloc(OUTPUT_SIZE);
	z_stream Stream;
	memset(&Stream, 0, sizeof(Stream));
	Stream.zalloc = WriterAlloc;
	Stream.zfree = WriterFree;
	if(!pRows || !pPacked || deflateInit(&Stream, Z_DEFAULT_COMPRESSION) != Z_OK)
	{
		free(pRows);
		free(pPacked);
		pOutput->sError = sNoMemory;
		return;
	}
	byte *pRow = pRows;
	byte *pAbove = pRows + (uRow + 1);
	byte *pTry = pRows + 2 * (uRow + 1);
	byte *pBest = pRows + 3 * (uRow + 1);

	Stream.next_out = pPacked;
	Stream.avail_out = OUTPUT_SIZE;
	int iResult = Z_OK;
	for(uint uY = 0; iResult != Z_STREAM_END && !pOutput->sError; uY++)
	{
		const bool bEnd = (uY >= uHeight);
		if(!bEnd)
		{
			byte *pByte = pRow;
			for(uint uX = 0; uX < uWidth; uX++)
			{
				const uint uColor = pPixels[uY * uWidth + uX];
				*pByte++ = (byte)(uColor >> 16);
				*pByte++ = (byte)(uColor >> 8);
				*pByte++ = (byte)uColor;
				if(bAlpha)
				{
					*pByte++ = (byte)(uColor >> 24);
				}
			}
			FilterRow(pRow, pAbove, uRow, uPixelSize, pTry, pBest);
			byte *pSwap = pAbove;
			pAbove = pRow;
			pRow = pSwap;
		}
		Stream.next_in = pBest;
		Stream.avail_in = bEnd ? 0 : uRow + 1;
		bool bFull;
		do {
			iResult = deflate(&Stream, bEnd ? Z_FINISH : Z_NO_FLUSH);
			bFull = (Stream.avail_out == 0);
			if(bFull || iResult == Z_STREAM_END)
			{
				WriteChunk(pOutput, "IDAT", pPacked, OUTPUT_SIZE - Stream.avail_out);
				Stream.next_out = pPacked;
				Stream.avail_out = OUTPUT_SIZE;
			}
		} while(bFull && iResult != Z_STREAM_END);
	}
	deflateEnd(&Stream);
	free(pRows);
	free(pPacked);
	WriteChunk(pOutput, "IEND", Header, 0);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//BMP:

static void SetLow(byte *pOut, uint uValue, uint uBytes)
{
	for(uint uByte = 0; uByte < uBytes; uByte++)
	{
		pOut[uByte] = (byte)(uValue >> (uByte * 8));
	}
}

static void WriteBMP(OUTPUT *pOutput, const Image *pImage)
{
	const uint uWidth = (uint)pImage->Width();
	const uint uHeight = (uint)pImage->Height();
	const uint uRow = ((uWidth * 3 + 3) / 4) * 4;
	byte *pRow = (byte *)calloc(1, uRow);
	if(!pRow)
	{
		pOutput->sError = sNoMemory;
		return;
	}

	byte Header[54];
	memset(Header, 0, sizeof(Header));
	Header[0] = 'B';
	Header[1] = 'M';
	SetLow(Header + 2, sizeof(Header) + uRow * uHeight, 4);
	SetLow(Header + 10, sizeof(Header), 4);
	SetLow(Header + 14, 40, 4);
	SetLow(Header + 18, uWidth, 4);
	SetLow(Header + 22, uHeight, 4);
	SetLow(Header + 26, 1, 2);
	SetLow(Header + 28, 24, 2);
	SetLow(Header + 34, uRow * uHeight, 4);
	SetLow(Header + 38, 3780, 4);	//96 pixels per inch, in meters.
	SetLow(Header + 42, 3780, 4);
	Write(pOutput, Header, sizeof(Header));

	for(uint uY = uHeight; uY > 0 && !pOutput->sError; uY--)
	{
		const uint *pPixels = pImage->Pixels() + (uY - 1) * uWidth;
		for(uint uX = 0; uX < uWidth; uX++)
		{
			const uint uAlpha = ARGB_ALPHA(pPixels[uX]);
			for(uint uPart = 0; uPart < 3; uPart++)
			{
				const uint uValue = (pPixels[uX] >> (uPart * 8)) & 255;
				pRow[uX * 3 + uPart] = (byte)((uValue * uAlpha + 255 * (255 - uAlpha) + 127) / 255);
			}
		}
		Write(pOutput, pRow, uRow);
	}
	free(pRow);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool HasExtension(const char *sPath, const char *sExtension)
{
	const int iDot = LastIndexOf(sPath, '.');
	return iDot >= 0 && strcmpi(sPath + iDot, sExtension) == 0;
}

bool ImageWriter::CanSave(const char *sPath)
{
	return HasExtension(sPath, ".png") || HasExtension(sPath, ".bmp");
}

bool ImageWriter::Save(const Image *pImage, const char *sPath, const char **sError)
{
	*sError = NULL;
	char sTemporary[APPLICATION_MAX_PATH];
	if(pImage->IsEmpty() || !CanSave(sPath))
	{
		*sError = "Pictures are saved as .png or .bmp files.";
		return false;
	}
	if(!FileSystem::MakeTemporary(sPath, sTemporary))
	{
		*sError = "The path is too long.";
		return false;
	}

	OUTPUT Output;
	Output.uUsed = 0;
	Output.sError = NULL;
	Output.pBuffer = (byte *)malloc(OUTPUT_SIZE);
	if(!Output.pBuffer)
	{
		*sError = sNoMemory;
		return false;
	}
	if(!Output.Target.Open(sTemporary, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE))
	{
		*sError = FileSystem::LastErrorText();
		free(Output.pBuffer);
		return false;
	}
	if(HasExtension(sPath, ".png"))
	{
		WritePNG(&Output, pImage);
	}
	else{
		WriteBMP(&Output, pImage);
	}
	Flush(&Output);
	Output.Target.Close();
	free(Output.pBuffer);

	if(!Output.sError && !FileSystem::Replace(sTemporary, sPath))
	{
		Output.sError = FileSystem::LastErrorText();
	}
	if(Output.sError)
	{
		FileSystem::DeleteFile(sTemporary);
		*sError = Output.sError;
		return false;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
