////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_FONTDIALOG_CPP_
#define _FORMS_FONTDIALOG_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    FontDialog, see FontDialog.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../sprintf.H"
#include "FontDialog.h"
#include "MessageBox.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CLIENT_WIDTH	420
#define CLIENT_HEIGHT	372
#define MARGIN			12
#define LIST_TOP		32
#define LIST_HEIGHT		152
#define SIZES_WIDTH		90
#define SAMPLE_HEIGHT	108
#define BUTTON_WIDTH	88
#define DEFAULT_SIZE	12

static const int gSizes[] = { 8, 9, 10, 11, 12, 14, 16, 18, 20, 24, 28, 36, 48, 72 };

#define SIZE_COUNT		((int)(sizeof(gSizes) / sizeof(gSizes[0])))

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FontSample::OnPaint(Painter *pPainter)
{
	static const char *gLines[] = { "AaBbYyZz 0123456789", "The quick brown fox (0O 1lI) {};" };
	pPainter->FillRect(0, 0, this->iWidth, this->iHeight, COLOR_CONTENT);
	const int iLine = this->pFont ? this->pFont->Height() : Painter::LineHeight();
	int iY = (this->iHeight - 2 * iLine) / 2;
	iY = (iY < 4) ? 4 : iY;
	for(int iText = 0; iText < 2; iText++, iY += iLine)
	{
		pPainter->DrawText(this->pFont, 8, iY, gLines[iText], COLOR_TEXT);
	}
	pPainter->DrawRect(0, 0, this->iWidth, this->iHeight, COLOR_BORDER);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

FontDialog::FontDialog(void)
{
	this->bFixedOnly = false;
	this->bLoading = false;
	this->bLoaded = false;
	this->pSelected = NULL;
	this->pCurrent = NULL;
	this->SetText("Font");
	this->SetBorderStyle(FORMBORDER_FIXED);
	this->SetShowInTaskbar(false);
	this->SetCanMinimize(false);
	this->SetCanMaximize(false);
	this->SetClientSize(CLIENT_WIDTH, CLIENT_HEIGHT);

	const int iSizesLeft = CLIENT_WIDTH - MARGIN - SIZES_WIDTH;
	this->FontLabel.SetText("Font:");
	this->FontLabel.SetLocation(MARGIN, MARGIN);
	this->Fonts.SetBounds(MARGIN, LIST_TOP, iSizesLeft - 2 * MARGIN, LIST_HEIGHT);
	this->Fonts.SelectedIndexChanged.Add(this, &FontDialog::OnChanged);
	this->SizeLabel.SetText("Size:");
	this->SizeLabel.SetLocation(iSizesLeft, MARGIN);
	this->Sizes.SetBounds(iSizesLeft, LIST_TOP, SIZES_WIDTH, LIST_HEIGHT);
	this->Sizes.SelectedIndexChanged.Add(this, &FontDialog::OnChanged);
	this->Bold.SetText("Bold");
	this->Bold.SetLocation(MARGIN, LIST_TOP + LIST_HEIGHT + 8);
	this->Bold.CheckedChanged.Add(this, &FontDialog::OnChanged);
	this->Sample.SetBounds(MARGIN, LIST_TOP + LIST_HEIGHT + 34, CLIENT_WIDTH - 2 * MARGIN, SAMPLE_HEIGHT);

	const int iButtonsTop = CLIENT_HEIGHT - MARGIN - 26;
	this->Ok.SetText("OK");
	this->Ok.SetLocation(CLIENT_WIDTH - MARGIN - 2 * BUTTON_WIDTH - 8, iButtonsTop);
	this->Ok.Click.Add(this, &FontDialog::OnOk);
	this->Cancel.SetText("Cancel");
	this->Cancel.SetLocation(CLIENT_WIDTH - MARGIN - BUTTON_WIDTH, iButtonsTop);
	this->Cancel.SetDialogResult(DIALOG_CANCEL);

	this->Add(&this->FontLabel);
	this->Add(&this->Fonts);
	this->Add(&this->SizeLabel);
	this->Add(&this->Sizes);
	this->Add(&this->Bold);
	this->Add(&this->Sample);
	this->Add(&this->Ok);
	this->Add(&this->Cancel);
	this->SetAcceptButton(&this->Ok);
	this->SetCancelButton(&this->Cancel);
	this->Activated.Add(this, &FontDialog::OnShown);
}

void FontDialog::OnShown(Component *pSender)
{
	if(!this->bLoaded)
	{
		this->bLoaded = true;
		this->LoadFonts();
		this->Fonts.Focus();
	}
}

void FontDialog::OnClosed(void)
{
	this->bLoaded = false;
	Form::OnClosed();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Fills the lists, and selects the font that is used now.
void FontDialog::LoadFonts(void)
{
	this->bLoading = true;
	this->Fonts.Clear();
	this->Fonts.Add("System");
	this->Fonts.SetSelectedIndex(0);
	const uint uFonts = Font::List(this->Infos, FONTDIALOG_MAX_FONTS);
	for(uint uFont = 0; uFont < uFonts; uFont++)
	{
		const FONTINFO *pInfo = &this->Infos[uFont];
		if(this->bFixedOnly && !pInfo->bFixedWidth)
		{
			continue;
		}
		const int iItem = this->Fonts.Add(pInfo->sName, (void *)pInfo);
		if(this->pSelected && strcmpi(this->pSelected->Name(), pInfo->sName) == 0)
		{
			this->Fonts.SetSelectedIndex(iItem);
		}
	}

	this->Sizes.Clear();
	const int iSelected = this->pSelected ? this->pSelected->Size() : DEFAULT_SIZE;
	for(int iSize = 0; iSize < SIZE_COUNT; iSize++)
	{
		char sSize[12];
		snprintf(sSize, sizeof(sSize), "%d", gSizes[iSize]);
		this->Sizes.Add(sSize);
		if(gSizes[iSize] <= iSelected)
		{
			this->Sizes.SetSelectedIndex(iSize);
		}
	}
	this->Bold.SetChecked(this->pSelected && this->pSelected->IsBold());
	this->bLoading = false;
	this->ShowSelection();
	this->Fonts.EnsureVisible(this->Fonts.SelectedIndex());
	this->Sizes.EnsureVisible(this->Sizes.SelectedIndex());
}

//Gets the font that the lists say, and displays the example with it. The font of the user has the size that it has.
void FontDialog::ShowSelection(void)
{
	const int iFont = this->Fonts.SelectedIndex();
	const int iSize = this->Sizes.SelectedIndex();
	const FONTINFO *pInfo = (iFont >= 0) ? (const FONTINFO *)this->Fonts.ItemTag(iFont) : NULL;
	this->Sizes.SetEnabled(pInfo != NULL);
	this->Bold.SetEnabled(pInfo && pInfo->bHasBold);
	this->pCurrent = pInfo ? Font::Get(pInfo->sName, (iSize >= 0) ? gSizes[iSize] : DEFAULT_SIZE, pInfo->bHasBold && this->Bold.Checked()) : NULL;
	this->Sample.SetFont(this->pCurrent ? this->pCurrent : this->bFixedOnly ? Painter::FixedFont() : Painter::TextFont());
}

void FontDialog::OnChanged(Component *pSender)
{
	if(!this->bLoading)
	{
		this->ShowSelection();
	}
}

void FontDialog::OnOk(Component *pSender)
{
	const int iFont = this->Fonts.SelectedIndex();
	if(!this->pCurrent && iFont >= 0 && this->Fonts.ItemTag(iFont))
	{
		MessageBox::Show(this, "This font could not be loaded.", this->Text(), MB_OK, ICON_ERROR);
		return;
	}
	this->pSelected = this->pCurrent;
	this->SetDialogResult(DIALOG_OK);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
