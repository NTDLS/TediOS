////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GAME_SPRITESHEET_H_
#define _GAME_SPRITESHEET_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    SpriteSheet: one picture with many small ones of the same size in it, called frames: the steps of an animation, or
        the cards of a deck. They are numbered from 0, from left to right and then down.

            this->Cards.Load("C:\\AppData\\Solitaire\\Cards.png", 72, 96);
            this->Cards.Draw(pPainter, iCard, iX, iY);
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Forms/Painter.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class SpriteSheet {
public:
	SpriteSheet(void);

	bool Load(const char *sPath, int iFrameWidth, int iFrameHeight);	//False: ErrorText() says why.
	bool LoadMemory(const void *pData, uint uSize, int iFrameWidth, int iFrameHeight);
	bool Create(int iFrameWidth, int iFrameHeight, int iColumns, int iRows = 1);	//Transparent, to draw on with Picture().
	bool IsEmpty(void) const { return this->Sheet.IsEmpty(); }
	const char *ErrorText(void) const { return this->Sheet.ErrorText(); }

	int FrameWidth(void) const { return this->iFrameWidth; }
	int FrameHeight(void) const { return this->iFrameHeight; }
	int Count(void) const { return this->iColumns * this->iRows; }
	Rect FrameRect(int iFrame) const;		//Where it is in the picture.
	Image *Picture(void) { return &this->Sheet; }
	const Image *Picture(void) const { return &this->Sheet; }

	//Nothing for a frame that does not exist. uOpacity is 0 to 255.
	void Draw(Painter *pPainter, int iFrame, int iX, int iY, uint uOpacity = 255) const;
	void Draw(Painter *pPainter, int iFrame, const Rect &rTarget, uint uOpacity = 255) const;	//Stretched.

private:
	bool SetFrames(bool bLoaded, int iFrameWidth, int iFrameHeight);

	Image Sheet;
	int iFrameWidth;
	int iFrameHeight;
	int iColumns;
	int iRows;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
