////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DIALOGS_CPP_
#define _DIALOGS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Messages, questions, typing a text, menus and progress, for applications in graphics mode. See Dialogs.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../Application/API.h"

#include "Dialogs.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define DIALOG_WIDTH		480
#define DIALOG_TITLE		22
#define DIALOG_MARGIN		12
#define DIALOG_BUTTON_W		90
#define DIALOG_BUTTON_H		24
#define MENU_ROW			20
#define MAX_TEXT_LINES		24

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
	Splits text into lines of at most iMaxChars, at spaces where possible, and at '\n'. Each line starts at a position in
		sText and has a length. Returns the number of lines.
*/
static int WrapText(const char *sText, int iMaxChars, int *pStarts, int *pLengths, int iMaxLines)
{
	int iLines = 0;
	int iPos = 0;
	const int iLength = strlen(sText);

	while(iPos < iLength && iLines < iMaxLines)
	{
		int iEnd = iPos;
		int iBreak = -1;
		while(iEnd < iLength && sText[iEnd] != '\n' && iEnd - iPos < iMaxChars)
		{
			if(sText[iEnd] == ' ')
			{
				iBreak = iEnd;
			}
			iEnd++;
		}
		if(iEnd < iLength && sText[iEnd] != '\n' && iBreak > iPos)
		{
			iEnd = iBreak; //Break at the last space.
		}

		pStarts[iLines] = iPos;
		pLengths[iLines] = iEnd - iPos;
		iLines++;

		iPos = iEnd;
		if(iPos < iLength && (sText[iPos] == ' ' || sText[iPos] == '\n'))
		{
			iPos++;
		}
	}
	return iLines;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Dialogs::Initialize(Canvas *pScreen)
{
	this->pScreen = pScreen;
	this->bCancel = false;
	memset(&this->LastEvent, 0, sizeof(this->LastEvent));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Dialogs::DrawButton(int iX, int iY, int iWidth, int iHeight, const char *sText, bool bEnabled, bool bDefault)
{
	this->pScreen->FillRect(iX, iY, iWidth, iHeight, bDefault ? COLOR_SELECT_DIM : COLOR_CONTENT);
	this->pScreen->DrawRect(iX, iY, iWidth, iHeight, bDefault ? COLOR_SELECT : COLOR_BORDER);
	this->pScreen->DrawText(iX + (iWidth - (int)strlen(sText) * GRAPHICS_FONT_WIDTH) / 2, iY + (iHeight - GRAPHICS_FONT_HEIGHT) / 2,
		sText, bEnabled ? COLOR_TEXT : COLOR_GRAY_TEXT, 1);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Dialogs::DrawDialog(int iX, int iY, int iWidth, int iHeight, const char *sTitle)
{
	this->pScreen->FillRect(iX + 4, iY + 4, iWidth, iHeight, COLOR_GRAY_TEXT); //Shadow.
	this->pScreen->FillRect(iX, iY, iWidth, iHeight, COLOR_FACE);
	this->pScreen->DrawRect(iX, iY, iWidth, iHeight, COLOR_TITLE);
	this->pScreen->FillRect(iX, iY, iWidth, DIALOG_TITLE, COLOR_TITLE);
	this->pScreen->DrawTextFit(iX + 8, iY + (DIALOG_TITLE - GRAPHICS_FONT_HEIGHT) / 2, sTitle, COLOR_TITLE_TEXT, iWidth - 16);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Displays a question with buttons. Returns the index of the button, or -1 for Esc.
int Dialogs::Ask(const char *sTitle, const char *sText, const char **sButtons, int iButtons)
{
	int pStarts[MAX_TEXT_LINES];
	int pLengths[MAX_TEXT_LINES];
	const int iMaxChars = (DIALOG_WIDTH - 2 * DIALOG_MARGIN) / GRAPHICS_FONT_WIDTH;
	const int iLines = WrapText(sText, iMaxChars, pStarts, pLengths, MAX_TEXT_LINES);

	const int iHeight = DIALOG_TITLE + DIALOG_MARGIN + iLines * UI_ROW_HEIGHT + DIALOG_MARGIN + DIALOG_BUTTON_H + DIALOG_MARGIN;
	const int iX = (this->pScreen->Width() - DIALOG_WIDTH) / 2;
	const int iY = (this->pScreen->Height() - iHeight) / 2;
	const int iButtonY = iY + iHeight - DIALOG_MARGIN - DIALOG_BUTTON_H;
	const int iFirstButtonX = iX + DIALOG_WIDTH - DIALOG_MARGIN - iButtons * (DIALOG_BUTTON_W + 8) + 8;
	int iChoice = 0;

	while(true)
	{
		this->DrawDialog(iX, iY, DIALOG_WIDTH, iHeight, sTitle);
		for(int iLine = 0; iLine < iLines; iLine++)
		{
			char sLine[128];
			const int iLength = (pLengths[iLine] < (int)sizeof(sLine) - 1) ? pLengths[iLine] : (int)sizeof(sLine) - 1;
			memcpy(sLine, sText + pStarts[iLine], iLength);
			sLine[iLength] = '\0';
			this->pScreen->DrawText(iX + DIALOG_MARGIN, iY + DIALOG_TITLE + DIALOG_MARGIN + iLine * UI_ROW_HEIGHT, sLine, COLOR_TEXT, 1);
		}
		for(int iButton = 0; iButton < iButtons; iButton++)
		{
			this->DrawButton(iFirstButtonX + iButton * (DIALOG_BUTTON_W + 8), iButtonY, DIALOG_BUTTON_W, DIALOG_BUTTON_H,
				sButtons[iButton], true, iButton == iChoice);
		}
		this->pScreen->Show(iX, iY, DIALOG_WIDTH + 4, iHeight + 4);

		WaitForInput();
		if(Keyboard::KillCommand())
		{
			Keyboard::KillCommand(false);
			return -1;
		}

		KEYPRESS Key;
		while(Keyboard::TryGetKey(&Key))
		{
			switch(Key.uKey)
			{
				case KEY_ESCAPE:
					return -1;
				case KEY_RETURN:
				case KEY_SPACE:
					return iChoice;
				case KEY_ARROWLEFT:
					iChoice = (iChoice + iButtons - 1) % iButtons;
					break;
				case KEY_ARROWRIGHT:
				case KEY_TAB:
					iChoice = (iChoice + 1) % iButtons;
					break;
				default:
					//The first letter of a button chooses it, like Y for Yes.
					for(int iButton = 0; iButton < iButtons; iButton++)
					{
						if(Key.cCharacter && ToUpper(Key.cCharacter) == ToUpper(sButtons[iButton][0]))
						{
							return iButton;
						}
					}
					break;
			}
		}

		MOUSEEVENT Event;
		while(Mouse::TryGetEvent(&Event))
		{
			if((Event.uChanged & MOUSEBUTTON_LEFT) && (Event.uButtons & MOUSEBUTTON_LEFT)
				&& Event.iY >= iButtonY && Event.iY < iButtonY + DIALOG_BUTTON_H)
			{
				for(int iButton = 0; iButton < iButtons; iButton++)
				{
					const int iButtonX = iFirstButtonX + iButton * (DIALOG_BUTTON_W + 8);
					if(Event.iX >= iButtonX && Event.iX < iButtonX + DIALOG_BUTTON_W)
					{
						return iButton;
					}
				}
			}
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Dialogs::Message(const char *sTitle, const char *sText)
{
	static const char *sButtons[] = { "OK" };
	this->Ask(sTitle, sText, sButtons, 1);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Dialogs::Confirm(const char *sTitle, const char *sText)
{
	static const char *sButtons[] = { "Yes", "No" };
	return this->Ask(sTitle, sText, sButtons, 2) == 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
	Lets the user type a name. All of the text starts selected, so that typing replaces it. Returns false if the user
		cancelled, or left it empty.
*/
bool Dialogs::InputText(const char *sTitle, const char *sPrompt, char *sInOut, int iMaxSize, bool bExact)
{
	static const char *sButtons[] = { "OK", "Cancel" };

	char sText[UI_MAX_TEXT];
	strncpy(sText, sInOut, sizeof(sText) - 1);
	sText[sizeof(sText) - 1] = '\0';
	const int iMaxLength = ((iMaxSize < (int)sizeof(sText)) ? iMaxSize : (int)sizeof(sText)) - 1;
	int iLength = strlen(sText);
	int iPos = iLength;
	bool bSelectAll = true;

	const int iBoxHeight = 22;
	const int iHeight = DIALOG_TITLE + DIALOG_MARGIN + UI_ROW_HEIGHT + 4 + iBoxHeight + DIALOG_MARGIN + DIALOG_BUTTON_H + DIALOG_MARGIN;
	const int iX = (this->pScreen->Width() - DIALOG_WIDTH) / 2;
	const int iY = (this->pScreen->Height() - iHeight) / 2;
	const int iBoxX = iX + DIALOG_MARGIN;
	const int iBoxY = iY + DIALOG_TITLE + DIALOG_MARGIN + UI_ROW_HEIGHT + 4;
	const int iBoxWidth = DIALOG_WIDTH - 2 * DIALOG_MARGIN;
	const int iVisible = (iBoxWidth - 8) / GRAPHICS_FONT_WIDTH;
	const int iButtonY = iY + iHeight - DIALOG_MARGIN - DIALOG_BUTTON_H;
	const int iFirstButtonX = iX + DIALOG_WIDTH - DIALOG_MARGIN - 2 * (DIALOG_BUTTON_W + 8) + 8;

	while(true)
	{
		this->DrawDialog(iX, iY, DIALOG_WIDTH, iHeight, sTitle);
		this->pScreen->DrawTextFit(iBoxX, iY + DIALOG_TITLE + DIALOG_MARGIN, sPrompt, COLOR_TEXT, iBoxWidth);
		this->pScreen->FillRect(iBoxX, iBoxY, iBoxWidth, iBoxHeight, COLOR_CONTENT);
		this->pScreen->DrawRect(iBoxX, iBoxY, iBoxWidth, iBoxHeight, COLOR_SELECT);

		//Scroll the text so that the cursor stays visible.
		const int iFirst = (iPos >= iVisible) ? iPos - iVisible + 1 : 0;
		const int iTextY = iBoxY + (iBoxHeight - GRAPHICS_FONT_HEIGHT) / 2;
		for(int iChar = iFirst; iChar < iLength && iChar - iFirst < iVisible; iChar++)
		{
			const int iCharX = iBoxX + 4 + (iChar - iFirst) * GRAPHICS_FONT_WIDTH;
			if(bSelectAll)
			{
				this->pScreen->FillRect(iCharX, iTextY, GRAPHICS_FONT_WIDTH, GRAPHICS_FONT_HEIGHT, COLOR_SELECT);
			}
			this->pScreen->DrawChar(iCharX, iTextY, (unsigned char)sText[iChar], bSelectAll ? COLOR_SELECT_TEXT : COLOR_TEXT, 1);
		}
		if(!bSelectAll)
		{
			this->pScreen->FillRect(iBoxX + 4 + (iPos - iFirst) * GRAPHICS_FONT_WIDTH, iTextY, 1, GRAPHICS_FONT_HEIGHT, COLOR_TEXT);
		}

		for(int iButton = 0; iButton < 2; iButton++)
		{
			this->DrawButton(iFirstButtonX + iButton * (DIALOG_BUTTON_W + 8), iButtonY, DIALOG_BUTTON_W, DIALOG_BUTTON_H,
				sButtons[iButton], true, iButton == 0);
		}
		this->pScreen->Show(iX, iY, DIALOG_WIDTH + 4, iHeight + 4);

		WaitForInput();
		int iResult = -2; //-2: still typing, -1: cancelled, 0: OK.
		if(Keyboard::KillCommand())
		{
			Keyboard::KillCommand(false);
			iResult = -1;
		}

		KEYPRESS Key;
		while(iResult == -2 && Keyboard::TryGetKey(&Key))
		{
			switch(Key.uKey)
			{
				case KEY_ESCAPE:	iResult = -1; break;
				case KEY_RETURN:	iResult = 0; break;
				case KEY_HOME:		iPos = 0; bSelectAll = false; break;
				case KEY_END:		iPos = iLength; bSelectAll = false; break;
				case KEY_ARROWLEFT:	iPos = (iPos > 0 && !bSelectAll) ? iPos - 1 : (bSelectAll ? 0 : iPos); bSelectAll = false; break;
				case KEY_ARROWRIGHT:iPos = (iPos < iLength) ? iPos + 1 : iPos; bSelectAll = false; break;
				case KEY_BACKSPACE:
				case KEY_DELETE:
					if(bSelectAll)
					{
						iLength = iPos = 0;
						sText[0] = '\0';
						bSelectAll = false;
					}
					else if(Key.uKey == KEY_BACKSPACE && iPos > 0)
					{
						memmove(sText + iPos - 1, sText + iPos, iLength - iPos + 1);
						iPos--;
						iLength--;
					}
					else if(Key.uKey == KEY_DELETE && iPos < iLength)
					{
						memmove(sText + iPos, sText + iPos + 1, iLength - iPos);
						iLength--;
					}
					break;
				case KEY_V:
				case KEY_INSERT:
				{
					//Ctrl+V or Shift+Insert: the first line of the clipboard.
					if(!(Key.uModifiers & (Key.uKey == KEY_V ? KEYMOD_CTRL : KEYMOD_SHIFT)))
					{
						goto Character;
					}
					uint uLength;
					char *pText = Clipboard::GetText(&uLength);
					if(pText && bSelectAll)
					{
						iLength = iPos = 0;
						sText[0] = '\0';
						bSelectAll = false;
					}
					for(uint uChar = 0; pText && uChar < uLength && pText[uChar] >= ' ' && pText[uChar] < 127 && iLength < iMaxLength; uChar++)
					{
						memmove(sText + iPos + 1, sText + iPos, iLength - iPos + 1);
						sText[iPos++] = pText[uChar];
						iLength++;
					}
					free(pText);
					break;
				}
				default:
				Character:
					if(Key.cCharacter >= ' ' && Key.cCharacter < 127)
					{
						if(bSelectAll)
						{
							iLength = iPos = 0;
							sText[0] = '\0';
							bSelectAll = false;
						}
						if(iLength < iMaxLength)
						{
							memmove(sText + iPos + 1, sText + iPos, iLength - iPos + 1);
							sText[iPos++] = Key.cCharacter;
							iLength++;
						}
					}
					break;
			}
		}

		MOUSEEVENT Event;
		while(iResult == -2 && Mouse::TryGetEvent(&Event))
		{
			if((Event.uChanged & MOUSEBUTTON_LEFT) && (Event.uButtons & MOUSEBUTTON_LEFT)
				&& Event.iY >= iButtonY && Event.iY < iButtonY + DIALOG_BUTTON_H)
			{
				for(int iButton = 0; iButton < 2; iButton++)
				{
					const int iButtonX = iFirstButtonX + iButton * (DIALOG_BUTTON_W + 8);
					if(Event.iX >= iButtonX && Event.iX < iButtonX + DIALOG_BUTTON_W)
					{
						iResult = (iButton == 0) ? 0 : -1;
					}
				}
			}
		}

		if(iResult != -2)
		{
			if(!bExact)
			{
				Trim(sText);
			}
			if(iResult == 0 && (sText[0] || bExact))
			{
				strcpy(sInOut, sText);
				return true;
			}
			return false;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Displays how far a long operation is. Does not wait, see Cancelled().
void Dialogs::ShowProgress(const char *sTitle, const char *sText, ui64 uDone, ui64 uTotal)
{
	const int iHeight = DIALOG_TITLE + DIALOG_MARGIN + UI_ROW_HEIGHT * 3 + 8 + DIALOG_MARGIN;
	const int iX = (this->pScreen->Width() - DIALOG_WIDTH) / 2;
	const int iY = (this->pScreen->Height() - iHeight) / 2;
	const int iBarWidth = DIALOG_WIDTH - 2 * DIALOG_MARGIN;
	const int iTop = iY + DIALOG_TITLE + DIALOG_MARGIN;

	//Without floating point: 64 bits hold the product as long as the sizes are below 2^52.
	int iFilled = 0;
	if(uTotal > 0)
	{
		iFilled = (int)(((uDone < uTotal) ? uDone : uTotal) * (ui64)iBarWidth / uTotal);
		iFilled = (iFilled > iBarWidth) ? iBarWidth : iFilled;
	}

	this->DrawDialog(iX, iY, DIALOG_WIDTH, iHeight, sTitle);
	this->pScreen->DrawTextFit(iX + DIALOG_MARGIN, iTop, sText, COLOR_TEXT, iBarWidth);
	this->pScreen->FillRect(iX + DIALOG_MARGIN, iTop + UI_ROW_HEIGHT + 4, iBarWidth, 16, COLOR_CONTENT);
	this->pScreen->FillRect(iX + DIALOG_MARGIN, iTop + UI_ROW_HEIGHT + 4, iFilled, 16, COLOR_SELECT);
	this->pScreen->DrawRect(iX + DIALOG_MARGIN, iTop + UI_ROW_HEIGHT + 4, iBarWidth, 16, COLOR_BORDER);
	this->pScreen->DrawText(iX + DIALOG_MARGIN, iTop + UI_ROW_HEIGHT * 2 + 8, "Esc stops it.", COLOR_GRAY_TEXT, 1);
	this->pScreen->Show(iX, iY, DIALOG_WIDTH + 4, iHeight + 4);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Dialogs::ResetCancel(void)
{
	this->bCancel = false;
	Keyboard::KillCommand(false);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Dialogs::Cancelled(void)
{
	KEYPRESS Key;
	while(Keyboard::TryGetKey(&Key))
	{
		if(Key.uKey == KEY_ESCAPE)
		{
			this->bCancel = true;
		}
	}

	MOUSEEVENT Event;
	while(Mouse::TryGetEvent(&Event))
	{
		//Ignored while it is busy.
	}

	if(Keyboard::KillCommand())
	{
		Keyboard::KillCommand(false);
		this->bCancel = true;
	}
	return this->bCancel;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The text before the '\t', and the shortcut after it.
static void SplitItem(const char *sItem, char *sText, char *sKey, int iMaxSize)
{
	const int iTab = IndexOf(sItem, '\t');
	strncpy(sText, sItem, iMaxSize - 1);
	sText[iMaxSize - 1] = '\0';
	sKey[0] = '\0';
	if(iTab >= 0 && iTab < iMaxSize)
	{
		sText[iTab] = '\0';
		strncpy(sKey, sItem + iTab + 1, iMaxSize - 1);
		sKey[iMaxSize - 1] = '\0';
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int Dialogs::MenuWidth(const char **sItems, int iCount)
{
	int iWidest = 0;
	for(int iItem = 0; iItem < iCount; iItem++)
	{
		char sText[64];
		char sKey[64];
		SplitItem(sItems[iItem], sText, sKey, sizeof(sText));
		const int iChars = strlen(sText) + (sKey[0] ? strlen(sKey) + 4 : 0);
		iWidest = (iChars > iWidest) ? iChars : iWidest;
	}
	return iWidest * GRAPHICS_FONT_WIDTH + 32;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int Dialogs::Menu(int iX, int iY, const char **sItems, const bool *pEnabled, int iCount)
{
	const int iRow = UI_ROW_HEIGHT + 2;
	const int iMenuWidth = this->MenuWidth(sItems, iCount);
	int iMenuHeight = 4;
	for(int iItem = 0; iItem < iCount; iItem++)
	{
		iMenuHeight += (sItems[iItem][0] == '-') ? 8 : iRow;
	}

	//Keep it on the screen.
	iX = (iX + iMenuWidth > this->pScreen->Width()) ? this->pScreen->Width() - iMenuWidth : iX;
	iY = (iY + iMenuHeight > this->pScreen->Height()) ? this->pScreen->Height() - iMenuHeight : iY;

	int iHover = -1;
	while(true)
	{
		this->pScreen->FillRect(iX, iY, iMenuWidth, iMenuHeight, COLOR_CONTENT);
		this->pScreen->DrawRect(iX, iY, iMenuWidth, iMenuHeight, COLOR_BORDER);
		int iItemY = iY + 2;
		for(int iItem = 0; iItem < iCount; iItem++)
		{
			if(sItems[iItem][0] == '-')
			{
				this->pScreen->FillRect(iX + 6, iItemY + 3, iMenuWidth - 12, 1, COLOR_BORDER);
				iItemY += 8;
				continue;
			}

			char sText[64];
			char sKey[64];
			SplitItem(sItems[iItem], sText, sKey, sizeof(sText));
			const bool bEnabled = !pEnabled || pEnabled[iItem];
			const uint uColor = (iItem == iHover) ? COLOR_SELECT_TEXT : bEnabled ? COLOR_TEXT : COLOR_GRAY_TEXT;
			if(iItem == iHover)
			{
				this->pScreen->FillRect(iX + 2, iItemY, iMenuWidth - 4, iRow, COLOR_SELECT);
			}
			this->pScreen->DrawText(iX + 16, iItemY + 2, sText, uColor, 1);
			this->pScreen->DrawText(iX + iMenuWidth - 16 - (int)strlen(sKey) * GRAPHICS_FONT_WIDTH, iItemY + 2, sKey, uColor, 1);
			iItemY += iRow;
		}
		this->pScreen->Show(iX, iY, iMenuWidth, iMenuHeight);

		WaitForInput();
		if(Keyboard::KillCommand())
		{
			Keyboard::KillCommand(false);
			return MENU_CANCEL;
		}

		KEYPRESS Key;
		while(Keyboard::TryGetKey(&Key))
		{
			switch(Key.uKey)
			{
				case KEY_ESCAPE:		return MENU_CANCEL;
				case KEY_ARROWLEFT:		return MENU_PREVIOUS;
				case KEY_ARROWRIGHT:	return MENU_NEXT;
				case KEY_RETURN:
				case KEY_SPACE:
					if(iHover >= 0)
					{
						return iHover;
					}
					break;
				case KEY_ARROWUP:
				case KEY_ARROWDOWN:
					//To the next item that can be chosen.
					for(int iStep = 1; iStep <= iCount; iStep++)
					{
						const int iNext = (Key.uKey == KEY_ARROWDOWN)
							? (iHover + iStep + iCount) % iCount : (((iHover < 0) ? 0 : iHover) - iStep + 2 * iCount) % iCount;
						if(sItems[iNext][0] != '-' && (!pEnabled || pEnabled[iNext]))
						{
							iHover = iNext;
							break;
						}
					}
					break;
				default:
					//The first letter of an item chooses it.
					for(int iItem = 0; iItem < iCount && Key.cCharacter; iItem++)
					{
						if(ToUpper(sItems[iItem][0]) == ToUpper(Key.cCharacter) && (!pEnabled || pEnabled[iItem]))
						{
							return iItem;
						}
					}
					break;
			}
		}

		MOUSEEVENT Event;
		while(Mouse::TryGetEvent(&Event))
		{
			//Which item is under the pointer.
			iHover = -1;
			const bool bInside = Event.iX >= iX && Event.iX < iX + iMenuWidth && Event.iY >= iY && Event.iY < iY + iMenuHeight;
			int iItemTop = iY + 2;
			for(int iItem = 0; bInside && iItem < iCount; iItem++)
			{
				const int iHeight = (sItems[iItem][0] == '-') ? 8 : iRow;
				if(Event.iY >= iItemTop && Event.iY < iItemTop + iHeight && sItems[iItem][0] != '-'
					&& (!pEnabled || pEnabled[iItem]))
				{
					iHover = iItem;
				}
				iItemTop += iHeight;
			}

			if(Event.uChanged & Event.uButtons) //A button went down.
			{
				if(bInside)
				{
					if(iHover >= 0)
					{
						return iHover;
					}
				}
				else{
					this->LastEvent = Event;
					return MENU_OUTSIDE;
				}
			}
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
