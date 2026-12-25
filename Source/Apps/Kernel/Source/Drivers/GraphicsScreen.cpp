////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GRAPHICSSCREEN_CPP_
#define _GRAPHICSSCREEN_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Graphics mode, with the VESA functions of the video BIOS (VBE 2.0 or newer). It is only used to find and set the mode,
        after that the screen is simply a range of memory with the color of each pixel.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "GraphicsScreen.h"
#include "Consoles.h"
#include "Mouse.h"
#include "PS2Controller.h"
#include "SerialPort.h"
#include "TextScreen.h"

#include "../Core/BIOS.H"
#include "../Core/Efi.h"
#include "../Core/Paging.H"
#include "../Core/System.h"
#include "../Desktop/RemoteScreen.h"
#include "../HyperV/SyntheticVideo.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define VBE_SUCCESS				0x004F
#define VBE_USE_LINEAR_MEMORY	0x4000
#define VBE_LIST_END			0xFFFF

//Supported by this monitor and card, graphics, and all pixels are in one range of memory.
#define VBE_MODE_REQUIRED		(0x0001 | 0x0010 | 0x0080)
#define VBE_MODEL_DIRECT_COLOR	6

#define MODE_INFO_ADDRESS		(BIOS_BUFFER_ADDRESS + 0x800u) //The list of modes can be in the first part.

#define MAX_LISTED_MODES		256

typedef struct _tag_VBE_Info {
	char sSignature[4];
	ushort uVersion;
	uint uOEMText;
	uint uCapabilities;
	ushort uModesOffset;
	ushort uModesSegment;
	ushort uMemory;
} __attribute__((packed)) VBEINFO;

typedef struct _tag_VBE_Mode_Info {
	ushort uAttributes;
	byte uWindows[14];
	ushort uBytesPerLine;
	ushort uWidth;
	ushort uHeight;
	byte uCharacterWidth;
	byte uCharacterHeight;
	byte uPlanes;
	byte uBitsPerPixel;
	byte uBanks;
	byte uMemoryModel;
	byte uUnused[3];
	VBECOLOR Red;
	VBECOLOR Green;
	VBECOLOR Blue;
	VBECOLOR Reserved;
	byte uDirectColor;
	uint uMemoryAddress;
	uint uUnused2;
	ushort uUnused3;
	//VBE 3.0, for linear memory:
	ushort uLinearBytesPerLine;
	byte uLinearPages[2];
	VBECOLOR LinearRed;
	VBECOLOR LinearGreen;
	VBECOLOR LinearBlue;
} __attribute__((packed)) VBEMODEINFO;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The top left is the pixel that it points at. X is the border, and the dots are the inside.
static const char sPointer[POINTER_HEIGHT][POINTER_WIDTH + 1] = {
	"X           ",
	"XX          ",
	"X.X         ",
	"X..X        ",
	"X...X       ",
	"X....X      ",
	"X.....X     ",
	"X......X    ",
	"X.......X   ",
	"X........X  ",
	"X.........X ",
	"X......XXXXX",
	"X...X..X    ",
	"X..X X..X   ",
	"X.X  X..X   ",
	"XX    X..X  ",
	"X     X..X  ",
	"       X..X ",
	"       XXX  "
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static GraphicsScreen gGraphics;
GraphicsScreen *Graphics = &gGraphics;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool CallVBE(uint uFunction, uint uBX, uint uCX, uint uBufferAddress)
{
	BIOSREGS Regs;
	memset(&Regs, 0, sizeof(Regs));
	Regs.eax = uFunction;
	Regs.ebx = uBX;
	Regs.ecx = uCX;
	Regs.es = BIOS_SEGMENT(uBufferAddress);
	CallBIOS(BIOS_INT_VIDEO, &Regs);
	return (Regs.eax & 0xFFFF) == VBE_SUCCESS;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Keeps one mode for each size, the one with the most colors.
void GraphicsScreen::AddMode(const VIDEOMODE *pMode)
{
	uint uIndex = 0;
	while(uIndex < this->uModeCount
		&& (this->Modes[uIndex].Size.uWidth != pMode->Size.uWidth || this->Modes[uIndex].Size.uHeight != pMode->Size.uHeight))
	{
		uIndex++;
	}

	if(uIndex == MAX_GRAPHICS_MODES || (uIndex < this->uModeCount && this->Modes[uIndex].Size.uBitsPerPixel >= pMode->Size.uBitsPerPixel))
	{
		return;
	}
	if(uIndex == this->uModeCount)
	{
		this->uModeCount++;
	}
	memcpy(&this->Modes[uIndex], pMode, sizeof(VIDEOMODE));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool IsValidColor(const VBECOLOR *pColor, uint uBitsPerPixel)
{
	return pColor->uBits >= 1 && pColor->uBits <= 8 && pColor->uPosition + pColor->uBits <= uBitsPerPixel;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The size that UEFI has set, and the usual sizes that fit in it. Each is a part of the same memory, in the middle of the screen.
//	Hyper-V can make the screen itself as large as each of them, and larger.
void GraphicsScreen::AddEfiModes(void)
{
	static const ushort uSizes[][2] = { { 640, 480 }, { 800, 600 }, { 1024, 768 }, { 1280, 720 }, { 1280, 800 }, { 1280, 1024 },
		{ 1366, 768 }, { 1440, 900 }, { 1600, 900 }, { 1600, 1200 }, { 1680, 1050 }, { 1920, 1080 }, { 1920, 1200 }, { 2560, 1440 } };
	const BOOTEFI *pEfi = Efi::Info();
	if(!Efi::ScreenMemory())
	{
		return;
	}

	VIDEOMODE Mode;
	memset(&Mode, 0, sizeof(Mode));
	Mode.Size.uBitsPerPixel = 32;
	Mode.Red = pEfi->Red;
	Mode.Green = pEfi->Green;
	Mode.Blue = pEfi->Blue;
	for(uint uSize = 0; uSize <= sizeof(uSizes) / sizeof(uSizes[0]); uSize++)
	{
		const bool bAll = (uSize == sizeof(uSizes) / sizeof(uSizes[0]));
		Mode.Size.uWidth = bAll ? pEfi->uScreenWidth : uSizes[uSize][0];
		Mode.Size.uHeight = bAll ? pEfi->uScreenHeight : uSizes[uSize][1];
		Mode.bSetSize = SyntheticVideo::HasSize(Mode.Size.uWidth, Mode.Size.uHeight);
		Mode.uBytesPerLine = Mode.bSetSize ? Mode.Size.uWidth * sizeof(uint) : pEfi->uScreenLine;
		if(Mode.bSetSize)
		{
			Mode.uMemoryAddress = pEfi->uScreen;
			this->AddMode(&Mode);
		}
		else if(Mode.Size.uWidth <= pEfi->uScreenWidth && Mode.Size.uHeight <= pEfi->uScreenHeight)
		{
			Mode.uMemoryAddress = pEfi->uScreen + (ui64)((pEfi->uScreenHeight - Mode.Size.uHeight) / 2) * pEfi->uScreenLine
				+ (pEfi->uScreenWidth - Mode.Size.uWidth) / 2 * sizeof(uint);
			this->AddMode(&Mode);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void GraphicsScreen::FindModes(void)
{
	if(this->bModesKnown)
	{
		return;
	}
	this->bModesKnown = true;
	if(Efi::Info())
	{
		this->AddEfiModes();
		return;
	}

	VBEINFO *pInfo = (VBEINFO *)PhysicalToPointer(BIOS_BUFFER_ADDRESS);
	memset(pInfo, 0, BIOS_BUFFER_SIZE);
	memcpy(pInfo->sSignature, "VBE2", 4); //Asks for the information of version 2.0 and newer.

	if(!CallVBE(0x4F00, 0, 0, BIOS_BUFFER_ADDRESS) || strncmp(pInfo->sSignature, "VESA", 4) != 0 || pInfo->uVersion < 0x0200)
	{
		return;
	}

	//Copy the list, the BIOS is allowed to reuse its memory in the next call.
	static ushort uNumbers[MAX_LISTED_MODES];
	const uint uList = BIOS_LINEAR(pInfo->uModesSegment, pInfo->uModesOffset);
	const ushort *pList = (const ushort *)PhysicalToPointer(uList);
	const ushort uVersion = pInfo->uVersion;
	uint uCount = 0;

	if(uList < MEMORY_PAGE_SIZE)
	{
		return; //Not a valid address, and it is not mapped.
	}
	while(uCount < MAX_LISTED_MODES && pList[uCount] != VBE_LIST_END)
	{
		uNumbers[uCount] = pList[uCount];
		uCount++;
	}

	for(uint uIndex = 0; uIndex < uCount; uIndex++)
	{
		VBEMODEINFO *pMode = (VBEMODEINFO *)PhysicalToPointer(MODE_INFO_ADDRESS);
		memset(pMode, 0, 256);

		if(!CallVBE(0x4F01, 0, uNumbers[uIndex], MODE_INFO_ADDRESS)
			|| (pMode->uAttributes & VBE_MODE_REQUIRED) != VBE_MODE_REQUIRED
			|| pMode->uMemoryModel != VBE_MODEL_DIRECT_COLOR
			|| pMode->uBitsPerPixel < 15 || pMode->uBitsPerPixel > 32
			|| !pMode->uMemoryAddress)
		{
			continue;
		}

		VIDEOMODE Mode;
		memset(&Mode, 0, sizeof(Mode));
		Mode.Size.uWidth = pMode->uWidth;
		Mode.Size.uHeight = pMode->uHeight;
		Mode.Size.uBitsPerPixel = pMode->uBitsPerPixel;
		Mode.uNumber = uNumbers[uIndex];
		Mode.uMemoryAddress = pMode->uMemoryAddress;
		Mode.uBytesPerLine = pMode->uBytesPerLine;
		Mode.Red = pMode->Red;
		Mode.Green = pMode->Green;
		Mode.Blue = pMode->Blue;

		if(uVersion >= 0x0300 && pMode->uLinearBytesPerLine && pMode->LinearRed.uBits)
		{
			Mode.uBytesPerLine = pMode->uLinearBytesPerLine;
			Mode.Red = pMode->LinearRed;
			Mode.Green = pMode->LinearGreen;
			Mode.Blue = pMode->LinearBlue;
		}

		if(Mode.Size.uWidth < 1 || Mode.Size.uHeight < 1
			|| Mode.uBytesPerLine < Mode.Size.uWidth * ((Mode.Size.uBitsPerPixel + 7) / 8)
			|| Mode.uBytesPerLine * Mode.Size.uHeight > DEVICE_MAX_BYTES
			|| !IsValidColor(&Mode.Red, Mode.Size.uBitsPerPixel)
			|| !IsValidColor(&Mode.Green, Mode.Size.uBitsPerPixel)
			|| !IsValidColor(&Mode.Blue, Mode.Size.uBitsPerPixel))
		{
			continue;
		}

		this->AddMode(&Mode);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool GraphicsScreen::GetMode(uint uIndex, GRAPHICSMODE *pOut)
{
	this->FindModes();
	if(uIndex >= this->uModeCount)
	{
		return false;
	}
	memcpy(pOut, &this->Modes[uIndex].Size, sizeof(GRAPHICSMODE));
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void GraphicsScreen::SetTextMode(void)
{
	Mouse->Stop();
	const uint uFlags = KLock_Acquire(&gInputLock);
	this->bPointerVisible = false;
	this->bPointerDrawn = false; //It disappears together with everything else.
	this->bDrawing = false; //A process can have crashed in Draw().
	KLock_Release(&gInputLock, uFlags);

	const BOOTEFI *pEfi = Efi::Info();
	if(pEfi && this->pCurrent && this->pCurrent->bSetSize)
	{
		(void)SyntheticVideo::SetSize(pEfi->uScreenWidth, pEfi->uScreenHeight, pEfi->uScreenLine);
	}
	this->pCurrent = NULL;
	if(TextScreen::IsUsed())
	{
		TextScreen::Clear();
	}
	else if(!Efi::Info())
	{
		BIOSREGS Regs;
		memset(&Regs, 0, sizeof(Regs));
		Regs.eax = Consoles::Get(0)->Text.GetTextMode(); //AH = 0, set the mode. Every console has the same.
		CallBIOS(BIOS_INT_VIDEO, &Regs);
	}
	RemoteScreen::SizeChanged(0, 0);
	Serial->Log("Text mode");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Gives the screen the size of the mode, or the one of UEFI if the mode is a part of that. False if it still has the size that it had.
bool GraphicsScreen::SetEfiSize(const VIDEOMODE *pMode)
{
	const BOOTEFI *pEfi = Efi::Info();
	if(!pMode->bSetSize)
	{
		return !this->pCurrent || !this->pCurrent->bSetSize
			|| SyntheticVideo::SetSize(pEfi->uScreenWidth, pEfi->uScreenHeight, pEfi->uScreenLine);
	}
	const uint uBytes = pMode->uBytesPerLine * pMode->Size.uHeight;
	byte *pMemory = (byte *)Paging_MapDevice(pMode->uMemoryAddress, uBytes);
	if(!pMemory || !SyntheticVideo::SetSize(pMode->Size.uWidth, pMode->Size.uHeight, pMode->uBytesPerLine))
	{
		return false;
	}
	memset(pMemory, 0, uBytes);
	SyntheticVideo::Changed(0, 0, pMode->Size.uWidth, pMode->Size.uHeight);
	return true;
}

bool GraphicsScreen::Start(uint uWidth, uint uHeight)
{
	this->FindModes();

	for(uint uIndex = 0; uIndex < this->uModeCount; uIndex++)
	{
		VIDEOMODE *pMode = &this->Modes[uIndex];
		if(pMode->Size.uWidth != uWidth || pMode->Size.uHeight != uHeight)
		{
			continue;
		}

		this->ShowPointer(false);

		if(Efi::Info())
		{
			//Its memory is always there, only a larger screen needs more of it.
			TextScreen::Clear();
			if(!this->SetEfiSize(pMode))
			{
				return false;
			}
			this->pCurrent = pMode;
			this->pVideoMemory = Efi::ScreenMemory() + (pMode->uMemoryAddress - Efi::Info()->uScreen);
			Mouse->Start(uWidth, uHeight);
			RemoteScreen::SizeChanged(uWidth, uHeight);
			Serial->Log("Graphics mode: %u x %u of the screen", uWidth, uHeight);
			return true;
		}

		byte *pMemory = (byte *)Paging_MapDevice(pMode->uMemoryAddress, pMode->uBytesPerLine * uHeight);
		if(!pMemory)
		{
			//The memory of the previous mode may no longer be mapped.
			if(this->pCurrent)
			{
				this->SetTextMode();
			}
			return false;
		}

		if(!CallVBE(0x4F02, pMode->uNumber | VBE_USE_LINEAR_MEMORY, 0, BIOS_BUFFER_ADDRESS))
		{
			this->SetTextMode(); //There is no way to know what state the failed call has left.
			return false;
		}

		this->pCurrent = pMode;
		this->pVideoMemory = pMemory;
		Mouse->Start(uWidth, uHeight);
		RemoteScreen::SizeChanged(uWidth, uHeight);
		Serial->Log("Graphics mode: %u x %u, %u bits per pixel", uWidth, uHeight, pMode->Size.uBitsPerPixel);
		return true;
	}

	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void GraphicsScreen::Stop(void)
{
	Consoles::StopGraphics(Consoles::Current());
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint GraphicsScreen::ScreenBytes(void)
{
	return this->pCurrent ? this->pCurrent->Size.uWidth * ((this->pCurrent->Size.uBitsPerPixel + 7) / 8) * this->pCurrent->Size.uHeight : 0;
}

//A mode can be a part of the screen of UEFI: then it does not start at the first pixel.
void GraphicsScreen::Changed(uint uX, uint uY, uint uWidth, uint uHeight)
{
	if(Efi::Info())
	{
		const uint uOffset = (uint)(this->pVideoMemory - Efi::ScreenMemory());
		const uint uLine = this->pCurrent->uBytesPerLine;
		SyntheticVideo::Changed(uX + uOffset % uLine / sizeof(uint), uY + uOffset / uLine, uWidth, uHeight);
	}
}

//The pointer must be hidden.
void GraphicsScreen::SaveScreen(byte *pOut)
{
	const uint uBytes = this->ScreenBytes() / this->pCurrent->Size.uHeight;
	for(uint uLine = 0; uLine < this->pCurrent->Size.uHeight; uLine++)
	{
		memcpy(pOut + uLine * uBytes, this->pVideoMemory + uLine * this->pCurrent->uBytesPerLine, uBytes);
	}
}

void GraphicsScreen::RestoreScreen(const byte *pIn)
{
	const uint uBytes = this->ScreenBytes() / this->pCurrent->Size.uHeight;
	for(uint uLine = 0; uLine < this->pCurrent->Size.uHeight; uLine++)
	{
		memcpy(this->pVideoMemory + uLine * this->pCurrent->uBytesPerLine, pIn + uLine * uBytes, uBytes);
	}
	this->Changed(0, 0, this->pCurrent->Size.uWidth, this->pCurrent->Size.uHeight);
	RemoteScreen::Restored();
}

void GraphicsScreen::ReadPixels(uint *pOut)
{
	const uint uPixelBytes = (this->pCurrent->Size.uBitsPerPixel + 7) / 8;
	for(uint uLine = 0; uLine < this->pCurrent->Size.uHeight; uLine++)
	{
		const byte *pIn = this->pVideoMemory + uLine * this->pCurrent->uBytesPerLine;
		for(uint uPixel = 0; uPixel < this->pCurrent->Size.uWidth; uPixel++)
		{
			uint uValue = 0;
			memcpy(&uValue, pIn, uPixelBytes);
			pIn += uPixelBytes;
			*pOut++ = this->GetColor(uValue);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool GraphicsScreen::GetCurrentMode(GRAPHICSMODE *pOut)
{
	if(!this->pCurrent)
	{
		return false;
	}
	memcpy(pOut, &this->pCurrent->Size, sizeof(GRAPHICSMODE));
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool GraphicsScreen::IsValid(const GRAPHICSIMAGE *pImage)
{
	return this->pCurrent
		&& pImage->uWidth > 0 && pImage->uWidth <= this->pCurrent->Size.uWidth
		&& pImage->uHeight > 0 && pImage->uHeight <= this->pCurrent->Size.uHeight
		&& pImage->uX <= this->pCurrent->Size.uWidth - pImage->uWidth
		&& pImage->uY <= this->pCurrent->Size.uHeight - pImage->uHeight;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Takes the highest bits of a color, and puts them where the card wants them.
static inline uint ConvertColor(uint uColor, const VBECOLOR *pColor)
{
	return ((uColor & 0xFF) >> (8 - pColor->uBits)) << pColor->uPosition;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint GraphicsScreen::GetPixelValue(uint uColor)
{
	return ConvertColor(uColor >> 16, &this->pCurrent->Red)
		| ConvertColor(uColor >> 8, &this->pCurrent->Green)
		| ConvertColor(uColor, &this->pCurrent->Blue);
}

//The other way around. The bits that the card does not have are those at the top again, so that white stays white.
static inline uint ColorPart(uint uValue, const VBECOLOR *pColor)
{
	uint uPart = ((uValue >> pColor->uPosition) << (8 - pColor->uBits)) & 0xFF;
	for(uint uBits = pColor->uBits; uBits < 8; uBits *= 2)
	{
		uPart |= uPart >> uBits;
	}
	return uPart;
}

uint GraphicsScreen::GetColor(uint uValue)
{
	return (ColorPart(uValue, &this->pCurrent->Red) << 16) | (ColorPart(uValue, &this->pCurrent->Green) << 8)
		| ColorPart(uValue, &this->pCurrent->Blue);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void GraphicsScreen::ErasePointer(void)
{
	if(!this->bPointerDrawn)
	{
		return;
	}
	this->bPointerDrawn = false;

	const uint uPixelBytes = (this->pCurrent->Size.uBitsPerPixel + 7) / 8;
	for(uint uLine = 0; uLine < this->uDrawnHeight; uLine++)
	{
		byte *pOut = this->pVideoMemory + ((this->uDrawnY + uLine) * this->pCurrent->uBytesPerLine) + (this->uDrawnX * uPixelBytes);
		memcpy(pOut, this->uSavedPixels + (uLine * POINTER_WIDTH * uPixelBytes), this->uDrawnWidth * uPixelBytes);
	}
	this->Changed(this->uDrawnX, this->uDrawnY, this->uDrawnWidth, this->uDrawnHeight);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void GraphicsScreen::DrawPointer(void)
{
	const uint uPixelBytes = (this->pCurrent->Size.uBitsPerPixel + 7) / 8;
	const uint uBorder = this->GetPixelValue(0x00000000);
	const uint uInside = this->GetPixelValue(0x00FFFFFF);

	this->uDrawnX = this->iPointerX;
	this->uDrawnY = this->iPointerY;
	this->uDrawnWidth = this->pCurrent->Size.uWidth - this->uDrawnX;
	this->uDrawnHeight = this->pCurrent->Size.uHeight - this->uDrawnY;
	if(this->uDrawnWidth > POINTER_WIDTH)
	{
		this->uDrawnWidth = POINTER_WIDTH;
	}
	if(this->uDrawnHeight > POINTER_HEIGHT)
	{
		this->uDrawnHeight = POINTER_HEIGHT;
	}

	for(uint uLine = 0; uLine < this->uDrawnHeight; uLine++)
	{
		byte *pOut = this->pVideoMemory + ((this->uDrawnY + uLine) * this->pCurrent->uBytesPerLine) + (this->uDrawnX * uPixelBytes);
		memcpy(this->uSavedPixels + (uLine * POINTER_WIDTH * uPixelBytes), pOut, this->uDrawnWidth * uPixelBytes);

		for(uint uPixel = 0; uPixel < this->uDrawnWidth; uPixel++)
		{
			const char cPixel = sPointer[uLine][uPixel];
			if(cPixel != ' ')
			{
				memcpy(pOut + (uPixel * uPixelBytes), (cPixel == 'X') ? &uBorder : &uInside, uPixelBytes);
			}
		}
	}
	this->bPointerDrawn = true;
	this->Changed(this->uDrawnX, this->uDrawnY, this->uDrawnWidth, this->uDrawnHeight);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void GraphicsScreen::MovePointer(int iX, int iY)
{
	this->iPointerX = iX;
	this->iPointerY = iY;

	if(this->bPointerVisible && !this->bDrawing)
	{
		this->ErasePointer();
		this->DrawPointer();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void GraphicsScreen::ShowPointer(bool bShow)
{
	if(!this->pCurrent || bShow == this->bPointerVisible)
	{
		return;
	}

	const uint uFlags = KLock_Acquire(&gInputLock);
	this->bPointerVisible = bShow;
	if(bShow)
	{
		this->DrawPointer();
	}
	else{
		this->ErasePointer();
	}
	KLock_Release(&gInputLock, uFlags);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool GraphicsScreen::IsUnderPointer(const GRAPHICSIMAGE *pImage)
{
	return this->bPointerDrawn
		&& pImage->uX < this->uDrawnX + this->uDrawnWidth && this->uDrawnX < pImage->uX + pImage->uWidth
		&& pImage->uY < this->uDrawnY + this->uDrawnHeight && this->uDrawnY < pImage->uY + pImage->uHeight;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void GraphicsScreen::Draw(const GRAPHICSIMAGE *pImage)
{
	//The pointer stays where it is until this is done, so that it does not save or overwrite half finished pixels.
	uint uFlags = KLock_Acquire(&gInputLock);
	this->bDrawing = true;
	if(this->IsUnderPointer(pImage))
	{
		this->ErasePointer();
	}
	KLock_Release(&gInputLock, uFlags);

	const uint uPixelBytes = (this->pCurrent->Size.uBitsPerPixel + 7) / 8;
	const bool bSameFormat = uPixelBytes == 4
		&& this->pCurrent->Red.uBits == 8 && this->pCurrent->Red.uPosition == 16
		&& this->pCurrent->Green.uBits == 8 && this->pCurrent->Green.uPosition == 8
		&& this->pCurrent->Blue.uBits == 8 && this->pCurrent->Blue.uPosition == 0;

	for(uint uLine = pImage->uY; uLine < pImage->uY + pImage->uHeight; uLine++)
	{
		const uint *pIn = pImage->pPixels + (uLine * this->pCurrent->Size.uWidth) + pImage->uX;
		byte *pOut = this->pVideoMemory + (uLine * this->pCurrent->uBytesPerLine) + (pImage->uX * uPixelBytes);

		if(bSameFormat)
		{
			memcpy(pOut, pIn, pImage->uWidth * sizeof(uint));
			continue;
		}

		for(uint uPixel = 0; uPixel < pImage->uWidth; uPixel++)
		{
			uint uValue = this->GetPixelValue(*pIn++);

			for(uint uByte = 0; uByte < uPixelBytes; uByte++)
			{
				*pOut++ = (byte)uValue;
				uValue >>= 8;
			}
		}
	}

	this->Changed(pImage->uX, pImage->uY, pImage->uWidth, pImage->uHeight);
	RemoteScreen::Drawn(pImage);

	uFlags = KLock_Acquire(&gInputLock);
	this->bDrawing = false;
	if(this->bPointerVisible && (!this->bPointerDrawn
		|| this->uDrawnX != (uint)this->iPointerX || this->uDrawnY != (uint)this->iPointerY))
	{
		this->MovePointer(this->iPointerX, this->iPointerY);
	}
	KLock_Release(&gInputLock, uFlags);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool GraphicsScreen::GetFont(void *pOut)
{
	if(Efi::Info())
	{
		memcpy(pOut, TextScreen::Font(), GRAPHICS_FONT_BYTES);
		return true;
	}

	BIOSREGS Regs;
	memset(&Regs, 0, sizeof(Regs));
	Regs.eax = 0x1130;	//Get information about a font,
	Regs.ebx = 0x0600;	//	the one of 8 x 16 pixels.
	CallBIOS(BIOS_INT_VIDEO, &Regs);

	const uint uAddress = BIOS_LINEAR(Regs.es, Regs.ebp & 0xFFFF);
	if(uAddress < MEMORY_PAGE_SIZE || uAddress > 0x100000u - GRAPHICS_FONT_BYTES)
	{
		return false;
	}
	memcpy(pOut, PhysicalToPointer(uAddress), GRAPHICS_FONT_BYTES);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
