////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GRAPHICSSCREEN_H_
#define _GRAPHICSSCREEN_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Graphics mode, through the BIOS. UEFI has set the only mode that there is, so smaller ones are a part of that in the middle of the screen.
        The screen is normally in text mode, a process can ask for graphics while it runs. Only the process on
        the console in front can, see Consoles.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"
#include "../../../../Common/SysCall.H"
#include "../Core/BootInfo.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_GRAPHICS_MODES		48

#define POINTER_WIDTH			12
#define POINTER_HEIGHT			19

typedef BOOTCOLOR VBECOLOR; //The BIOS has it like that too.

typedef struct _tag_Video_Mode {
	GRAPHICSMODE Size;
	ushort uNumber;
	uintptr_t uMemoryAddress; //Physical, of the first pixel.
	uint uBytesPerLine;
	uint uScreenWidth;		//What the card is set to. Size is the picture, which can be smaller or larger for MakeMode().
	uint uScreenHeight;
	uint uOffset;			//Bytes from there to the first pixel, if the picture is not as large as the screen.
	uint uShownWidth;		//Like Size, or less if the picture is too large for the screen: then it is made smaller.
	uint uShownHeight;
	bool bSetSize;			//With SyntheticVideo::SetSize(), otherwise it is a part of the screen that UEFI has set.
	VBECOLOR Red;
	VBECOLOR Green;
	VBECOLOR Blue;
} VIDEOMODE;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//All of it needs gDisplayLock, see Consoles.h. Only the pointer also moves in the interrupt of the mouse, so that has gInputLock.
class GraphicsScreen {
public:
	bool GetMode(uint uIndex, GRAPHICSMODE *pOut);	//Returns false if there are no more modes.

	//Only for the console in front, see Consoles.h: it takes the text console off and on the screen. Start() also
	//	changes the size, it returns false if the size is not available.
	bool Start(uint uWidth, uint uHeight);
	//Any other size too, for a desktop that somebody at another system looks at. Without a mode for it, the picture is in the middle of a larger one,
	//	or it is made smaller for the largest one.
	bool StartAny(uint uWidth, uint uHeight);
	void SetTextMode(void);

	//Returns the console of the current process to text mode, with everything that was printed in the meantime. Does
	//	nothing in text mode.
	void Stop(void);

	//For a console that goes to the background: the whole screen, as the card has it.
	uint ScreenBytes(void);
	void SaveScreen(byte *pOut);
	void RestoreScreen(const byte *pIn);
	void ReadPixels(uint *pOut);	//The whole screen as 0x00RRGGBB, without a pointer on it. Slow.
	void Changed(uint uX, uint uY, uint uWidth, uint uHeight);	//Something was drawn there, for Hyper-V.
	bool IsPointerShown(void) { return this->bPointerVisible; }

	bool GetCurrentMode(GRAPHICSMODE *pOut);		//Returns false in text mode.
	bool IsValid(const GRAPHICSIMAGE *pImage);		//Is this a part of the screen, and are we in graphics mode?

	//Copies a part of an image to the same place on the screen. Check it with IsValid() first.
	void Draw(const GRAPHICSIMAGE *pImage);

	//The pointer of the mouse. Every process starts without it.
	void ShowPointer(bool bShow);
	void MovePointer(int iX, int iY);				//With gInputLock.

	bool GetFont(void *pOut);						//Gets the font of the text mode, GRAPHICS_FONT_BYTES in size.

private:
	void FindModes(void);
	void AddEfiModes(void);
	void AddMode(const VIDEOMODE *pMode);
	bool SetEfiSize(const VIDEOMODE *pMode);
	VIDEOMODE *FindMode(uint uWidth, uint uHeight);
	VIDEOMODE *MakeMode(uint uWidth, uint uHeight);
	bool SetMode(VIDEOMODE *pMode);

	VIDEOMODE Modes[MAX_GRAPHICS_MODES];
	uint uModeCount;
	bool bModesKnown;
	VIDEOMODE MadeModes[2];	//By MakeMode(): the current one, and the next one.

	uint GetPixelValue(uint uColor);				//Translates 0x00RRGGBB to what the card wants.
	uint GetColor(uint uValue);						//And back.
	void DrawPointer(void);
	void ErasePointer(void);
	bool IsUnderPointer(const GRAPHICSIMAGE *pImage);
	void ToShown(const GRAPHICSIMAGE *pImage, GRAPHICSIMAGE *pOut);
	uint PointerX(void) { return this->iPointerX * this->pCurrent->uShownWidth / this->pCurrent->Size.uWidth; }		//On the screen.
	uint PointerY(void) { return this->iPointerY * this->pCurrent->uShownHeight / this->pCurrent->Size.uHeight; }

	//The interrupt of the mouse also uses these, with gInputLock. It only remembers the new position while Draw() is busy.
	volatile bool bPointerVisible;
	volatile bool bDrawing;
	int iPointerX;
	int iPointerY;

	//The pointer that is on the screen now, and the pixels that were there before.
	volatile bool bPointerDrawn;
	uint uDrawnX;
	uint uDrawnY;
	uint uDrawnWidth;		//Less than the whole pointer at the edges of the screen.
	uint uDrawnHeight;
	byte uSavedPixels[POINTER_WIDTH * POINTER_HEIGHT * sizeof(uint)];

	VIDEOMODE *pCurrent;	//NULL in text mode.
	byte *pVideoMemory;
};

extern GraphicsScreen *Graphics;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
