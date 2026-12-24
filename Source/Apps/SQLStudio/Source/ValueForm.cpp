///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SQLSTUDIO_VALUEFORM_CPP_
#define _SQLSTUDIO_VALUEFORM_CPP_
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ValueForm, see ValueForm.h.
*/
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"

#include "ValueForm.h"

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MARGIN			10
#define BUTTON_WIDTH	90
#define BUTTON_HEIGHT	26
#define FORM_WIDTH		520
#define FORM_HEIGHT		300

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ValueForm::ValueForm(const char *sTitle, const char *sText, Highlighter *pHighlighter)
{
	this->SetText(sTitle);
	this->SetClientSize(FORM_WIDTH, FORM_HEIGHT);
	this->SetMinimumSize(240, 160);
	this->SetCanMinimize(false);
	this->SetShowInTaskbar(false);

	const int iButtonTop = FORM_HEIGHT - MARGIN - BUTTON_HEIGHT;
	this->Editor.SetBounds(MARGIN, MARGIN, FORM_WIDTH - 2 * MARGIN, iButtonTop - 2 * MARGIN);
	this->Editor.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT | ANCHOR_BOTTOM);
	this->Editor.LoadText(sText, strlen(sText));
	this->Editor.SetReadOnly(true);
	this->Editor.SetHighlighter(pHighlighter);
	this->Add(&this->Editor);

	this->CloseButton.SetText("Close");
	this->CloseButton.SetBounds(FORM_WIDTH - MARGIN - BUTTON_WIDTH, iButtonTop, BUTTON_WIDTH, BUTTON_HEIGHT);
	this->CloseButton.SetAnchor(ANCHOR_RIGHT | ANCHOR_BOTTOM);
	this->CloseButton.SetDialogResult(DIALOG_OK);
	this->Add(&this->CloseButton);
	this->SetCancelButton(&this->CloseButton);
	this->SetAcceptButton(&this->CloseButton);
	this->Editor.Focus();
}

void ValueForm::Show(Form *pOwner, const char *sTitle, const char *sText, Highlighter *pHighlighter)
{
	ValueForm *pForm = new ValueForm(sTitle, sText, pHighlighter);
	if(pForm)
	{
		pForm->ShowDialog(pOwner);
		delete pForm;
	}
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
