////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_MESSAGEBOX_CPP_
#define _FORMS_MESSAGEBOX_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    MessageBox and InputBox, see MessageBox.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "MessageBox.h"
#include "Label.h"
#include "Button.h"
#include "TextBox.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MARGIN			16
#define WRAP_CHARS		60		//Longer lines are wrapped at a space.
#define BUTTON_WIDTH	88
#define BUTTON_HEIGHT	26
#define BUTTON_GAP		8
#define ICON_GAP		14

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A copy of the text, with a line break instead of the last space before WRAP_CHARS in each long line.
static char *Wrap(const char *sText)
{
	sText = sText ? sText : "";
	char *sOut = (char *)malloc(strlen(sText) + 1);
	if(!sOut)
	{
		return NULL;
	}
	strcpy(sOut, sText);
	int iLineStart = 0;
	int iLastSpace = -1;
	for(int iChar = 0; sOut[iChar]; iChar++)
	{
		if(sOut[iChar] == '\n')
		{
			iLineStart = iChar + 1;
			iLastSpace = -1;
			continue;
		}
		if(sOut[iChar] == ' ')
		{
			iLastSpace = iChar;
		}
		if(iChar - iLineStart >= WRAP_CHARS && iLastSpace > iLineStart)
		{
			sOut[iLastSpace] = '\n';
			iLineStart = iLastSpace + 1;
			iLastSpace = -1;
		}
	}
	return sOut;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class MessageForm : public Form {
public:
	MessageForm(const char *sText, const char *sCaption, uint uButtons, uint uIcon)
	{
		this->uIcon = uIcon;
		this->SetText(sCaption);
		this->SetBorderStyle(FORMBORDER_FIXED);
		this->SetCanMinimize(false);
		this->SetCanMaximize(false);
		this->SetShowInTaskbar(false);

		char *sWrapped = Wrap(sText);
		this->Message.SetText(sWrapped ? sWrapped : sText);
		free(sWrapped);
		const int iTextLeft = MARGIN + (uIcon ? ICON_LARGE_SIZE + ICON_GAP : 0);
		const int iTextHeight = this->Message.Height();
		const int iTop = (uIcon && iTextHeight < ICON_LARGE_SIZE) ? MARGIN + (ICON_LARGE_SIZE - iTextHeight) / 2 : MARGIN;
		this->Message.SetLocation(iTextLeft, iTop);
		this->Add(&this->Message);

		static const char *gTexts[4][3] = { { "OK", NULL, NULL }, { "OK", "Cancel", NULL }, { "&Yes", "&No", NULL },
			{ "&Yes", "&No", "Cancel" } };
		static const int gResults[4][3] = { { DIALOG_OK, 0, 0 }, { DIALOG_OK, DIALOG_CANCEL, 0 },
			{ DIALOG_YES, DIALOG_NO, 0 }, { DIALOG_YES, DIALOG_NO, DIALOG_CANCEL } };
		uButtons = (uButtons > MB_YESNOCANCEL) ? MB_OK : uButtons;
		int iCount = 0;
		while(iCount < 3 && gTexts[uButtons][iCount])
		{
			iCount++;
		}

		int iBodyHeight = (iTextHeight > (uIcon ? ICON_LARGE_SIZE : 0)) ? iTextHeight : ICON_LARGE_SIZE;
		const int iButtonsWidth = iCount * BUTTON_WIDTH + (iCount - 1) * BUTTON_GAP;
		int iWidth = iTextLeft + this->Message.Width() + MARGIN;
		iWidth = (iWidth < iButtonsWidth + 2 * MARGIN) ? iButtonsWidth + 2 * MARGIN : iWidth;
		iWidth = (iWidth < 240) ? 240 : iWidth;
		const int iButtonsTop = MARGIN + iBodyHeight + MARGIN;
		this->SetClientSize(iWidth, iButtonsTop + BUTTON_HEIGHT + 12);

		for(int iButton = 0; iButton < iCount; iButton++)
		{
			Button *pButton = &this->Buttons[iButton];
			pButton->SetText(gTexts[uButtons][iButton]);
			pButton->SetDialogResult(gResults[uButtons][iButton]);
			pButton->SetBounds(iWidth - MARGIN - iButtonsWidth + iButton * (BUTTON_WIDTH + BUTTON_GAP), iButtonsTop,
				BUTTON_WIDTH, BUTTON_HEIGHT);
			this->Add(pButton);
		}
		this->SetAcceptButton(&this->Buttons[0]);
		//Escape: Cancel if there is one, else the last button (No), or OK.
		this->SetCancelButton(&this->Buttons[iCount - 1]);
	}

protected:
	virtual void OnPaint(Painter *pPainter)
	{
		Form::OnPaint(pPainter);
		if(this->uIcon)
		{
			const Rect rClient = this->ClientRect();
			pPainter->DrawIcon(rClient.iX + MARGIN, rClient.iY + MARGIN, this->uIcon);
		}
	}

	virtual bool OnKeyDown(const KEYPRESS *pKey)
	{
		//Y and N, without Alt.
		for(int iButton = 0; iButton < 3; iButton++)
		{
			const char cLetter = Painter::MnemonicOf(this->Buttons[iButton].Text());
			if(cLetter && pKey->cCharacter && (pKey->cCharacter == cLetter || pKey->cCharacter == cLetter - 'A' + 'a'))
			{
				this->Buttons[iButton].PerformClick();
				return true;
			}
		}
		return false;
	}

private:
	Label Message;
	Button Buttons[3];
	uint uIcon;
};

int MessageBox::Show(Form *pOwner, const char *sText, const char *sCaption, uint uButtons, uint uIcon)
{
	MessageForm *pForm = new MessageForm(sText, sCaption, uButtons, uIcon);
	if(!pOwner)
	{
		pForm->CenterToScreen();
	}
	const int iResult = pForm->ShowDialog(pOwner);
	delete pForm;
	return iResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class InputForm : public Form {
public:
	InputForm(const char *sCaption, const char *sPrompt, const char *sValue, uint uMaxSize)
	{
		this->SetText(sCaption);
		this->SetBorderStyle(FORMBORDER_FIXED);
		this->SetCanMinimize(false);
		this->SetCanMaximize(false);
		this->SetShowInTaskbar(false);
		this->SetClientSize(380, 118);

		this->Prompt.SetText(sPrompt);
		this->Prompt.SetLocation(MARGIN, 14);
		this->Value.SetBounds(MARGIN, 38, 380 - 2 * MARGIN, 24);
		this->Value.SetMaxLength(uMaxSize ? uMaxSize - 1 : 0);
		this->Value.SetText(sValue);
		this->Value.SelectAll();
		this->Ok.SetText("OK");
		this->Ok.SetDialogResult(DIALOG_OK);
		this->Ok.SetLocation(380 - MARGIN - 2 * BUTTON_WIDTH - BUTTON_GAP, 80);
		this->Cancel.SetText("Cancel");
		this->Cancel.SetDialogResult(DIALOG_CANCEL);
		this->Cancel.SetLocation(380 - MARGIN - BUTTON_WIDTH, 80);
		this->Add(&this->Prompt);
		this->Add(&this->Value);
		this->Add(&this->Ok);
		this->Add(&this->Cancel);
		this->SetAcceptButton(&this->Ok);
		this->SetCancelButton(&this->Cancel);
	}

	TextBox Value;

private:
	Label Prompt;
	Button Ok;
	Button Cancel;
};

bool InputBox::Show(Form *pOwner, const char *sCaption, const char *sPrompt, char *sValue, uint uMaxSize)
{
	InputForm *pForm = new InputForm(sCaption, sPrompt, sValue, uMaxSize);
	if(!pOwner)
	{
		pForm->CenterToScreen();
	}
	const bool bOk = (pForm->ShowDialog(pOwner) == DIALOG_OK);
	if(bOk && uMaxSize)
	{
		strncpy(sValue, pForm->Value.Text(), uMaxSize - 1);
		sValue[uMaxSize - 1] = 0;
	}
	delete pForm;
	return bOk;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
