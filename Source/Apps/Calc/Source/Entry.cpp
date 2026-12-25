////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CALC_ENTRY_CPP_
#define _CALC_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    A calculator for whole numbers. The buttons, or the keys: the digits, + - * /, Enter or = for the result,
        Backspace for the last digit, and Escape or Delete to start again.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Forms/Forms.h"
#include "TOSVersion.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MARGIN			10
#define TOP				(MAINMENU_HEIGHT + MARGIN)
#define KEY_WIDTH		52
#define KEY_HEIGHT		36
#define KEY_GAP			6
#define DISPLAY_HEIGHT	40
#define KEY_COUNT		18

//The keys: what they do, and where they are in the grid of 4 x 5, with their size in cells.
typedef struct _tag_Calc_Key {
	char cKey;
	const char *sText;
	int iColumn;
	int iRow;
	int iColumns;
	int iRows;
} CALCKEY;

static const CALCKEY gKeys[KEY_COUNT] = {
	{ 'C', "C", 0, 0, 1, 1 }, { '\b', "<-", 1, 0, 1, 1 }, { '/', "/", 2, 0, 1, 1 }, { '*', "*", 3, 0, 1, 1 },
	{ '7', "7", 0, 1, 1, 1 }, { '8', "8", 1, 1, 1, 1 }, { '9', "9", 2, 1, 1, 1 }, { '-', "-", 3, 1, 1, 1 },
	{ '4', "4", 0, 2, 1, 1 }, { '5', "5", 1, 2, 1, 1 }, { '6', "6", 2, 2, 1, 1 }, { '+', "+", 3, 2, 1, 1 },
	{ '1', "1", 0, 3, 1, 1 }, { '2', "2", 1, 3, 1, 1 }, { '3', "3", 2, 3, 1, 1 }, { '=', "=", 3, 3, 1, 2 },
	{ '0', "0", 0, 4, 2, 1 }, { 'N', "+/-", 2, 4, 1, 1 }
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The number, at the right of a white box.
class Display : public Control {
protected:
	virtual void OnPaint(Painter *pPainter)
	{
		pPainter->FillRect(0, 0, this->iWidth, this->iHeight, COLOR_CONTENT);
		pPainter->DrawRect(0, 0, this->iWidth, this->iHeight, COLOR_BORDER);
		pPainter->DrawTextAligned(Rect(8, 0, this->iWidth - 16, this->iHeight), this->Text(), COLOR_TEXT, TEXTALIGN_RIGHT);
	}
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class CalcForm : public Form {
public:
	CalcForm(void)
	{
		this->SetText("Calculator");
		this->SetBorderStyle(FORMBORDER_FIXED);
		this->SetCanMaximize(false);
		this->SetClientSize(2 * MARGIN + 4 * KEY_WIDTH + 3 * KEY_GAP,
			TOP + 2 * MARGIN + DISPLAY_HEIGHT + 5 * KEY_HEIGHT + 4 * KEY_GAP);
		this->Bar.Add("&Help")->Add("&About " TOS_APP_NAME, this, &CalcForm::OnAbout);
		this->SetMainMenu(&this->Bar);

		this->Screen.SetBounds(MARGIN, TOP, 4 * KEY_WIDTH + 3 * KEY_GAP, DISPLAY_HEIGHT);
		this->Add(&this->Screen);
		for(int iKey = 0; iKey < KEY_COUNT; iKey++)
		{
			const CALCKEY *pKey = &gKeys[iKey];
			Button *pButton = &this->Keys[iKey];
			pButton->SetText(pKey->sText);
			pButton->SetTabStop(false); //The keys of the keyboard go to the form.
			pButton->SetTag((void *)pKey);
			pButton->SetBounds(MARGIN + pKey->iColumn * (KEY_WIDTH + KEY_GAP),
				TOP + MARGIN + DISPLAY_HEIGHT + pKey->iRow * (KEY_HEIGHT + KEY_GAP),
				pKey->iColumns * KEY_WIDTH + (pKey->iColumns - 1) * KEY_GAP,
				pKey->iRows * KEY_HEIGHT + (pKey->iRows - 1) * KEY_GAP);
			pButton->Click.Add(this, &CalcForm::OnKey);
			this->Add(pButton);
		}
		this->Press('C');
	}

protected:
	virtual bool OnKeyDown(const KEYPRESS *pKey)
	{
		char cKey = pKey->cCharacter;
		if(pKey->uKey == KEY_RETURN)
		{
			cKey = '=';
		}
		else if(pKey->uKey == KEY_BACKSPACE)
		{
			cKey = '\b';
		}
		else if(pKey->uKey == KEY_ESCAPE || pKey->uKey == KEY_DELETE)
		{
			cKey = 'C';
		}
		if((cKey >= '0' && cKey <= '9') || cKey == '+' || cKey == '-' || cKey == '*' || cKey == '/' || cKey == '='
			|| cKey == '\b' || cKey == 'C')
		{
			this->Press(cKey);
			return true;
		}
		return false;
	}

private:
	void OnAbout(Component *pSender)
	{
		char sVerBlurb[255];
		char sVerTitle[255];

		snprintf(sVerBlurb, sizeof(sVerBlurb), "%s v%s by %s\n\n%s", TOS_APP_NAME, TOS_APP_VERSION, TOS_APP_COMPANY, TOS_APP_DESCRIPTION);
		snprintf(sVerTitle, sizeof(sVerTitle), "About %s", TOS_APP_NAME);

		MessageBox::Show(this, sVerBlurb, sVerTitle, MB_OK, ICON_INFORMATION);
	}

	void OnKey(Component *pSender)
	{
		this->Press(((const CALCKEY *)static_cast<Button *>(pSender)->Tag())->cKey);
	}

	void Press(char cKey)
	{
		if(cKey == 'C' || (this->bError && cKey != '\b'))
		{
			this->iTotal = 0;
			this->iEntry = 0;
			this->cOperator = 0;
			this->bTyping = false;
			this->bError = false;
			if(cKey == 'C')
			{
				this->ShowNumber(0);
				return;
			}
		}
		if(this->bError)
		{
			return;
		}

		if(cKey >= '0' && cKey <= '9')
		{
			const int iDigit = cKey - '0';
			if(!this->bTyping)
			{
				this->iEntry = 0;
				this->bTyping = true;
			}
			if(this->iEntry < 100000000 && this->iEntry > -100000000)
			{
				this->iEntry = this->iEntry * 10 + ((this->iEntry < 0) ? -iDigit : iDigit);
			}
			this->ShowNumber(this->iEntry);
		}
		else if(cKey == '\b')
		{
			if(this->bTyping)
			{
				this->iEntry /= 10;
				this->ShowNumber(this->iEntry);
			}
		}
		else if(cKey == 'N')
		{
			this->iEntry = -this->iEntry;
			this->bTyping = true;
			this->ShowNumber(this->iEntry);
		}
		else{
			//An operator or =: the one before is done first, like 2 + 3 * 4 = 20 on a simple calculator.
			if(this->bTyping || !this->cOperator)
			{
				if(!this->Apply())
				{
					return;
				}
				this->ShowNumber(this->iTotal);
			}
			this->cOperator = (cKey == '=') ? 0 : cKey;
			this->iEntry = this->iTotal;
			this->bTyping = false;
		}
	}

	bool Apply(void)
	{
		switch(this->cOperator)
		{
			case '+':
				this->iTotal += this->iEntry;
				break;
			case '-':
				this->iTotal -= this->iEntry;
				break;
			case '*':
				this->iTotal *= this->iEntry;
				break;
			case '/':
				if(this->iEntry == 0)
				{
					this->bError = true;
					this->Screen.SetText("Can not divide by 0");
					return false;
				}
				this->iTotal /= this->iEntry;
				break;
			default:
				this->iTotal = this->iEntry;
				break;
		}
		return true;
	}

	void ShowNumber(int iValue)
	{
		char sValue[16];
		snprintf(sValue, sizeof(sValue), "%d", iValue);
		this->Screen.SetText(sValue);
	}

	MainMenu Bar;
	Display Screen;
	Button Keys[KEY_COUNT];
	int iTotal;
	int iEntry;
	char cOperator;		//0 for none.
	bool bTyping;		//A number is being typed: the next digit adds to it.
	bool bError;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	CalcForm Main;
	return Application::Run(&Main);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
