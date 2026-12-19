////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GAME_TEXTURE_H_
#define _GAME_TEXTURE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Texture: a picture that repeats in both directions, for walls and 3D objects. Its sides are powers of two, so that
        finding a pixel takes no division: other pictures are shrunk to the next smaller one.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Imaging/Image.h"
#include "../Forms/Painter.h"
#include "GameMath.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TEXTURE_MAX_SIZE	1024	//On a side.

class Texture {
public:
	Texture(void);
	~Texture(void);

	bool Load(const char *sPath);				//PNG or BMP, false if it could not be read.
	bool Create(const Image *pImage);			//Copies it.
	bool Create(const Image *pImage, const Rect &rPart);	//Only a part of it, for a picture with many textures.
	bool Create(int iWidth, int iHeight, uint uColor = 0);	//To draw on with Pixels(). Rounded down to powers of two.
	bool IsEmpty(void) const { return this->pPixels == NULL; }

	GAME_INLINE int Width(void) const { return 1 << this->uWidthBits; }
	GAME_INLINE int Height(void) const { return 1 << this->uHeightBits; }
	GAME_INLINE uint WidthBits(void) const { return this->uWidthBits; }		//Width() is 1 << WidthBits().
	GAME_INLINE uint HeightBits(void) const { return this->uHeightBits; }
	GAME_INLINE uint *Pixels(void) { return this->pPixels; }				//0xAARRGGBB, Width() * Height() of them.
	GAME_INLINE const uint *Pixels(void) const { return this->pPixels; }
	GAME_INLINE uint GetPixel(int iX, int iY) const			//Any place: it repeats.
	{
		return this->pPixels[((iY & (this->Height() - 1)) << this->uWidthBits) + (iX & (this->Width() - 1))];
	}

private:
	//Not copied: two objects would free the same pixels.
	Texture(const Texture &);
	Texture &operator=(const Texture &);

	uint *pPixels;
	uint uWidthBits;
	uint uHeightBits;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
