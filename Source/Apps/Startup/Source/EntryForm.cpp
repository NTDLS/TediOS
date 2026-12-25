////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _STARTUP_ENTRYFORM_CPP_
#define _STARTUP_ENTRYFORM_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of EntryForm.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Forms/FileDialog.h"

#include "EntryForm.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MARGIN			12
#define FORM_WIDTH		460
#define FORM_HEIGHT		314
#define INNER_WIDTH		(FORM_WIDTH - 2 * MARGIN)
#define BOX_HEIGHT		24
#define BUTTON_WIDTH	90
#define BUTTON_HEIGHT	26
#define ROW_STEP		50		//From one text box with its label to the next.
#define MAX_ARGUMENTS	2000

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

EntryForm::EntryForm(const char *sTitle, StartupEntry *pEntry)
{
	this->pEntry = pEntry;
	this->SetText(sTitle);
	this->SetBorderStyle(FORMBORDER_FIXED);
	this->SetClientSize(FORM_WIDTH, FORM_HEIGHT);
	this->SetCanMinimize(false);
	this->SetCanMaximize(false);
	this->SetShowInTaskbar(false);

	int iTop = MARGIN;
	this->AddText(&this->ApplicationLabel, "Application, its name or its path:", &this->ApplicationBox, pEntry->sApplication, APPLICATION_MAX_PATH - 1,
		iTop, INNER_WIDTH - BUTTON_WIDTH - 8);
	this->AddButton(&this->Browse, "&Browse...", FORM_WIDTH - MARGIN - BUTTON_WIDTH, iTop + 17);
	this->Browse.Click.Add(this, &EntryForm::OnBrowse);
	iTop += ROW_STEP;
	this->AddText(&this->ArgumentsLabel, "Arguments:", &this->ArgumentsBox, pEntry->Arguments(), MAX_ARGUMENTS, iTop, INNER_WIDTH);
	iTop += ROW_STEP;
	this->AddText(&this->NameLabel, "Name in the list:", &this->NameBox, pEntry->sName, STARTUPFILE_NAME_SIZE - 1, iTop, INNER_WIDTH);
	iTop += ROW_STEP;
	this->AddText(&this->DirectoryLabel, "Directory to start in:", &this->DirectoryBox, pEntry->sDirectory, APPLICATION_MAX_PATH - 1, iTop, INNER_WIDTH);
	iTop += ROW_STEP;
	this->AddCheck(&this->EnabledBox, "Enabled", pEntry->bEnabled, iTop);
	this->AddCheck(&this->WaitBox, "Wait until it has exited before the next one starts", pEntry->bWait, iTop + 24);

	const int iButtons = FORM_HEIGHT - MARGIN - BUTTON_HEIGHT;
	this->AddButton(&this->Ok, "OK", FORM_WIDTH - 2 * (MARGIN + BUTTON_WIDTH), iButtons);
	this->AddButton(&this->Cancel, "Cancel", FORM_WIDTH - MARGIN - BUTTON_WIDTH, iButtons);
	this->Ok.Click.Add(this, &EntryForm::OnOk);
	this->Cancel.SetDialogResult(DIALOG_CANCEL);
	this->SetAcceptButton(&this->Ok);
	this->SetCancelButton(&this->Cancel);
	this->ApplicationBox.Focus();
}

void EntryForm::AddText(Label *pLabel, const char *sLabel, TextBox *pBox, const char *sText, uint uMaxLength, int iTop, int iWidth)
{
	pLabel->SetText(sLabel);
	pLabel->SetLocation(MARGIN, iTop);
	this->Add(pLabel);
	pBox->SetMaxLength(uMaxLength);
	pBox->SetBounds(MARGIN, iTop + 18, iWidth, BOX_HEIGHT);
	pBox->SetText(sText);
	this->Add(pBox);
}

void EntryForm::AddCheck(CheckBox *pBox, const char *sText, bool bChecked, int iTop)
{
	pBox->SetText(sText);
	pBox->SetLocation(MARGIN, iTop);
	pBox->SetChecked(bChecked);
	this->Add(pBox);
}

void EntryForm::AddButton(Button *pButton, const char *sText, int iLeft, int iTop)
{
	pButton->SetText(sText);
	pButton->SetBounds(iLeft, iTop, BUTTON_WIDTH, BUTTON_HEIGHT);
	this->Add(pButton);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void EntryForm::OnBrowse(Component *pSender)
{
	OpenFileDialog *pDialog = new OpenFileDialog();
	char sPath[APPLICATION_MAX_PATH];
	if(FindInstalledApplication(this->ApplicationBox.Text(), sPath) || FindSystemFile("Apps\\Startup.bxe", sPath))
	{
		sPath[LastIndexOf(sPath, '\\')] = '\0';
		pDialog->SetDirectory(sPath);
	}
	if(pDialog->ShowDialog(this) == DIALOG_OK)
	{
		this->ApplicationBox.SetText(pDialog->FileName());
	}
	delete pDialog;
}

bool EntryForm::Warn(const char *sText, TextBox *pBox)
{
	MessageBox::Show(this, sText, this->Text(), MB_OK, ICON_WARNING);
	pBox->Focus();
	return false;
}

//What the shell could not start. A path on a disk that is not there now can still be right.
bool EntryForm::Check(const char *sApplication, const char *sDirectory)
{
	char sPath[APPLICATION_MAX_PATH];
	char sText[APPLICATION_MAX_PATH + 64];
	if(!sApplication[0])
	{
		return this->Warn("Type the name of an application, or choose one with Browse.", &this->ApplicationBox);
	}
	SYSFILEINFO Info;
	if(sDirectory[0] && (!FileSystem::GetFileInfo(sDirectory, &Info) || !(Info.uAttributes & FILEATTRIB_DIRECTORY)))
	{
		snprintf(sText, sizeof(sText), "There is no directory %s.", sDirectory);
		return this->Warn(sText, &this->DirectoryBox);
	}
	if(!FindInstalledApplication(sApplication, sPath) && !FindBatchFile(sApplication, sPath))
	{
		snprintf(sText, sizeof(sText), "There is no application %s. Keep it anyway?", sApplication);
		if(MessageBox::Show(this, sText, this->Text(), MB_YESNO, ICON_QUESTION) != DIALOG_YES)
		{
			this->ApplicationBox.Focus();
			return false;
		}
	}
	return true;
}

void EntryForm::OnOk(Component *pSender)
{
	const char *sApplication = this->ApplicationBox.Text();
	const char *sDirectory = this->DirectoryBox.Text();
	if(!this->Check(sApplication, sDirectory))
	{
		return;
	}
	if(!this->pEntry->SetArguments(this->ArgumentsBox.Text()))
	{
		this->Warn("There is not enough memory.", &this->ArgumentsBox);
		return;
	}
	CopyText(this->pEntry->sApplication, sizeof(this->pEntry->sApplication), sApplication);
	CopyText(this->pEntry->sDirectory, sizeof(this->pEntry->sDirectory), sDirectory);
	CopyText(this->pEntry->sName, sizeof(this->pEntry->sName), this->NameBox.Text());
	this->pEntry->FillName();
	this->pEntry->bEnabled = this->EnabledBox.Checked();
	this->pEntry->bWait = this->WaitBox.Checked();
	this->SetDialogResult(DIALOG_OK);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
