////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TEXTSCREEN_CPP_
#define _TEXTSCREEN_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Text on a screen that has no text mode, see TextScreen.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#pragma GCC optimize ("O2")

#include "../../../../Common/STDLib.H"

#include "Console.h"
#include "Consoles.h"
#include "Font8x16.h"
#include "TextScreen.h"

#include "../Core/Efi.h"
#include "../Core/Scheduler.h"
#include "../HyperV/SyntheticVideo.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define FONT_WIDTH			8
#define FONT_HEIGHT			16
#define GOOD_WIDTH			100			//The characters are as large as possible, while there are still at least so many of them.
#define GOOD_HEIGHT			30
#define MOST_WIDTH			132			//More would not fit in TEXT_MAX_CELLS.
#define MOST_HEIGHT			60
#define MAX_SCALE			8
#define NOT_DRAWN			0xFFFFFFFFu
#define CELL_CURSOR			0x10000u	//In gDrawn: the character has the cursor. Its first and last line are in the bits above that.
#define DRAW_TIME			10			//Milliseconds between two pictures.
#define DRAW_STACK_SIZE		8192

//The colors of a text mode, as 0x00RRGGBB.
static const uint gColors[16] = {
	0x000000, 0x0000AA, 0x00AA00, 0x00AAAA, 0xAA0000, 0xAA00AA, 0xAA5500, 0xAAAAAA,
	0x555555, 0x5555FF, 0x55FF55, 0x55FFFF, 0xFF5555, 0xFF55FF, 0xFFFF55, 0xFFFFFF
};

static byte *gScreen;					//NULL if this is not used.
static uint gLineBytes;
static uint gScale;						//How many pixels wide and high a dot of the font is.
static uint gColumns;
static uint gLines;
static uint gLeft;						//The first pixel: the text is in the middle.
static uint gTop;
static uint gPixels[16];				//gColors, as the screen wants them.
static uint gDrawn[TEXT_MAX_CELLS];		//What is on the screen.

static volatile bool gThread;
static volatile uint gChanged;
static WAITQUEUE gQueue;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint PixelPart(uint uColor, const BOOTCOLOR *pColor)
{
	return ((uColor & 0xFF) >> (8 - pColor->uBits)) << pColor->uPosition;
}

bool TextScreen::Initialize(void)
{
	const BOOTEFI *pEfi = Efi::Info();
	if(!pEfi || !(gScreen = Efi::ScreenMemory()))
	{
		return false;
	}
	gLineBytes = pEfi->uScreenLine;
	gScale = MAX_SCALE;
	while(gScale > 1 && (pEfi->uScreenWidth / (FONT_WIDTH * gScale) < GOOD_WIDTH || pEfi->uScreenHeight / (FONT_HEIGHT * gScale) < GOOD_HEIGHT))
	{
		gScale--;
	}
	gColumns = pEfi->uScreenWidth / (FONT_WIDTH * gScale);
	gLines = pEfi->uScreenHeight / (FONT_HEIGHT * gScale);
	gColumns = (gColumns < MOST_WIDTH) ? gColumns : MOST_WIDTH;
	gLines = (gLines < MOST_HEIGHT) ? gLines : MOST_HEIGHT;
	if(!gColumns || !gLines)
	{
		gScreen = NULL;
		return false;
	}
	gLeft = (pEfi->uScreenWidth - gColumns * FONT_WIDTH * gScale) / 2;
	gTop = (pEfi->uScreenHeight - gLines * FONT_HEIGHT * gScale) / 2;
	for(uint uColor = 0; uColor < 16; uColor++)
	{
		gPixels[uColor] = PixelPart(gColors[uColor] >> 16, &pEfi->Red) | PixelPart(gColors[uColor] >> 8, &pEfi->Green)
			| PixelPart(gColors[uColor], &pEfi->Blue);
	}
	Clear();
	return true;
}

bool TextScreen::IsUsed(void)
{
	return gScreen != NULL;
}

uint TextScreen::Width(void)
{
	return gColumns;
}

uint TextScreen::Height(void)
{
	return gLines;
}

const byte *TextScreen::Font(void)
{
	return gFont8x16;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TextScreen::Clear(void)
{
	const BOOTEFI *pEfi = Efi::Info();
	for(uint uLine = 0; uLine < pEfi->uScreenHeight; uLine++)
	{
		volatile uint *pOut = (volatile uint *)(gScreen + uLine * gLineBytes);
		for(uint uPixel = 0; uPixel < pEfi->uScreenWidth; uPixel++)
		{
			*pOut++ = 0;
		}
	}
	for(uint uCell = 0; uCell < TEXT_MAX_CELLS; uCell++)
	{
		gDrawn[uCell] = NOT_DRAWN;
	}
	SyntheticVideo::Changed(0, 0, pEfi->uScreenWidth, pEfi->uScreenHeight);
}

//Each line of the character is made once, and written as often as the scale says: the screen must not be read, that is very slow.
static void DrawCell(uint uCell, uint uText, const TEXTPICTURE *pPicture)
{
	const uint uWidth = FONT_WIDTH * gScale;
	const uint uFront = gPixels[(uText >> 8) & 15];
	const uint uBack = gPixels[(uText >> 12) & 15];
	const byte *pDots = gFont8x16 + (uText & 0xFF) * FONT_HEIGHT;
	byte *pOut = gScreen + (gTop + (uCell / gColumns) * FONT_HEIGHT * gScale) * gLineBytes + (gLeft + (uCell % gColumns) * uWidth) * sizeof(uint);
	uint uLine[FONT_WIDTH * MAX_SCALE];

	for(uint uRow = 0; uRow < FONT_HEIGHT; uRow++)
	{
		const bool bCursor = (uText & CELL_CURSOR) && uRow >= pPicture->uCursorTop && uRow <= pPicture->uCursorBottom;
		const uint uDots = bCursor ? 0xFF : pDots[uRow];
		for(uint uPixel = 0; uPixel < uWidth; uPixel++)
		{
			uLine[uPixel] = (uDots & (0x80 >> (uPixel / gScale))) ? uFront : uBack;
		}
		for(uint uCopy = 0; uCopy < gScale; uCopy++)
		{
			volatile uint *pPixels = (volatile uint *)pOut;
			for(uint uPixel = 0; uPixel < uWidth; uPixel++)
			{
				pPixels[uPixel] = uLine[uPixel];
			}
			pOut += gLineBytes;
		}
	}
}

void TextScreen::Draw(const TEXTPICTURE *pPicture)
{
	const uint uCells = gColumns * gLines;
	const uint uCursor = (pPicture->uCursorTop < FONT_HEIGHT) ? pPicture->uCursor : NOT_DRAWN;
	const uint uCursorBits = CELL_CURSOR | (pPicture->uCursorTop << 17) | ((pPicture->uCursorBottom & 31) << 22);
	uint uFirst = uCells, uLast = 0;
	for(uint uCell = 0; uCell < uCells; uCell++)
	{
		const uint uText = pPicture->pText[uCell] | ((uCell == uCursor) ? uCursorBits : 0);
		if(uText != gDrawn[uCell])
		{
			gDrawn[uCell] = uText;
			DrawCell(uCell, uText, pPicture);
			uFirst = (uCell < uFirst) ? uCell : uFirst;
			uLast = uCell;
		}
	}
	if(uFirst < uCells)
	{
		//Whole lines of text, from the first one to the last one.
		const uint uTop = uFirst / gColumns;
		const uint uHeight = FONT_HEIGHT * gScale;
		SyntheticVideo::Changed(gLeft, gTop + uTop * uHeight, gColumns * FONT_WIDTH * gScale, (uLast / gColumns - uTop + 1) * uHeight);
	}
}

void TextScreen::Changed(const TEXTPICTURE *pPicture)
{
	if(!gThread)
	{
		Draw(pPicture);
	}
	else if(!AtomicExchange(&gChanged, 1))
	{
		Scheduler::WakeAll(&gQueue);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void DrawThread(void *pArgument)
{
	(void)Bkl::ReleaseAll(); //gDisplayLock is enough.
	for(;;)
	{
		const uint uSeen = gQueue.uGeneration;
		if(!gChanged)
		{
			(void)Scheduler::Wait(&gQueue, uSeen, WAIT_FOREVER, false);
			continue;
		}
		{
			MutexGuard Guard(&gDisplayLock); //Not in graphics mode, and the console in front stays there.
			(void)AtomicExchange(&gChanged, 0); //Before it reads the text. What changes after this wakes it again.
			Consoles::Front()->Text.DrawScreen();
		}
		(void)Scheduler::Sleep(DRAW_TIME, false);
	}
}

bool TextScreen::StartDrawing(void)
{
	if(gScreen && !gThread)
	{
		gThread = Scheduler::CreateThread("Text screen", DrawThread, NULL, DRAW_STACK_SIZE) != NULL;
	}
	return !gScreen || gThread;
}

void TextScreen::StopDrawing(void)
{
	gThread = false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
