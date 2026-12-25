////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CONSOLE_CPP_
#define _CONSOLE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    A text screen, see Console.h. Writes text to video memory or to its copy, and handles colors, scrolling and the cursor.

    All text also goes to the log on the serial port.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/sprintf.H"

#include "Console.h"
#include "Consoles.h"
#include "SerialPort.h"
#include "TextScreen.h"

#include "../Core/BSOD.h"
#include "../Core/Efi.h"
#include "../Core/MemoryManager.h"
#include "../Core/Ports.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TextConsole::Log(uchar c)
{
	Serial->WriteConsole(this->uIndex, (const char *)&c, 1);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TextConsole::DrawHRule(void)
{
	MutexGuard Guard(&this->Lock);
	for(ushort uPos = 0; uPos < this->uWidth; uPos++)
	{
		this->PutCh((unsigned char)196, false);
	}
	Serial->EndLine();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Scrolls the screen
*/
void TextConsole::Scroll(void)
{
    unsigned blank, temp;

    /* A blank is defined as a space... we need to give it
    *  backcolor too */
    blank = 0x20 | (this->uAttributes << 8);

    /* Row uHeight is the end, this means we need to Scroll up */
    if(this->iY >= this->uHeight)
    {
        /* Move the current text chunk that makes up the screen
        *  back in the buffer by a line */
        temp = this->iY - this->uHeight + 1;
        this->uScrollCount += temp;
        if(this->pHistory)
        {
            for(unsigned uLine = 0; uLine < temp && uLine < this->uHeight; uLine++)
            {
                memcpy(this->pHistory + (this->uScrolled % CONSOLE_HISTORY_LINES) * this->uWidth,
                    this->pText + uLine * this->uWidth, this->uWidth * 2);
                this->uScrolled++;
            }
            if(this->uScrolled - this->uFirstLine > CONSOLE_HISTORY_LINES)
            {
                this->uFirstLine = this->uScrolled - CONSOLE_HISTORY_LINES;
            }
        }
        memcpy(this->pText,
            this->pText + temp * this->uWidth,
            (this->uHeight - temp) * this->uWidth * 2);

        /* Finally, we set the chunk of memory that occupies
        *  the last line of text to our 'blank' character */
        memsetw(this->pText + (this->uHeight - temp)
            * this->uWidth, blank, this->uWidth);

        this->iY = this->uHeight - 1;
    }
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TextConsole::GetXY(CONSOLEXY *xy)
{
    MutexGuard Guard(&this->Lock);
    xy->iX = this->iX;
    xy->iY = this->iY;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TextConsole::GetXY(ushort *uX, ushort *uY)
{
    *uX = this->iX;
    *uY = this->iY;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TextConsole::GotoXY(CONSOLEXY xy)
{
    GotoXY(xy.iX, xy.iY);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TextConsole::GotoXY(ushort uX, ushort uY)
{
    MutexGuard Guard(&this->Lock);
    if(uY != this->iY)
    {
        Serial->EndLine();
    }

    //The next character is written there, so it must be on the screen.
    this->iX = (uX < this->uWidth) ? uX : this->uWidth - 1;
    this->iY = (uY < this->uHeight) ? uY : this->uHeight - 1;
    this->UpdateCursor();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Updates the hardware cursor: the little blinking line
        on the screen under the last character pressed. The lock must be held.
*/
void TextConsole::UpdateCursor(void)
{
    unsigned temp;

    this->Changed(); //Everything that writes text ends here.
    if(!this->bAttached)
    {
        return; //Another console, or graphics mode, uses these registers.
    }
    if(Efi::Info())
    {
        this->ScreenChanged();
        return;
    }

    /* The equation for finding the index in a linear
    *  chunk of memory can be represented by:
    *  Index = [(y * width) + x] */
    temp = this->iY * this->uWidth + this->iX;

    /* This sends a command to indicies 14 and 15 in the
    *  CRT Control Register of the VGA controller. These
    *  are the high and low bytes of the index that display
    *  where the hardware cursor is to be 'blinking'. To
    *  learn more, you should look up some VGA specific
    *  programming documents. A great start to graphics:
    *  http://www.brackeen.com/home/vga */
    outportb(0x3D4, 14);
    outportb(0x3D5, temp >> 8);
    outportb(0x3D4, 15);
    outportb(0x3D5, temp);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//What a screen without text mode has to display.
void TextConsole::GetPicture(TEXTPICTURE *pOut)
{
	pOut->pText = this->pText;
	pOut->uCursor = this->iY * this->uWidth + this->iX;
	pOut->uCursorTop = this->uCursorTop;
	pOut->uCursorBottom = this->uCursorBottom;
}

//The lock must be held.
void TextConsole::ScreenChanged(void)
{
	if(TextScreen::IsUsed() && this->bAttached && !this->bHoldDrawing)
	{
		TEXTPICTURE Picture;
		this->GetPicture(&Picture);
		TextScreen::Changed(&Picture);
	}
}

//Without the lock: what changes meanwhile is drawn the next time.
void TextConsole::DrawScreen(void)
{
	if(TextScreen::IsUsed() && this->bAttached)
	{
		TEXTPICTURE Picture;
		this->GetPicture(&Picture);
		TextScreen::Draw(&Picture);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Clears the screen
*/
void TextConsole::Clear(void)
{
    MutexGuard Guard(&this->Lock);
    //Again, we need the 'short' that will be used to represent a space with color.
    ushort uBlank = 0x20 | (this->uAttributes << 8);

    //Sets the entire screen to spaces in our current color.
    for(ushort uPos = 0; uPos < this->uHeight; uPos++)
	{
        memsetw(this->pText + uPos * this->uWidth, uBlank, this->uWidth);
	}

    Serial->EndLine();
    this->uFirstLine = this->uScrolled; //Also what scrolled off.

    //Update our virtual cursor, and then move the hardware cursor.
    this->iX = 0;
    this->iY = 0;
    this->UpdateCursor();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Moves the cursor one forward. The log gets the character again, which moves the cursor of its reader.
*/
void TextConsole::MoveCursorForward(void)
{
    MutexGuard Guard(&this->Lock);
    this->Log((uchar)this->pText[this->iY * this->uWidth + this->iX]);

    this->iX++;

    //If the cursor has reached the edge of the screen's width, we insert a new line in there
    if(this->iX >= this->uWidth)
    {
        this->iX = 0;
        this->iY++;
    }

    this->Scroll();
    this->UpdateCursor();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Moves the cursor one back.
*/
void TextConsole::MoveCursorBack(void)
{
    MutexGuard Guard(&this->Lock);
    if(this->iX == 0 && this->iY == 0)
    {
        return;
    }

    this->Log('\b');
    this->iX--;

    if(this->iX < 0)
    {
        this->iX = this->uWidth - 1;
        this->iY--;
    }

    this->Scroll();
    this->UpdateCursor();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Draws a single character on the screen and moves the cursor.
*/
void TextConsole::PutCh(uchar c, bool bScroll)
{
    MutexGuard Guard(&this->Lock);
    this->Log(c);
    this->Draw(c, bScroll);
}

//The same without the log. The lock must be held.
void TextConsole::Draw(uchar c, bool bScroll)
{
    ushort *where;
    unsigned att = this->uAttributes << 8;

    /* Handle a backspace, by moving the cursor back one space */
    if(c == '\b')
    {
        if(this->iX != 0) this->iX--;
    }
    /* Handles a tab by incrementing the cursor's x, but only
    *  to a point that will make it divisible by 4 */
    else if(c == '\t')
    {
        this->iX = (this->iX + 4) & ~(4 - 1);
    }
    /* Handles a 'Carriage Return', which simply brings the
    *  cursor back to the margin */
    else if(c == '\r')
    {
        this->iX = 0;
    }
    /* We handle our newlines the way DOS and the BIOS do: we
    *  treat it as if a 'CR' was also there, so we bring the
    *  cursor to the margin and we increment the 'y' value */
    else if(c == '\n')
    {
        this->iX = 0;
        this->iY++;
    }
    /* Any character greater than and including a space, is a
    *  printable character. The equation for finding the index
    *  in a linear chunk of memory can be represented by:
    *  Index = [(y * width) + x] */
    else if(c >= ' ')
    {
        where = this->pText + (this->iY * this->uWidth + this->iX);
        *where = c | att;	/* Character AND attributes: color */
        this->iX++;
    }

    /* If the cursor has reached the edge of the screen's width, we
    *  insert a new line in there */
    if(this->iX >= this->uWidth)
    {
        this->iX = 0;
        this->iY++;
    }

    if(bScroll)
	{
		this->Scroll(); //Scroll the screen if needed, and finally move the cursor
	}

    this->UpdateCursor();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TextConsole::PutS(const char *sText)
{
    MutexGuard Guard(&this->Lock);
    while(*sText)
    {
        //In parts: the log has a spin lock, so it can not read the memory of a process.
        char sPart[256];
        uint uLength = 0;
        while(uLength < sizeof(sPart) && *sText)
        {
            sPart[uLength++] = *sText++;
        }
        Serial->WriteConsole(this->uIndex, sPart, uLength);
        this->bHoldDrawing = true;
        for(uint uChar = 0; uChar < uLength; uChar++)
        {
            this->Draw(sPart[uChar], true);
        }
        this->bHoldDrawing = false;
        this->ScreenChanged();
    }
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TextConsole::SetAttributes(ushort uAttributes)
{
    this->uAttributes = uAttributes;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Sets the forecolor and backcolor that we will use
*/
void TextConsole::SetColor(uchar uForeColor, uchar uBackColor)
{
    /* Top 4 bits are the background, bottom 4 bits are the foreground color */
    this->uAttributes = (uBackColor << 4) | (uForeColor & 0x0F);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool TextConsole::ReadPage(void *pOut, uint uBytes)
{
	if(uBytes != this->uPageBytes)
	{
		return false;
	}
	MutexGuard Guard(&this->Lock);
	memcpy(pOut, this->pText, uBytes);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool TextConsole::WritePage(const void *pIn, uint uBytes)
{
	if(uBytes != this->uPageBytes)
	{
		return false;
	}
	MutexGuard Guard(&this->Lock);
	memcpy(this->pText, pIn, uBytes);
	this->Changed();
	this->ScreenChanged();
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TextConsole::GetInfo(SYSSCREENINFO *pOut)
{
	MutexGuard Guard(&this->Lock);
	pOut->uWidth = this->uWidth;
	pOut->uHeight = this->uHeight;
	pOut->uX = this->iX;
	pOut->uY = this->iY;
	pOut->uAttrib = this->uAttributes;
	pOut->uPageBytes = this->uPageBytes;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TextConsole::StartHosting(struct _tag_Virtual_Console *pConsole)
{
	MutexGuard Guard(&this->Lock);
	this->pHistory = (ushort *)malloc(CONSOLE_HISTORY_LINES * this->uWidth * sizeof(ushort));
	this->pHosted = pConsole;
}

void TextConsole::EndHosting(void)
{
	MutexGuard Guard(&this->Lock);
	this->pHosted = NULL;
	if(this->pHistory)
	{
		free(this->pHistory);
		this->pHistory = NULL;
	}
	this->uFirstLine = this->uScrolled;
}

void TextConsole::GetHostInfo(SYSCONSOLEINFO *pOut)
{
	MutexGuard Guard(&this->Lock);
	pOut->uWidth = this->uWidth;
	pOut->uHeight = this->uHeight;
	pOut->uX = this->iX;
	pOut->uY = this->iY;
	pOut->uFirstLine = this->uFirstLine;
	pOut->uTopLine = this->uScrolled;
	pOut->bCursor = this->uCursorTop < 32;
	this->bChangeTold = false;
}

bool TextConsole::ReadLines(uint uLine, uint uCount, ushort *pOut)
{
	MutexGuard Guard(&this->Lock);
	if(uLine < this->uFirstLine || uCount > (uint)(CONSOLE_HISTORY_LINES + this->uHeight)
		|| uLine > this->uScrolled + this->uHeight || uCount > this->uScrolled + this->uHeight - uLine)
	{
		return false;
	}
	for(; uCount > 0; uCount--, uLine++, pOut += this->uWidth)
	{
		const ushort *pLine = (uLine < this->uScrolled) ? this->pHistory + (uLine % CONSOLE_HISTORY_LINES) * this->uWidth
			: this->pText + (uLine - this->uScrolled) * this->uWidth;
		memcpy(pOut, pLine, this->uWidth * sizeof(ushort));
	}
	return true;
}

void TextConsole::Changed(void)
{
	MutexGuard Guard(&this->Lock);
	if(this->pHosted && !this->bChangeTold)
	{
		this->bChangeTold = true;
		Consoles::TellHost(this->pHosted);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TextConsole::Detach(void)
{
	MutexGuard Guard(&this->Lock);
	if(this->bAttached)
	{
		if(this->pText != this->Buffer)
		{
			memcpy(this->Buffer, this->pText, this->uPageBytes);
			this->pText = this->Buffer;
		}
		this->bAttached = false;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TextConsole::Attach(void)
{
	MutexGuard Guard(&this->Lock);
	if(this->uScreenWidth)
	{
		return;
	}
	if(!this->bAttached)
	{
		if(!Efi::Info())
		{
			this->pText = (ushort *)VGA_COLOR_TEXT;
			memcpy(this->pText, this->Buffer, this->uPageBytes);
		}
		this->bAttached = true;
	}
	this->UpdateCursor();
	this->SetCursorSize(this->uCursorTop, this->uCursorBottom);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TextConsole::SetCursorSize(ushort uTop, ushort uBottom)
{
	MutexGuard Guard(&this->Lock);
	this->uCursorTop = uTop;
	this->uCursorBottom = uBottom;
	this->Changed();
	if(!this->bAttached)
	{
		return; //Another console, or graphics mode, uses these registers.
	}
	if(Efi::Info())
	{
		this->ScreenChanged();
		return;
	}

	outportb(this->uCRTCAddress, 10);
	outportb(this->uCRTCAddress + 1, uTop);
	outportb(this->uCRTCAddress, 11);
	outportb(this->uCRTCAddress + 1, uBottom);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TextConsole::ShowCursor(void)
{
    this->SetCursorSize(14, 14);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TextConsole::HideCursor(void)
{
    this->SetCursorSize(32, 0);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Finds out what the BIOS has set up, then clears the screen. With UEFI, TextScreen draws the text. Without a screen it only goes to the log.
*/
bool TextConsole::Initialize(uint uIndex)
{
    memset(this, 0, sizeof(*this));
	this->uIndex = uIndex;
	this->bAttached = true;

	if(Efi::Info())
	{
		const bool bScreen = TextScreen::Initialize();
		this->pText = this->Buffer;
		this->uWidth = bScreen ? TextScreen::Width() : 80;
		this->uHeight = bScreen ? TextScreen::Height() : 25;
		this->uAttributes = 0x0F;
		this->uPageBytes = this->uWidth * this->uHeight * sizeof(ushort);
	}
	else if((inportb(VGA_MISC_READ) & 0x01) != 0)
	{
		this->pText = (ushort *)VGA_COLOR_TEXT;
		this->uCRTCAddress = 0x3d4;

		this->uWidth = *(ushort *)0x44A;
		this->uHeight = *(unsigned char *)0x484 + 1;
		this->uTextMode = *(unsigned char *)0x449 & 0x7F;
	    this->uAttributes = 0x0F;

		this->uPageBytes = (this->uWidth * this->uHeight) * 2;
		if(this->uPageBytes > sizeof(this->Buffer))
		{
			this->uHeight = TEXT_MAX_CELLS / this->uWidth;
			this->uPageBytes = (this->uWidth * this->uHeight) * 2;
			this->Clear();
			BSOD("The text mode is too large");
		}
	}
	else { //Unsupported.
		this->pText = (ushort *)0xB0000; //Monochrome Video Address.
		this->uWidth = *(ushort *)0x44A;
		this->uHeight = *(unsigned char *)0x484 + 1;
		this->Clear();
		BSOD("Unsupported video card");
	}

    this->Clear();
    this->HideCursor();

	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TextConsole::InitializeLike(uint uIndex, const TextConsole *pFirst)
{
	memset(this, 0, sizeof(*this));
	this->uIndex = uIndex;
	this->pText = this->Buffer;
	this->uCRTCAddress = pFirst->uCRTCAddress;
	this->uWidth = pFirst->uWidth;
	this->uHeight = pFirst->uHeight;
	this->uTextMode = pFirst->uTextMode;
	this->uAttributes = 0x0F;
	this->uPageBytes = pFirst->uPageBytes;
	this->uCursorTop = 32; //Hidden.
	this->Clear();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool TextConsole::SetSize(uint uWidth, uint uHeight)
{
	MutexGuard Guard(&this->Lock);
	if(this->bAttached || this->pHistory || uWidth == 0 || uHeight == 0 || uWidth > TEXT_MAX_CELLS
		|| uHeight > TEXT_MAX_CELLS / uWidth)
	{
		return false;
	}
	if(!this->uScreenWidth)
	{
		this->uScreenWidth = this->uWidth;
		this->uScreenHeight = this->uHeight;
	}
	this->uWidth = uWidth;
	this->uHeight = uHeight;
	this->uPageBytes = uWidth * uHeight * sizeof(ushort);
	this->Clear();
	return true;
}

void TextConsole::UseScreenSize(void)
{
	MutexGuard Guard(&this->Lock);
	if(this->uScreenWidth)
	{
		this->uWidth = this->uScreenWidth;
		this->uHeight = this->uScreenHeight;
		this->uPageBytes = this->uWidth * this->uHeight * sizeof(ushort);
		this->uScreenWidth = 0;
		this->Clear();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void WriteToConsole(const char *sText, void *pContext)
{
	((TextConsole *)pContext)->PutS(sText);
}

//Declared in "Common/sprintf.H", the application API has its own.
void printf(const char *fmt, ...)
{
	va_list args;
	va_start(args, fmt);
	(void)FormatText(WriteToConsole, Console, fmt, args);
	va_end(args);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
