////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _IMAGEWRITER_CPP_
#define _IMAGEWRITER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See ImageWriter.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"

#include "ImageWriter.h"

#define BUFFER_SIZE	(1024 * 1024)	//Large writes go to the disk at once, and are the fastest.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ImageWriter::ImageWriter(const String &Path) : Path(Path)
{
	this->uPosition = 0;
	this->uUsed = 0;
	this->pBuffer = (byte *)malloc(BUFFER_SIZE);
	if(!this->pBuffer)
	{
		FailBuild("There is not enough memory.");
	}
	if(!this->Output.Open(Path.Text(), FILE_WRITE | FILE_CREATE | FILE_TRUNCATE))
	{
		FailBuild("%s: %s", FileSystem::LastErrorText(), Path.Text());
	}
}

ImageWriter::~ImageWriter(void)
{
	free(this->pBuffer);
}

void ImageWriter::Flush(void)
{
	if(this->uUsed && this->Output.Write(this->pBuffer, this->uUsed) != this->uUsed)
	{
		FailBuild("%s: %s", FileSystem::LastErrorText(), this->Path.Text());
	}
	this->uUsed = 0;
}

void ImageWriter::Add(const void *pData, uint uBytes)
{
	const byte *pBytes = (const byte *)pData;
	this->uPosition += uBytes;
	while(uBytes)
	{
		const uint uPart = (uBytes < BUFFER_SIZE - this->uUsed) ? uBytes : BUFFER_SIZE - this->uUsed;
		if(pBytes)
		{
			memcpy(this->pBuffer + this->uUsed, pBytes, uPart);
			pBytes += uPart;
		}
		else{
			memset(this->pBuffer + this->uUsed, 0, uPart);
		}
		this->uUsed += uPart;
		uBytes -= uPart;
		if(this->uUsed == BUFFER_SIZE)
		{
			this->Flush();
		}
	}
}

void ImageWriter::WriteAt(ui64 uPosition, const void *pData, uint uBytes)
{
	if(uPosition < this->uPosition)
	{
		FailBuild("The parts of the image are not in their order.");
	}
	while(this->uPosition < uPosition)
	{
		const ui64 uGap = uPosition - this->uPosition;
		this->Add(NULL, (uGap < BUFFER_SIZE) ? (uint)uGap : BUFFER_SIZE);
	}
	this->Add(pData, uBytes);
}

void ImageWriter::Finish(ui64 uSize)
{
	this->WriteAt(uSize, NULL, 0);
	this->Flush();
	this->Output.Close();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
