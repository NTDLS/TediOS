////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TEXTSCREEN_CPP_
#define _TEXTSCREEN_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"

#include "TextScreen.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define BOX_TOP			6
#define PROGRESS_WIDTH	50

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

TextScreen::TextScreen(void)
{
	this->uWidth = Console::Width();
	this->uHeight = Console::Height();
	this->uButtons = 0;
	this->uSelected = 0;
	this->bButtonsInBox = false;
	this->uBoxButtonsY = 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TextScreen::DrawBackground(const char *sTitle)
{
	Console::SetColor(WHITE, BLUE);
	Console::Clear();
	this->DrawText(1, WHITE, sTitle);
	Console::FillLine(1, 2, CHAR_LINE, this->uWidth - 2);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TextScreen::DrawText(ushort uY, uchar uColor, const char *sText)
{
	const uint uLength = strlen(sText);
	Console::SetColor(uColor, BLUE);
	Console::GotoXY(TEXTSCREEN_LEFT, uY);
	for(uint uX = TEXTSCREEN_LEFT; uX < (uint)this->uWidth - 1; uX++)
	{
		Console::PutCh((uX - TEXTSCREEN_LEFT < uLength) ? sText[uX - TEXTSCREEN_LEFT] : ' ', false);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TextScreen::DrawProgress(uint uPercent)
{
	const uint uDone = uPercent * PROGRESS_WIDTH / 100;

	Console::SetColor(YELLOW, BLUE);
	Console::FillLine(TEXTSCREEN_LEFT, this->uHeight - 2, CHAR_BAR, uDone);
	Console::FillLine(TEXTSCREEN_LEFT + uDone, this->uHeight - 2, CHAR_BAR_EMPTY, PROGRESS_WIDTH - uDone);
	printf(TEXTSCREEN_LEFT + PROGRESS_WIDTH + 2, this->uHeight - 2, "%u%% complete   ", uPercent);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TextScreen::DrawFrame(uint uX, uint uY, uint uFrameWidth, uint uFrameHeight, const char *sTitle)
{
	for(uint uRow = 0; uRow < uFrameHeight; uRow++)
	{
		const bool bTop = (uRow == 0);
		const bool bEdge = (bTop || uRow == uFrameHeight - 1);
		Console::GotoXY(uX, uY + uRow);
		Console::PutCh(bTop ? CHAR_TOP_LEFT : bEdge ? CHAR_BOT_LEFT : CHAR_VERTICAL, false);
		Console::FillLine(uX + 1, uY + uRow, bEdge ? CHAR_LINE : ' ', uFrameWidth - 2);
		Console::GotoXY(uX + uFrameWidth - 1, uY + uRow);
		Console::PutCh(bTop ? CHAR_TOP_RIGHT : bEdge ? CHAR_BOT_RIGHT : CHAR_VERTICAL, false);
	}
	printf(uX + (uFrameWidth - strlen(sTitle) - 2) / 2, uY, " %s ", sTitle);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint TextScreen::ShowBox(const char *sTitle, const char *sText, const char *sMore, bool bButtonsInBox)
{
	const uint uTextWidth = TEXTSCREEN_BOX_WIDTH - 6;
	char sLine[TEXTSCREEN_BOX_WIDTH];
	const char *sParts[] = { sText, sMore ? sMore : "" };

	//How many lines the texts need.
	uint uLines = 0;
	for(uint uPart = 0; uPart < 2; uPart++)
	{
		const char *sLeft = sParts[uPart];
		while(*sLeft)
		{
			CutLine(&sLeft, uTextWidth, sLine);
			uLines++;
		}
	}
	const uint uMaxHeight = this->uHeight - BOX_TOP - 6;
	uint uBoxHeight = uLines + (sMore ? 5 : 4) + (bButtonsInBox ? 2 : 0);
	uBoxHeight = (uBoxHeight > uMaxHeight) ? uMaxHeight : uBoxHeight;

	const uint uLeft = (this->uWidth - TEXTSCREEN_BOX_WIDTH) / 2;
	const uint uEnd = BOX_TOP + uBoxHeight - (bButtonsInBox ? 4 : 2);
	Console::SetColor(BLACK, LIGHTGRAY);
	DrawFrame(uLeft, BOX_TOP, TEXTSCREEN_BOX_WIDTH, uBoxHeight, sTitle);
	uint uY = BOX_TOP + 2;
	for(uint uPart = 0; uPart < 2; uPart++)
	{
		const char *sLeft = sParts[uPart];
		while(*sLeft && uY < uEnd)
		{
			CutLine(&sLeft, uTextWidth, sLine);
			printf(uLeft + 3, uY++, "%s", sLine);
		}
		uY++;
	}

	this->bButtonsInBox = bButtonsInBox;
	this->uBoxButtonsY = BOX_TOP + uBoxHeight - 3;
	this->DrawButtons();
	const uint uButton = this->WaitForButton();
	this->bButtonsInBox = false;
	return uButton;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint TextScreen::ShowList(const char *sTitle, const char *sText, const char * const *sItems, uint uCount, uint uFirst)
{
	const uint uTextWidth = TEXTSCREEN_BOX_WIDTH - 6;
	char sLine[TEXTSCREEN_BOX_WIDTH];

	//The lines of the text.
	uint uTextLines = 0;
	const char *sLeft = sText;
	while(*sLeft)
	{
		CutLine(&sLeft, uTextWidth, sLine);
		uTextLines++;
	}

	//Room for the items: the others scroll.
	const uint uMaxHeight = this->uHeight - BOX_TOP - 4;
	uint uRows = uCount;
	if(uRows + uTextLines + 5 > uMaxHeight)
	{
		uRows = uMaxHeight - uTextLines - 5;
	}
	const uint uBoxHeight = uTextLines + uRows + 5;
	const uint uLeft = (this->uWidth - TEXTSCREEN_BOX_WIDTH) / 2;

	Console::SetColor(BLACK, LIGHTGRAY);
	DrawFrame(uLeft, BOX_TOP, TEXTSCREEN_BOX_WIDTH, uBoxHeight, sTitle);
	uint uY = BOX_TOP + 2;
	sLeft = sText;
	while(*sLeft)
	{
		CutLine(&sLeft, uTextWidth, sLine);
		printf(uLeft + 3, uY++, "%s", sLine);
	}
	const uint uListY = uY + 1;

	uint uSelected = (uFirst < uCount) ? uFirst : 0;
	uint uTop = 0;
	while(true)
	{
		//Keep the chosen item in view.
		uTop = (uSelected < uTop) ? uSelected : uTop;
		uTop = (uSelected >= uTop + uRows) ? uSelected - uRows + 1 : uTop;
		for(uint uRow = 0; uRow < uRows; uRow++)
		{
			const uint uItem = uTop + uRow;
			const bool bChosen = (uItem == uSelected);
			Console::SetColor(bChosen ? WHITE : BLACK, bChosen ? BLUE : LIGHTGRAY);
			Console::GotoXY(uLeft + 3, uListY + uRow);
			const uint uLength = strlen(sItems[uItem]);
			for(uint uX = 0; uX < uTextWidth; uX++)
			{
				Console::PutCh(uX < uLength ? sItems[uItem][uX] : ' ', false);
			}
		}

		KEYPRESS Key;
		if(!this->WaitForKey(&Key))
		{
			Console::SetColor(WHITE, BLUE);
			return BUTTON_CANCEL;
		}
		if(Key.uKey == KEY_ESCAPE)
		{
			Console::SetColor(WHITE, BLUE);
			return BUTTON_CANCEL;
		}
		else if(Key.uKey == KEY_RETURN || Key.uKey == KEY_SPACE)
		{
			Console::SetColor(WHITE, BLUE);
			return uSelected;
		}
		else if(Key.uKey == KEY_ARROWUP)
		{
			uSelected = (uSelected + uCount - 1) % uCount;
		}
		else if(Key.uKey == KEY_ARROWDOWN || Key.uKey == KEY_TAB)
		{
			uSelected = (uSelected + 1) % uCount;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint TextScreen::CutLine(const char **sText, uint uMax, char *sLine)
{
	uint uLength = strlen(*sText);
	if(uLength > uMax)
	{
		//Break at the last space that fits, or in the middle of a very long name.
		uLength = uMax;
		while(uLength && (*sText)[uLength] != ' ')
		{
			uLength--;
		}
		uLength = uLength ? uLength : uMax;
	}
	memcpy(sLine, *sText, uLength);
	sLine[uLength] = '\0';

	*sText += uLength;
	while(**sText == ' ')
	{
		(*sText)++;
	}
	return uLength;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TextScreen::ClearButtons(void)
{
	this->uButtons = 0;
	this->uSelected = 0;
}

void TextScreen::AddButton(const char *sText)
{
	this->sButtons[this->uButtons++] = sText;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TextScreen::DrawButtons(void)
{
	const uchar uFore = this->bButtonsInBox ? BLACK : WHITE;
	const uchar uAround = this->bButtonsInBox ? LIGHTGRAY : BLUE;
	const uint uY = this->bButtonsInBox ? this->uBoxButtonsY : this->uHeight - 5;
	ushort uX = this->bButtonsInBox ? (this->uWidth - TEXTSCREEN_BOX_WIDTH) / 2 + 3 : TEXTSCREEN_LEFT;
	if(!this->bButtonsInBox)
	{
		this->DrawText(uY, WHITE, "");
	}
	for(uint uButton = 0; uButton < this->uButtons; uButton++)
	{
		const bool bSelected = (uButton == this->uSelected);
		const uchar uBack = bSelected ? (this->bButtonsInBox ? BLUE : LIGHTGRAY) : uAround;
		Console::SetColor(bSelected ? (this->bButtonsInBox ? WHITE : BLACK) : uFore, uBack);
		printf(uX, uY, "< %s >", this->sButtons[uButton]);

		Console::SetColor((bSelected != this->bButtonsInBox) ? RED : YELLOW, uBack);
		Console::GotoXY(uX + 2, uY);
		Console::PutCh(this->sButtons[uButton][0], false);
		uX += strlen(this->sButtons[uButton]) + 4 + 2;
	}
	Console::SetColor(WHITE, BLUE);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint TextScreen::HandleKey(const KEYPRESS *pKey)
{
	switch(pKey->uKey)
	{
		case KEY_ESCAPE:
			return BUTTON_CANCEL;
		case KEY_RETURN:
		case KEY_SPACE:
			return this->uSelected;
		case KEY_ARROWLEFT:
			this->uSelected = (this->uSelected + this->uButtons - 1) % this->uButtons;
			this->DrawButtons();
			return NO_BUTTON;
		case KEY_ARROWRIGHT:
			this->uSelected = (this->uSelected + 1) % this->uButtons;
			this->DrawButtons();
			return NO_BUTTON;
		case KEY_TAB:
			this->uSelected = (this->uSelected + ((pKey->uModifiers & KEYMOD_SHIFT) ? this->uButtons - 1 : 1)) % this->uButtons;
			this->DrawButtons();
			return NO_BUTTON;
	}

	for(uint uButton = 0; pKey->cCharacter && uButton < this->uButtons; uButton++)
	{
		if(ToUpper((char)pKey->cCharacter) == this->sButtons[uButton][0])
		{
			return uButton;
		}
	}
	return NO_BUTTON;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint TextScreen::WaitForButton(void)
{
	while(true)
	{
		KEYPRESS Key;
		if(!this->WaitForKey(&Key))
		{
			return BUTTON_CANCEL;
		}
		const uint uButton = this->HandleKey(&Key);
		if(uButton != NO_BUTTON)
		{
			return uButton;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Keyboard::GetKey() would go on waiting after CTRL+C.
bool TextScreen::WaitForKey(KEYPRESS *pOut)
{
	while(!Keyboard::KillCommand())
	{
		if(Keyboard::TryGetKey(pOut))
		{
			return true;
		}
		Sleep(20);
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
