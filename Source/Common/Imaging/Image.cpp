////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _IMAGING_IMAGE_CPP_
#define _IMAGING_IMAGE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Image.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Image.h"
#include "PNG.h"
#include "BMP.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Image::Image(void)
{
	this->pPixels = NULL;
	this->iWidth = 0;
	this->iHeight = 0;
	this->uError = IMAGE_OK;
}

Image::~Image(void)
{
	free(this->pPixels);
}

void Image::Clear(void)
{
	free(this->pPixels);
	this->pPixels = NULL;
	this->iWidth = 0;
	this->iHeight = 0;
}

bool Image::Allocate(int iWidth, int iHeight)
{
	this->Clear();
	//Both sides are checked first, so that the product can not overflow.
	if(iWidth <= 0 || iHeight <= 0 || iWidth > IMAGE_MAX_SIZE || iHeight > IMAGE_MAX_SIZE
		|| (uint)iWidth * (uint)iHeight > IMAGE_MAX_PIXELS)
	{
		this->uError = IMAGE_ERROR_SIZE;
		return false;
	}
	this->pPixels = (uint *)malloc((uint)iWidth * (uint)iHeight * sizeof(uint));
	if(!this->pPixels)
	{
		this->uError = IMAGE_ERROR_MEMORY;
		return false;
	}
	this->iWidth = iWidth;
	this->iHeight = iHeight;
	this->uError = IMAGE_OK;
	return true;
}

bool Image::Create(int iWidth, int iHeight, uint uColor)
{
	if(!this->Allocate(iWidth, iHeight))
	{
		return false;
	}
	const uint uCount = (uint)iWidth * (uint)iHeight;
	for(uint uPixel = 0; uPixel < uCount; uPixel++)
	{
		this->pPixels[uPixel] = uColor;
	}
	return true;
}

bool Image::LoadMemory(const void *pData, uint uSize)
{
	this->Clear();
	const byte *pBytes = (const byte *)pData;
	this->uError = IsPNG(pBytes, uSize) ? DecodePNG(pBytes, uSize, this)
		: IsBMP(pBytes, uSize) ? DecodeBMP(pBytes, uSize, this) : IMAGE_ERROR_FORMAT;
	if(this->uError != IMAGE_OK)
	{
		this->Clear();
		return false;
	}
	return true;
}

bool Image::Load(const char *sPath)
{
	this->Clear();
	SYSFILEINFO Info;
	if(!FileSystem::GetFileInfo(sPath, &Info) || (Info.uAttributes & FILEATTRIB_DIRECTORY))
	{
		this->uError = IMAGE_ERROR_FILE;
		return false;
	}
	if(Info.uSize > IMAGE_MAX_FILE)
	{
		this->uError = IMAGE_ERROR_SIZE;
		return false;
	}

	byte *pData = (byte *)malloc(Info.uSize ? Info.uSize : 1);
	if(!pData)
	{
		this->uError = IMAGE_ERROR_MEMORY;
		return false;
	}
	File Input;
	uint uRead = 0;
	if(Input.Open(sPath, FILE_READ))
	{
		while(uRead < Info.uSize)
		{
			const uint uBytes = Input.Read(pData + uRead, (uint)(Info.uSize - uRead));
			if(uBytes == 0 || uBytes == FILE_ERROR)
			{
				break;
			}
			uRead += uBytes;
		}
	}
	const bool bLoaded = (uRead == Info.uSize) ? this->LoadMemory(pData, uRead) : false;
	if(uRead != Info.uSize)
	{
		this->uError = IMAGE_ERROR_FILE;
	}
	free(pData);
	return bLoaded;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint Image::GetPixel(int iX, int iY) const
{
	if(iX < 0 || iY < 0 || iX >= this->iWidth || iY >= this->iHeight)
	{
		return 0;
	}
	return this->pPixels[iY * this->iWidth + iX];
}

void Image::SetPixel(int iX, int iY, uint uColor)
{
	if(iX >= 0 && iY >= 0 && iX < this->iWidth && iY < this->iHeight)
	{
		this->pPixels[iY * this->iWidth + iX] = uColor;
	}
}

const char *Image::ErrorText(uint uError)
{
	switch(uError)
	{
		case IMAGE_OK:
			return "No error.";
		case IMAGE_ERROR_FILE:
			return "The file could not be read.";
		case IMAGE_ERROR_FORMAT:
			return "It is not a PNG or BMP picture.";
		case IMAGE_ERROR_DAMAGED:
			return "The picture is damaged.";
		case IMAGE_ERROR_UNSUPPORTED:
			return "The picture uses something that TediOS does not read.";
		case IMAGE_ERROR_SIZE:
			return "The picture is too large.";
		case IMAGE_ERROR_MEMORY:
			return "There is not enough memory for the picture.";
	}
	return "Unknown error.";
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
