////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GAME_TEXTURE_CPP_
#define _GAME_TEXTURE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Texture.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "Texture.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The largest power of two that is not more than iSize, as the number of bits.
static uint BitsOf(int iSize)
{
	uint uBits = 0;
	while((2 << uBits) <= iSize && (2 << uBits) <= TEXTURE_MAX_SIZE)
	{
		uBits++;
	}
	return uBits;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Texture::Texture(void)
{
	this->pPixels = NULL;
	this->uWidthBits = 0;
	this->uHeightBits = 0;
}

Texture::~Texture(void)
{
	delete [] this->pPixels;
}

//An empty one. GetPixel() needs sides that are a power of two, so 100 x 70 becomes 64 x 64.
bool Texture::Create(int iWidth, int iHeight, uint uColor)
{
	delete [] this->pPixels;
	this->uWidthBits = BitsOf(iWidth);
	this->uHeightBits = BitsOf(iHeight);
	const int iPixels = this->Width() * this->Height();
	this->pPixels = new uint[iPixels];
	for(int iPixel = 0; this->pPixels && iPixel < iPixels; iPixel++)
	{
		this->pPixels[iPixel] = uColor;
	}
	return this->pPixels != NULL;
}

bool Texture::Create(const Image *pImage)
{
	return pImage && this->Create(pImage, Rect(0, 0, pImage->Width(), pImage->Height()));
}

//Takes the nearest pixel of the part for each of its own.
bool Texture::Create(const Image *pImage, const Rect &rPart)
{
	if(!pImage || pImage->IsEmpty() || !this->Create(rPart.iWidth, rPart.iHeight))
	{
		return false;
	}
	for(int iY = 0; iY < this->Height(); iY++)
	{
		for(int iX = 0; iX < this->Width(); iX++)
		{
			this->pPixels[iY * this->Width() + iX] = pImage->GetPixel(rPart.iX + iX * rPart.iWidth / this->Width(),
				rPart.iY + iY * rPart.iHeight / this->Height());
		}
	}
	return true;
}

bool Texture::Load(const char *sPath)
{
	Image Picture;
	return Picture.Load(sPath) && this->Create(&Picture);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
