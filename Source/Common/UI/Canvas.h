////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CANVAS_H_
#define _CANVAS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    An image of the whole screen in the memory of the process, with functions to draw on it. Nothing is visible until
        Show() copies it to the screen, so the user never sees a half finished drawing.

    Colors are 0x00RRGGBB, or a COLOR_* of Theme.h. Everything outside of the canvas is ignored.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Types.H"
#include "../SysCall.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define RGB(uRed, uGreen, uBlue)	((((uint)(uRed)) << 16) | (((uint)(uGreen)) << 8) | ((uint)(uBlue)))

class Canvas {
public:
	//The largest of 1024 x 768, 800 x 600 and 640 x 480 that the screen has. False if it has none of them.
	static bool PickMode(int *pWidth, int *pHeight);

	bool Initialize(int iWidth, int iHeight);
	void Destroy(void);

	int Width(void) { return this->iWidth; }
	int Height(void) { return this->iHeight; }

	void SetPixel(int iX, int iY, uint uColor);
	void FillRect(int iX, int iY, int iRectWidth, int iRectHeight, uint uColor);
	void DrawRect(int iX, int iY, int iRectWidth, int iRectHeight, uint uColor);
	void DrawLine(int iX1, int iY1, int iX2, int iY2, uint uColor);
	void DrawCircle(int iCenterX, int iCenterY, int iRadius, uint uColor);

	//Each pixel of the font becomes a square of iScale pixels. The background stays as it is.
	void DrawChar(int iX, int iY, unsigned char cCharacter, uint uColor, int iScale);
	void DrawText(int iX, int iY, const char *sText, uint uColor, int iScale);
	//One character with its background, the fast way to draw a grid of text.
	void DrawCell(int iX, int iY, unsigned char cCharacter, uint uColor, uint uBackground);
	//Without scaling, and ends with "..." if it is wider than iMaxWidth pixels.
	void DrawTextFit(int iX, int iY, const char *sText, uint uColor, int iMaxWidth);

	//Copies a part of the canvas to or from pBuffer, which must have room for iRectWidth * iRectHeight pixels.
	void SaveRect(int iX, int iY, int iRectWidth, int iRectHeight, uint *pBuffer);
	void RestoreRect(int iX, int iY, int iRectWidth, int iRectHeight, const uint *pBuffer);

	bool Show(void);
	bool Show(int iX, int iY, int iRectWidth, int iRectHeight); //Only this part.

private:
	//Removes what is outside of the canvas. Returns false if nothing is left.
	bool Clip(int *iX, int *iY, int *iRectWidth, int *iRectHeight);

	uint *pPixels;
	int iWidth;
	int iHeight;
	byte uFont[GRAPHICS_FONT_BYTES];
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
