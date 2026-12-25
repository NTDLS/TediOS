////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _REMOTESCREEN_CPP_
#define _REMOTESCREEN_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of RemoteScreen.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "Desktops.h"
#include "RemoteScreen.h"

#include "../Core/Loader.H"
#include "../Core/MemoryManager.h"
#include "../Core/Scheduler.h"
#include "../Drivers/Consoles.h"
#include "../Drivers/GraphicsScreen.h"
#include "../Drivers/Keyboard.h"
#include "../Drivers/Mouse.h"
#include "../Drivers/PS2Controller.h"
#include "../Drivers/SerialPort.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TILES_ACROSS(uWidth)	(((uWidth) + SCREEN_TILE_WIDTH - 1) / SCREEN_TILE_WIDTH)
#define TILES_DOWN(uHeight)		(((uHeight) + SCREEN_TILE_HEIGHT - 1) / SCREEN_TILE_HEIGHT)
#define KEY_COUNT				(sizeof(KEYSTATE) * 8)

static uint gWatcher;			//The process that watches, 0 for none.
static uint *gPixels;			//The copy. NULL in text mode, or without memory.
static uint gWidth;				//0 in text mode.
static uint gHeight;
static uint gChanged[SCREEN_TILE_WORDS];	//A bit for each tile, a row at a time.
static KEYSTATE gDown;			//The keys that the watcher holds down.
static bool gButtons;			//It holds a button of the mouse down.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void MarkTiles(uint uX, uint uY, uint uWidth, uint uHeight)
{
	const uint uAcross = TILES_ACROSS(gWidth);
	for(uint uRow = uY / SCREEN_TILE_HEIGHT; uRow <= (uY + uHeight - 1) / SCREEN_TILE_HEIGHT; uRow++)
	{
		for(uint uColumn = uX / SCREEN_TILE_WIDTH; uColumn <= (uX + uWidth - 1) / SCREEN_TILE_WIDTH; uColumn++)
		{
			const uint uTile = uRow * uAcross + uColumn;
			gChanged[uTile / 32] |= 1u << (uTile % 32);
		}
	}
}

static void FreeCopy(void)
{
	if(gPixels)
	{
		free(gPixels); //free(NULL) is not allowed in the kernel.
		gPixels = NULL;
	}
}

void RemoteScreen::SizeChanged(uint uWidth, uint uHeight)
{
	if(!gWatcher)
	{
		return;
	}
	if(uWidth == 0)
	{
		gWidth = 0; //The copy stays: this also runs for the blue screen.
		gHeight = 0;
		return;
	}
	FreeCopy();
	gWidth = uWidth;
	gHeight = uHeight;
	if(uWidth <= SCREEN_MAX_SIZE && uHeight <= SCREEN_MAX_SIZE)
	{
		gPixels = (uint *)calloc(uWidth * uHeight, sizeof(uint));
	}
	if(gPixels)
	{
		memset(gChanged, 0, sizeof(gChanged));
		MarkTiles(0, 0, uWidth, uHeight);
	}
}

void RemoteScreen::Drawn(const GRAPHICSIMAGE *pImage)
{
	if(!gWatcher || !gPixels || !gWidth)
	{
		return;
	}
	//Much is drawn again as it was. That does not count as changed, because the way to the other system is slow.
	const uint uEnd = pImage->uX + pImage->uWidth;
	for(uint uLine = pImage->uY; uLine < pImage->uY + pImage->uHeight; uLine++)
	{
		for(uint uX = pImage->uX; uX < uEnd; )
		{
			const uint uTileEnd = (uX / SCREEN_TILE_WIDTH + 1) * SCREEN_TILE_WIDTH;
			const uint uCount = ((uTileEnd < uEnd) ? uTileEnd : uEnd) - uX;
			const uint uStart = uLine * gWidth + uX;
			if(memcmp(gPixels + uStart, (void *)(pImage->pPixels + uStart), uCount * sizeof(uint)) != 0)
			{
				memcpy(gPixels + uStart, pImage->pPixels + uStart, uCount * sizeof(uint));
				MarkTiles(uX, uLine, uCount, 1);
			}
			uX += uCount;
		}
	}
}

//Not for a desktop: that has an image of its own, which has all colors.
void RemoteScreen::Restored(void)
{
	if(!gWatcher || !gPixels || !gWidth)
	{
		return;
	}
	const bool bPointer = Graphics->IsPointerShown();
	Graphics->ShowPointer(false);
	Graphics->ReadPixels(gPixels);
	Graphics->ShowPointer(bPointer);
	MarkTiles(0, 0, gWidth, gHeight);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//With gDisplayLock. A connection can end while keys are down, which nobody would release then.
static void ReleaseAll(void)
{
	const uint uFlags = KLock_Acquire(&gInputLock);
	for(uint uKey = 0; uKey < KEY_COUNT; uKey++)
	{
		if(gDown.uDown[uKey / 32] & (1u << (uKey % 32)))
		{
			KBD->HandleKeyChange(uKey, false);
		}
	}
	KLock_Release(&gInputLock, uFlags);
	memset(&gDown, 0, sizeof(gDown));
	if(gButtons)
	{
		Mouse->HandleMovement(0, 0, 0, 0);
		gButtons = false;
	}
	PS2Controller::WakeWaiters();
}

bool RemoteScreen::Start(void)
{
	{
		MutexGuard Guard(&gDisplayLock);
		const uint uProcessId = CurrentProcessId();
		if(gWatcher && gWatcher != uProcessId)
		{
			return false;
		}
		if(!gWatcher)
		{
			Serial->Log("Process %u watches the screen", uProcessId);
		}
		gWatcher = uProcessId;
		GRAPHICSMODE Mode;
		if(!Graphics->GetCurrentMode(&Mode))
		{
			SizeChanged(0, 0);
		}
		else{
			SizeChanged(Mode.uWidth, Mode.uHeight);
			if(Consoles::Front()->pDesktop)
			{
				Desktops::ConsoleShown(Consoles::Front()); //Draws all of it.
			}
			else{
				Restored();
			}
		}
	}
	if(Mouse->Arrived())
	{
		Desktops::MouseArrived();
	}
	return true;
}

void RemoteScreen::Stop(void)
{
	CloseProcess(CurrentProcessId());
}

void RemoteScreen::CloseProcess(uint uProcessId)
{
	MutexGuard Guard(&gDisplayLock);
	if(!gWatcher || gWatcher != uProcessId)
	{
		return;
	}
	ReleaseAll();
	gWatcher = 0;
	gWidth = 0;
	gHeight = 0;
	FreeCopy();
	Desktops::SetRemoteSize(0, 0);
	Serial->Log("Process %u does not watch the screen anymore", uProcessId);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Both 0 for no size.
bool RemoteScreen::SetSize(uint uWidth, uint uHeight)
{
	MutexGuard Guard(&gDisplayLock);
	const bool bNone = uWidth == 0 && uHeight == 0;
	if(!gWatcher || gWatcher != CurrentProcessId() || uWidth > SCREEN_MAX_SIZE || uHeight > SCREEN_MAX_SIZE
		|| (!bNone && (uWidth < SCREEN_MIN_SIZE || uHeight < SCREEN_MIN_SIZE)))
	{
		return false;
	}
	Desktops::SetRemoteSize(uWidth, uHeight);
	return true;
}

//Copies the tiles that have changed, and says which ones.
static void CopyTiles(uint *pPixels, uint *pTiles)
{
	const uint uAcross = TILES_ACROSS(gWidth);
	const uint uCount = uAcross * TILES_DOWN(gHeight);
	for(uint uTile = 0; uTile < uCount; uTile++)
	{
		if(!(gChanged[uTile / 32] & (1u << (uTile % 32))))
		{
			continue;
		}
		const uint uX = uTile % uAcross * SCREEN_TILE_WIDTH;
		const uint uY = uTile / uAcross * SCREEN_TILE_HEIGHT;
		const uint uWidth = (gWidth - uX < SCREEN_TILE_WIDTH) ? gWidth - uX : SCREEN_TILE_WIDTH;
		const uint uHeight = (gHeight - uY < SCREEN_TILE_HEIGHT) ? gHeight - uY : SCREEN_TILE_HEIGHT;
		for(uint uLine = uY; uLine < uY + uHeight; uLine++)
		{
			memcpy(pPixels + uLine * gWidth + uX, gPixels + uLine * gWidth + uX, uWidth * sizeof(uint));
		}
	}
	memcpy(pTiles, gChanged, sizeof(gChanged));
	memset(gChanged, 0, sizeof(gChanged));
}

bool RemoteScreen::Read(SYSSCREENSTATE *pOut, uint *pPixels, uint uWidth, uint uHeight, ushort *pText)
{
	MutexGuard Guard(&gDisplayLock);
	if(!gWatcher || gWatcher != CurrentProcessId() || (gWidth && !gPixels))
	{
		return false;
	}
	memset(pOut, 0, sizeof(*pOut));
	pOut->uCursor = SCREEN_NO_CURSOR;
	if(gWidth)
	{
		pOut->uWidth = gWidth;
		pOut->uHeight = gHeight;
		pOut->bPointer = Graphics->IsPointerShown();
		if(uWidth == gWidth && uHeight == gHeight)
		{
			CopyTiles(pPixels, pOut->uTiles);
		}
		return true;
	}

	TextConsole *pConsole = &Consoles::Front()->Text;
	SYSSCREENINFO Info;
	pConsole->GetInfo(&Info);
	pOut->bText = true;
	pOut->uWidth = Info.uWidth;
	pOut->uHeight = Info.uHeight;
	pOut->uCursor = pConsole->IsCursorShown() ? Info.uY * Info.uWidth + Info.uX : SCREEN_NO_CURSOR;
	return Info.uPageBytes <= SCREEN_TEXT_BYTES && pConsole->ReadPage(pText, Info.uPageBytes);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void HandleKey(uint uKey, bool bDown)
{
	if(uKey == 0 || uKey >= KEY_COUNT)
	{
		return;
	}
	const uint uBit = 1u << (uKey % 32);
	gDown.uDown[uKey / 32] = bDown ? gDown.uDown[uKey / 32] | uBit : gDown.uDown[uKey / 32] & ~uBit;
	const uint uFlags = KLock_Acquire(&gInputLock);
	KBD->HandleKeyChange(uKey, bDown);
	KLock_Release(&gInputLock, uFlags);
}

//The mouse driver wants a position from 0 to MOUSE_MAX_POSITION. Rounded up, because it rounds down: that gives the same pixel.
static uint ToPosition(int iPixel, uint uSize)
{
	const uint uLast = (uSize > 1) ? uSize - 1 : 1;
	const uint uPixel = (iPixel < 0) ? 0 : ((uint)iPixel > uLast) ? uLast : iPixel;
	return (uPixel * MOUSE_MAX_POSITION + uLast - 1) / uLast;
}

bool RemoteScreen::Input(const SCREENINPUT *pIn, bool bForce)
{
	MutexGuard Guard(&gDisplayLock);
	if(!gWatcher || gWatcher != CurrentProcessId() || (!bForce && !(KBD->HasRoom() && Mouse->HasRoom())))
	{
		return false;
	}
	switch(pIn->uType)
	{
		case SCREENINPUT_KEY:
			HandleKey(pIn->uKey, pIn->bDown);
			break;
		case SCREENINPUT_CHARACTER:
		{
			const uint uFlags = KLock_Acquire(&gInputLock);
			KBD->HandleCharacter((uchar)pIn->uKey);
			KLock_Release(&gInputLock, uFlags);
			break;
		}
		case SCREENINPUT_MOUSE:
			if(gWidth)
			{
				gButtons = pIn->uButtons != 0;
				Mouse->HandlePosition(ToPosition(pIn->iX, gWidth), ToPosition(pIn->iY, gHeight), (byte)pIn->uButtons, pIn->iWheel, true);
			}
			break;
		case SCREENINPUT_LOCKS:
		{
			ReleaseAll();
			const uint uFlags = KLock_Acquire(&gInputLock);
			KBD->SetLocks((pIn->uKey & SCREENLOCK_NUM) != 0, (pIn->uKey & SCREENLOCK_CAPS) != 0);
			KLock_Release(&gInputLock, uFlags);
			break;
		}
	}
	PS2Controller::WakeWaiters();
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
