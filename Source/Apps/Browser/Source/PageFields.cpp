////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BROWSER_PAGEFIELDS_CPP_
#define _BROWSER_PAGEFIELDS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The forms of a page, see PageView.h: each field is a control of the Forms library on the page. Their values are sent
        as application/x-www-form-urlencoded, in the address or as the body of a POST.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"

#include "PageView.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define FIELD_HEIGHT	22
#define FIELD_AWAY		(-20000)	//Where a control is until it has its place.

//Enter sends the form.
class FieldTextBox : public TextBox {

public:
	EventHandler Enter;

protected:
	virtual bool OnKeyDown(const KEYPRESS *pKey)
	{
		if(pKey->uKey == KEY_RETURN)
		{
			this->Enter.Raise(this);
			return true;
		}
		return TextBox::OnKeyDown(pKey);
	}
};

//One of a group: a click only checks it, the page unchecks the others.
class FieldRadio : public CheckBox {

protected:
	virtual void OnClick(void)
	{
		this->SetChecked(true);
		Control::OnClick();
	}

	virtual void OnPaint(Painter *pPainter)
	{
		const int iCenter = this->iHeight / 2;
		pPainter->FillRect(0, 0, this->iWidth, this->iHeight, this->BackColor());
		pPainter->FillCircle(iCenter, iCenter, 6, this->ShowsFocus() ? COLOR_SELECT : COLOR_CHECK_BORDER);
		pPainter->FillCircle(iCenter, iCenter, 5, COLOR_CONTENT);
		if(this->Checked())
		{
			pPainter->FillCircle(iCenter, iCenter, 3, COLOR_TEXT);
		}
	}
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static const char *TextOf(const HTMLNODE *pNode, const char *sAttribute)
{
	const char *sValue = HtmlDocument::Attribute(pNode, sAttribute);
	return sValue ? sValue : "";
}

//What <input>, <select>, <textarea> or <button> it is. False for a hidden one, and for what the browser can not do.
static bool KindOf(const HTMLNODE *pNode, uint *pKind)
{
	const char *sType = TextOf(pNode, "type");
	if(pNode->uTag == TAG_SELECT || pNode->uTag == TAG_TEXTAREA)
	{
		*pKind = (pNode->uTag == TAG_SELECT) ? FIELD_SELECT : FIELD_AREA;
		return true;
	}
	if(pNode->uTag == TAG_BUTTON)
	{
		*pKind = (strcmpi(sType, "button") == 0) ? FIELD_BUTTON : (strcmpi(sType, "reset") == 0) ? FIELD_RESET : FIELD_SUBMIT;
		return true;
	}
	if(strcmpi(sType, "hidden") == 0 || strcmpi(sType, "file") == 0)
	{
		return false;
	}
	*pKind = (strcmpi(sType, "checkbox") == 0) ? FIELD_CHECK : (strcmpi(sType, "radio") == 0) ? FIELD_RADIO
		: (strcmpi(sType, "submit") == 0 || strcmpi(sType, "image") == 0) ? FIELD_SUBMIT : (strcmpi(sType, "reset") == 0) ? FIELD_RESET
		: (strcmpi(sType, "button") == 0) ? FIELD_BUTTON : FIELD_TEXT;
	return true;
}

static void ButtonText(HTMLNODE *pNode, uint uKind, TextBuffer *pOut)
{
	if(pNode->uTag == TAG_BUTTON)
	{
		HtmlDocument::AddText(pNode, pOut);
	}
	else{
		const char *sValue = HtmlDocument::Attribute(pNode, "value");
		sValue = sValue ? sValue : HtmlDocument::Attribute(pNode, "alt");
		Charset::UTF8ToFont(pOut, sValue ? sValue : (uKind == FIELD_RESET) ? "Reset" : (uKind == FIELD_SUBMIT) ? "Submit" : "");
	}
}

//The value that is sent for an <option>: its value, or else its text.
static void OptionValue(HTMLNODE *pOption, TextBuffer *pOut, bool *pFont)
{
	const char *sValue = HtmlDocument::Attribute(pOption, "value");
	*pFont = (sValue == NULL);
	if(sValue)
	{
		pOut->Add(sValue);
	}
	else{
		HtmlDocument::AddText(pOption, pOut);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void PageView::SetFieldValue(FIELD *pField)
{
	HTMLNODE *pNode = pField->pNode;
	switch(pField->uKind)
	{
		case FIELD_TEXT:
		{
			TextBuffer Text;
			Charset::UTF8ToFont(&Text, TextOf(pNode, "value"));
			pField->pControl->SetText(Text.Text());
			break;
		}
		case FIELD_CHECK:
		case FIELD_RADIO:
			((CheckBox *)pField->pControl)->SetChecked(HtmlDocument::Attribute(pNode, "checked") != NULL);
			break;
		case FIELD_AREA:
		{
			const char *sText = pNode->sText + ((*pNode->sText == '\n') ? 1 : 0);
			((TextEditor *)pField->pControl)->LoadText(sText, strlen(sText));
			break;
		}
		case FIELD_SELECT:
		{
			ComboBox *pList = (ComboBox *)pField->pControl;
			int iSelected = 0;
			for(int iItem = 0; iItem < pList->Count(); iItem++)
			{
				iSelected = HtmlDocument::Attribute((HTMLNODE *)pList->ItemTag(iItem), "selected") ? iItem : iSelected;
			}
			pList->SetSelectedIndex(pList->Count() ? iSelected : -1);
			break;
		}
	}
}

//Makes the control of a field, with its size and value.
PageView::FIELD *PageView::MakeField(HTMLNODE *pNode)
{
	uint uKind;
	if(!KindOf(pNode, &uKind))
	{
		return NULL;
	}
	FIELD *pNew = (FIELD *)realloc(this->pFields, (this->iFieldCount + 1) * sizeof(FIELD));
	if(!pNew)
	{
		return NULL;
	}
	this->pFields = pNew;

	Control *pControl;
	int iWidth = 0;
	int iHeight = FIELD_HEIGHT;
	switch(uKind)
	{
		case FIELD_TEXT:
		{
			FieldTextBox *pBox = new FieldTextBox();
			const int iSize = HtmlDocument::Number(pNode, "size", 20);
			const int iMost = HtmlDocument::Number(pNode, "maxlength", 1000);
			pBox->SetMaxLength((iMost > 0) ? iMost : 1000);
			pBox->SetPasswordChar(strcmpi(TextOf(pNode, "type"), "password") == 0 ? '*' : 0);
			pBox->SetReadOnly(HtmlDocument::Attribute(pNode, "readonly") != NULL);
			pBox->Enter.Add(this, &PageView::OnFieldEnter);
			iWidth = ((iSize < 1) ? 20 : (iSize > 80) ? 80 : iSize) * CHAR_WIDTH + 10;
			pControl = pBox;
			break;
		}
		case FIELD_AREA:
		{
			TextEditor *pEditor = new TextEditor();
			const int iColumns = HtmlDocument::Number(pNode, "cols", 40);
			const int iRows = HtmlDocument::Number(pNode, "rows", 4);
			iWidth = ((iColumns < 5) ? 5 : (iColumns > 100) ? 100 : iColumns) * CHAR_WIDTH + 30;
			iHeight = ((iRows < 2) ? 2 : (iRows > 40) ? 40 : iRows) * LINE_HEIGHT + 26;
			pControl = pEditor;
			break;
		}
		case FIELD_CHECK:
		case FIELD_RADIO:
		{
			CheckBox *pBox = (uKind == FIELD_RADIO) ? new FieldRadio() : new CheckBox();
			pBox->SetAutoSize(false);
			if(uKind == FIELD_RADIO)
			{
				pBox->CheckedChanged.Add(this, &PageView::OnRadioChanged);
			}
			iWidth = iHeight = 16;
			pControl = pBox;
			break;
		}
		case FIELD_SELECT:
		{
			ComboBox *pList = new ComboBox();
			int iLongest = 4 * CHAR_WIDTH;
			for(HTMLNODE *pOption = pNode->pFirst; pOption; pOption = HtmlDocument::Next(pOption, pNode))
			{
				if(pOption->uTag == TAG_OPTION)
				{
					TextBuffer Text;
					HtmlDocument::AddText(pOption, &Text);
					char *sText = Text.Length() ? Text.Data() : NULL;
					if(sText)
					{
						Trim(sText);
					}
					iLongest = Larger(iLongest, Painter::TextWidth(sText));
					pList->Add(sText ? sText : "", pOption);
				}
			}
			iWidth = ((iLongest > 60 * CHAR_WIDTH) ? 60 * CHAR_WIDTH : iLongest) + 32;
			pControl = pList;
			break;
		}
		default:
		{
			Button *pButton = new Button();
			TextBuffer Text;
			ButtonText(pNode, uKind, &Text);
			if(Text.Length())
			{
				Trim(Text.Data());
			}
			pButton->SetText(Text.Text());
			pButton->Click.Add(this, &PageView::OnFieldClick);
			iWidth = Larger(Painter::TextWidth(Text.Text()) + 20, 30);
			iHeight = FIELD_HEIGHT + 2;
			pControl = pButton;
			break;
		}
	}
	if(pNode->pStyle->iWidth >= 0 && uKind != FIELD_CHECK && uKind != FIELD_RADIO)
	{
		iWidth = Larger(pNode->pStyle->iWidth, 20);
	}
	pControl->SetBounds(FIELD_AWAY, FIELD_AWAY, iWidth, iHeight);
	pControl->SetEnabled(HtmlDocument::Attribute(pNode, "disabled") == NULL);
	this->Canvas.Add(pControl);
	pNode->pControl = pControl;

	FIELD *pField = &this->pFields[this->iFieldCount++];
	pField->pNode = pNode;
	pField->pControl = pControl;
	pField->uKind = uKind;
	SetFieldValue(pField);
	return pField;
}

bool PageView::FieldSize(HTMLNODE *pNode, int *pWidth, int *pHeight)
{
	if(!pNode->pControl && !this->MakeField(pNode))
	{
		return false;
	}
	*pWidth = pNode->pControl->Width();
	*pHeight = pNode->pControl->Height();
	return true;
}

//Moves the controls to their places on the page, which change with scrolling.
void PageView::PlaceFields(void)
{
	for(int iItem = 0; this->iFieldCount && iItem < this->Places.Count(); iItem++)
	{
		const LAYOUTITEM *pItem = this->Places.Item(iItem);
		if(pItem->uType == ITEM_FIELD && pItem->pNode->pControl)
		{
			pItem->pNode->pControl->SetLocation(pItem->iX - this->iScrollX, pItem->iY - this->iScrollY);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

PageView::FIELD *PageView::FieldOf(Component *pControl)
{
	for(int iField = 0; iField < this->iFieldCount; iField++)
	{
		if(this->pFields[iField].pControl == pControl)
		{
			return &this->pFields[iField];
		}
	}
	return NULL;
}

void PageView::OnFieldClick(Component *pSender)
{
	FIELD *pField = this->FieldOf(pSender);
	if(!pField || !pField->pNode->pForm)
	{
		return;
	}
	if(pField->uKind == FIELD_SUBMIT)
	{
		this->Submit(pField->pNode->pForm, pField->pNode);
	}
	else if(pField->uKind == FIELD_RESET)
	{
		for(int iField = 0; iField < this->iFieldCount; iField++)
		{
			if(this->pFields[iField].pNode->pForm == pField->pNode->pForm)
			{
				SetFieldValue(&this->pFields[iField]);
			}
		}
	}
}

//Like a click on the first button that sends the form.
void PageView::OnFieldEnter(Component *pSender)
{
	FIELD *pField = this->FieldOf(pSender);
	if(!pField || !pField->pNode->pForm)
	{
		return;
	}
	HTMLNODE *pButton = NULL;
	for(int iField = 0; !pButton && iField < this->iFieldCount; iField++)
	{
		const FIELD *pOther = &this->pFields[iField];
		pButton = (pOther->uKind == FIELD_SUBMIT && pOther->pNode->pForm == pField->pNode->pForm) ? pOther->pNode : NULL;
	}
	this->Submit(pField->pNode->pForm, pButton);
}

void PageView::OnRadioChanged(Component *pSender)
{
	FIELD *pField = this->FieldOf(pSender);
	if(!pField || !((CheckBox *)pField->pControl)->Checked())
	{
		return;
	}
	for(int iField = 0; iField < this->iFieldCount; iField++)
	{
		const FIELD *pOther = &this->pFields[iField];
		if(pOther != pField && pOther->uKind == FIELD_RADIO && pOther->pNode->pForm == pField->pNode->pForm
			&& strcmp(TextOf(pOther->pNode, "name"), TextOf(pField->pNode, "name")) == 0)
		{
			((CheckBox *)pOther->pControl)->SetChecked(false);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//"&name=value". bFont: the value is in the characters of the font, else it is UTF-8 from the page.
void PageView::AddValue(TextBuffer *pOut, const char *sName, const char *sValue, bool bFont)
{
	TextBuffer Name, Value;
	Charset::UTF8ToFont(&Name, sName);
	if(!bFont)
	{
		Charset::UTF8ToFont(&Value, sValue);
	}
	if(pOut->Length())
	{
		pOut->Add('&');
	}
	Url::Encode(pOut, Name.Text());
	pOut->Add('=');
	Url::Encode(pOut, bFont ? sValue : Value.Text());
}

void PageView::Submit(HTMLNODE *pForm, HTMLNODE *pButton)
{
	TextBuffer Values;
	for(HTMLNODE *pNode = this->pDocument->Root(); pNode; pNode = HtmlDocument::Next(pNode, this->pDocument->Root()))
	{
		const char *sName = TextOf(pNode, "name");
		if(pNode->pForm != pForm || !*sName || HtmlDocument::Attribute(pNode, "disabled"))
		{
			continue;
		}
		uint uKind;
		if(!KindOf(pNode, &uKind))
		{
			if(strcmpi(TextOf(pNode, "type"), "hidden") == 0)
			{
				AddValue(&Values, sName, TextOf(pNode, "value"), false);
			}
			continue;
		}
		Control *pControl = pNode->pControl;
		switch(uKind)
		{
			case FIELD_TEXT:
				AddValue(&Values, sName, pControl ? pControl->Text() : TextOf(pNode, "value"), pControl != NULL);
				break;
			case FIELD_CHECK:
			case FIELD_RADIO:
				if(pControl && ((CheckBox *)pControl)->Checked())
				{
					const char *sValue = HtmlDocument::Attribute(pNode, "value");
					AddValue(&Values, sName, sValue ? sValue : "on", false);
				}
				break;
			case FIELD_SELECT:
				if(pControl && ((ComboBox *)pControl)->SelectedIndex() >= 0)
				{
					TextBuffer Value;
					bool bFont;
					OptionValue((HTMLNODE *)((ComboBox *)pControl)->ItemTag(((ComboBox *)pControl)->SelectedIndex()), &Value, &bFont);
					AddValue(&Values, sName, Value.Text(), bFont);
				}
				break;
			case FIELD_AREA:
				if(pControl)
				{
					TextDocument *pText = ((TextEditor *)pControl)->Document();
					TextBuffer Value;
					for(int iLine = 0; iLine < pText->LineCount(); iLine++)
					{
						Value.Add(iLine ? "\n" : "");
						Value.Add(pText->LineText(iLine), pText->LineLength(iLine));
					}
					AddValue(&Values, sName, Value.Text(), true);
				}
				break;
			case FIELD_SUBMIT:
				if(pNode == pButton)
				{
					AddValue(&Values, sName, TextOf(pNode, "value"), false);
				}
				break;
		}
	}

	const char *sAction = TextOf(pForm, "action");
	char sAddress[URL_MAX];
	if(!this->ResolveLink(*sAction ? sAction : this->sUrl, sAddress))
	{
		return;
	}
	this->Post.Clear();
	if(strcmpi(TextOf(pForm, "method"), "post") == 0)
	{
		this->Post.Add(Values.Length() ? Values.Text() : "&"); //Also an empty form is a POST.
		strcpy(this->sTarget, sAddress);
	}
	else{
		//The values replace what is after the ? of the address.
		uint uLength = 0;
		while(sAddress[uLength] && sAddress[uLength] != '?' && sAddress[uLength] != '#')
		{
			uLength++;
		}
		if(uLength + Values.Length() + 2 > URL_MAX)
		{
			MessageBox::Show(this->FindForm(), "This is too much text for an address.", "Browser", MB_OK, ICON_ERROR);
			return;
		}
		memcpy(this->sTarget, sAddress, uLength);
		this->sTarget[uLength] = '?';
		strcpy(this->sTarget + uLength + 1, Values.Text());
	}
	this->LinkClicked.Raise(this);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
