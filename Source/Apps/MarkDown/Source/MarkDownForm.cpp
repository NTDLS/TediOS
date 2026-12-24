////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MARKDOWN_MARKDOWNFORM_CPP_
#define _MARKDOWN_MARKDOWNFORM_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    MarkDownForm, see MarkDownForm.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Application/API.h"
#include "../../../Common/Associations/OpenWith.h"

#include "MarkDownForm.h"
#include "TOSVersion.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TAB_EDIT		0
#define TAB_PREVIEW		1
#define TABS_TOP		4		//Between the menu and the tabs.

static const char *sKeysText =
	"Ctrl+E displays the editor, Ctrl+P the preview.\n"
	"\n"
	"In the preview: the arrows, PgUp, PgDn, Space, Home and End scroll. A click on a link opens it.\n"
	"\n"
	"In the editor: Ctrl+X, Ctrl+C and Ctrl+V cut, copy and paste. Ctrl+Z undoes, Ctrl+Y redoes. Tab and Shift+Tab indent the selected "
	"lines.\n"
	"\n"
	"Ctrl+F finds, F3 finds the next, Ctrl+H replaces, Ctrl+G goes to a line. Ctrl+N, Ctrl+O and Ctrl+S: new, open and save.";

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

MarkDownForm::MarkDownForm(void)
{
	this->sPath[0] = '\0';
	this->sFind[0] = '\0';
	this->sReplace[0] = '\0';
	this->bWasModified = false;
	this->SetSize(780, 560);
	this->SetMinimumSize(360, 240);

	ContextMenu *pFile = this->Menu.Add("&File");
	pFile->Add("&New", this, &MarkDownForm::OnNew)->SetShortcut(KEY_N, KEYMOD_CTRL);
	pFile->Add("&Open...", this, &MarkDownForm::OnOpen)->SetShortcut(KEY_O, KEYMOD_CTRL);
	pFile->Add("&Save", this, &MarkDownForm::OnSave)->SetShortcut(KEY_S, KEYMOD_CTRL);
	pFile->Add("Save &as...", this, &MarkDownForm::OnSaveAs);
	pFile->AddSeparator();
	pFile->Add("E&xit", this, &MarkDownForm::OnExit);

	ContextMenu *pEdit = this->Menu.Add("&Edit");
	pEdit->Opening.Add(this, &MarkDownForm::OnEditOpening);
	this->UndoItem = pEdit->Add("&Undo", this, &MarkDownForm::OnUndo);
	this->UndoItem->SetShortcut(KEY_Z, KEYMOD_CTRL);
	this->RedoItem = pEdit->Add("&Redo", this, &MarkDownForm::OnRedo);
	this->RedoItem->SetShortcut(KEY_Y, KEYMOD_CTRL);
	pEdit->AddSeparator();
	this->CutItem = pEdit->Add("Cu&t", this, &MarkDownForm::OnCut);
	this->CutItem->SetShortcut(KEY_X, KEYMOD_CTRL);
	this->CopyItem = pEdit->Add("&Copy", this, &MarkDownForm::OnCopy);
	this->CopyItem->SetShortcut(KEY_C, KEYMOD_CTRL);
	this->PasteItem = pEdit->Add("&Paste", this, &MarkDownForm::OnPaste);
	this->PasteItem->SetShortcut(KEY_V, KEYMOD_CTRL);
	pEdit->AddSeparator();
	this->SelectAllItem = pEdit->Add("Select &all", this, &MarkDownForm::OnSelectAll);
	this->SelectAllItem->SetShortcut(KEY_A, KEYMOD_CTRL);

	ContextMenu *pSearch = this->Menu.Add("&Search");
	pSearch->Add("&Find...", this, &MarkDownForm::OnFind)->SetShortcut(KEY_F, KEYMOD_CTRL);
	pSearch->Add("Find &next", this, &MarkDownForm::OnFindNext)->SetShortcut(KEY_F3, 0);
	pSearch->Add("&Replace all...", this, &MarkDownForm::OnReplace)->SetShortcut(KEY_H, KEYMOD_CTRL);
	pSearch->AddSeparator();
	pSearch->Add("&Go to line...", this, &MarkDownForm::OnGoTo)->SetShortcut(KEY_G, KEYMOD_CTRL);

	ContextMenu *pView = this->Menu.Add("&View");
	this->EditItem = pView->Add("&Edit", this, &MarkDownForm::OnShowEdit);
	this->EditItem->SetShortcut(KEY_E, KEYMOD_CTRL);
	this->EditItem->SetChecked(true);
	this->PreviewItem = pView->Add("&Preview", this, &MarkDownForm::OnShowPreview);
	this->PreviewItem->SetShortcut(KEY_P, KEYMOD_CTRL);

	ContextMenu *pHelp = this->Menu.Add("&Help");
	pHelp->Add("&Keys", this, &MarkDownForm::OnKeys)->SetShortcut(KEY_F1, 0);
	pHelp->AddSeparator();
	pHelp->Add("&About " TOS_APP_NAME, this, &MarkDownForm::OnAbout);
	this->SetMainMenu(&this->Menu);

	this->iPositionPanel = this->Status.AddPanel(150);
	this->SetStatusBar(&this->Status);

	this->TextMenu.Opening.Add(this, &MarkDownForm::OnEditOpening);
	this->TextCutItem = this->TextMenu.Add("Cu&t", this, &MarkDownForm::OnCut);
	this->TextCopyItem = this->TextMenu.Add("&Copy", this, &MarkDownForm::OnCopy);
	this->TextPasteItem = this->TextMenu.Add("&Paste", this, &MarkDownForm::OnPaste);
	this->TextMenu.AddSeparator();
	this->TextMenu.Add("Select &all", this, &MarkDownForm::OnSelectAll);

	const Rect rContent = this->ContentRect();
	const int iTop = rContent.iY + TABS_TOP + TABSTRIP_HEIGHT;
	this->Tabs.Add("Edit");
	this->Tabs.Add("Preview");
	this->Tabs.SetBounds(rContent.iX, rContent.iY + TABS_TOP, rContent.iWidth, TABSTRIP_HEIGHT);
	this->Tabs.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT);
	this->Tabs.SelectedIndexChanged.Add(this, &MarkDownForm::OnTab);
	this->Add(&this->Tabs);

	this->Editor.SetBounds(rContent.iX, iTop, rContent.iWidth, rContent.Bottom() - iTop);
	this->Editor.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT | ANCHOR_BOTTOM);
	this->Editor.SetHighlighter(&this->Colors);
	this->Editor.SetLineNumbers(true);
	this->Editor.SetContextMenu(&this->TextMenu);
	this->Editor.CursorMoved.Add(this, &MarkDownForm::OnCursorMoved);
	this->Editor.Changed.Add(this, &MarkDownForm::OnChanged);
	this->Add(&this->Editor);

	this->View.SetBounds(rContent.iX, iTop, rContent.iWidth, rContent.Bottom() - iTop);
	this->View.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT | ANCHOR_BOTTOM);
	this->View.SetVisible(false);
	this->View.LinkClicked.Add(this, &MarkDownForm::OnLink);
	this->View.LinkChanged.Add(this, &MarkDownForm::OnLinkChanged);
	this->Add(&this->View);
	this->Editor.Focus();

	this->UpdateTitle();
	this->OnCursorMoved(this);
}

void MarkDownForm::Start(const char *sPath)
{
	char sFull[APPLICATION_MAX_PATH];
	if(sPath[0] && FullPath(sPath, sFull))
	{
		this->LoadFile(sFull, true);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The tabs:

void MarkDownForm::ShowTab(int iTab)
{
	this->Tabs.SetSelectedIndex(iTab); //Raises OnTab() when it is another one.
}

void MarkDownForm::OnTab(Component *pSender)
{
	const bool bPreview = this->Previewing();
	const bool bTabs = this->Tabs.Focused(); //The arrow keys can go on there.
	if(bPreview)
	{
		this->UpdatePreview();
	}
	this->Editor.SetVisible(!bPreview);
	this->View.SetVisible(bPreview);
	this->EditItem->SetChecked(!bPreview);
	this->PreviewItem->SetChecked(bPreview);
	this->Status.SetText("");
	this->OnCursorMoved(this);
	if(!bTabs)
	{
		if(bPreview)
		{
			this->View.Focus();
		}
		else{
			this->Editor.Focus();
		}
	}
}

//The text of the editor, also when it is not saved.
void MarkDownForm::UpdatePreview(void)
{
	TextDocument *pDoc = this->Editor.Document();
	TEXTPOS Start;
	TEXTPOS End;
	Start.iLine = Start.iColumn = 0;
	End.iLine = pDoc->LineCount() - 1;
	End.iColumn = pDoc->LineLength(End.iLine);
	int iLength = 0;
	char *pText = pDoc->GetText(Start, End, &iLength);
	char sDirectory[APPLICATION_MAX_PATH];
	this->GetDirectory(sDirectory);
	if(!this->View.SetMarkdown(pText ? pText : "", pText ? iLength : 0, sDirectory) || !pText)
	{
		this->Error("Preview", "There is not enough memory for the preview.");
	}
	free(pText);
}

//The directory that the addresses in the text start from: the one of the file.
void MarkDownForm::GetDirectory(char *sOut)
{
	strcpy(sOut, this->sPath[0] ? this->sPath : GetCurrentDirectory());
	const int iLast = this->sPath[0] ? LastIndexOf(sOut, '\\') : -1;
	if(iLast >= 0)
	{
		sOut[iLast + 1] = '\0'; //With the "\", as "C:" is no directory.
	}
}

void MarkDownForm::OnLinkChanged(Component *pSender)
{
	this->Status.SetText(this->View.Link());
}

void MarkDownForm::Open(const char *sApplication, const char *sFile)
{
	char sArguments[APPLICATION_MAX_ARGUMENTS];
	snprintf(sArguments, sizeof(sArguments), "\"%s\"", sFile);
	uint uId;
	const uint uResult = StartApplication(sApplication, sArguments, &uId);
	if(uResult != PROCESS_EXITED)
	{
		char sText[APPLICATION_MAX_PATH + 96];
		snprintf(sText, sizeof(sText), "%s %s.", sApplication, StartErrorText(uResult));
		this->Error("Open", sText);
	}
}

//A heading of this text, a page on the web, or a file, which opens in its application like in Explore.
void MarkDownForm::OnLink(Component *pSender)
{
	char sAddress[APPLICATION_MAX_ARGUMENTS - 2];
	char sText[APPLICATION_MAX_PATH + 96];
	char sFile[APPLICATION_MAX_PATH];
	char sApplication[APPLICATION_MAX_PATH];
	char sDirectory[APPLICATION_MAX_PATH];
	SYSFILEINFO Info;
	if(strlen(this->View.Link()) >= sizeof(sAddress))
	{
		this->Error("Link", "The address is too long.");
		return;
	}
	strcpy(sAddress, this->View.Link());
	if(sAddress[0] == '#')
	{
		if(sAddress[1] == '\0')
		{
			this->View.ScrollToTop();
		}
		else if(!this->View.ScrollToHeading(sAddress + 1))
		{
			this->Status.SetText("There is no heading with this name.");
		}
		return;
	}
	if(strnicmp(sAddress, "http://", 7) == 0 || strnicmp(sAddress, "https://", 8) == 0)
	{
		//A quote would end the argument.
		if(IndexOf(sAddress, '"') < 0 && FindInstalledApplication("browser", sApplication))
		{
			this->Open(sApplication, sAddress);
			return;
		}
		this->Error("Link", "The Browser could not be started for this address.");
		return;
	}
	this->GetDirectory(sDirectory);
	if(!PathOfAddress(sAddress, sDirectory, sFile))
	{
		this->Error("Link", "MarkDown can not open this kind of address.");
		return;
	}
	if(!FileSystem::GetFileInfo(sFile, &Info))
	{
		snprintf(sText, sizeof(sText), "%s could not be opened: %s.", sFile, FileSystem::LastErrorText());
		this->Error("Link", sText);
		return;
	}
	if((Info.uAttributes & FILEATTRIB_DIRECTORY) ? FindInstalledApplication("explore", sApplication) : OpenWithDialog::Find(this, sFile, sApplication))
	{
		this->Open(sApplication, sFile);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The title and the status bar:

const char *MarkDownForm::FileName(void)
{
	if(this->sPath[0] == '\0')
	{
		return "Untitled";
	}
	const char *sName = this->sPath;
	for(const char *sPos = this->sPath; *sPos; sPos++)
	{
		if(*sPos == '\\')
		{
			sName = sPos + 1;
		}
	}
	return sName;
}

void MarkDownForm::UpdateTitle(void)
{
	char sTitle[FILE_MAX_NAME + 32];
	this->bWasModified = this->Editor.IsModified();
	snprintf(sTitle, sizeof(sTitle), "%s%s - %s", this->bWasModified ? "*" : "", this->FileName(), TOS_APP_NAME);
	this->SetText(sTitle);
}

void MarkDownForm::Error(const char *sCaption, const char *sText)
{
	MessageBox::Show(this, sText, sCaption, MB_OK, ICON_ERROR);
}

void MarkDownForm::OnCursorMoved(Component *pSender)
{
	const TEXTPOS Cursor = this->Editor.CursorPosition();
	char sText[48];
	snprintf(sText, sizeof(sText), "Ln %d, Col %d", Cursor.iLine + 1, Cursor.iColumn + 1);
	this->Status.SetPanelText(this->iPositionPanel, this->Previewing() ? "" : sText);
}

void MarkDownForm::OnChanged(Component *pSender)
{
	if(this->Editor.IsModified() != this->bWasModified)
	{
		this->UpdateTitle();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Files:

bool MarkDownForm::OnClosing(void)
{
	return this->AskToSave();
}

bool MarkDownForm::AskToSave(void)
{
	if(!this->Editor.IsModified())
	{
		return true;
	}
	char sText[FILE_MAX_NAME + 48];
	snprintf(sText, sizeof(sText), "Save the changes to %s?", this->FileName());
	switch(MessageBox::Show(this, sText, TOS_APP_NAME, MB_YESNOCANCEL, ICON_QUESTION))
	{
		case DIALOG_YES:	return this->sPath[0] ? this->SaveFile(this->sPath) : this->SaveAs();
		case DIALOG_NO:		return true;
		default:			return false;
	}
}

//A file that is there is displayed first, a new one is there to be written.
bool MarkDownForm::LoadFile(const char *sPath, bool bNewIfMissing)
{
	char sText[TEXTFILE_WHY_SIZE];
	SYSFILEINFO Info;
	const bool bNew = bNewIfMissing && !FileSystem::GetFileInfo(sPath, &Info);
	if(bNew)
	{
		this->Editor.LoadText("", 0);
	}
	else if(!TextFile::Load(&this->Editor, sPath, MARKDOWN_MAX_FILE_SIZE, sText))
	{
		if(this->Editor.Document()->LineCount() == 1 && this->Editor.Document()->LineLength(0) == 0)
		{
			this->sPath[0] = '\0'; //Without memory the text is gone: it must not replace the file that was open.
		}
		this->UpdateTitle();
		this->Error("Open", sText);
		return false;
	}
	strcpy(this->sPath, sPath);
	this->UpdateTitle();
	if(this->Previewing() && !bNew)
	{
		this->UpdatePreview();
	}
	this->ShowTab(bNew ? TAB_EDIT : TAB_PREVIEW);
	this->View.ScrollToTop();
	this->Status.SetText(bNew ? "A new file." : "");
	return true;
}

bool MarkDownForm::SaveFile(const char *sPath)
{
	char sText[TEXTFILE_WHY_SIZE];
	uint uBytes;
	if(!TextFile::Save(&this->Editor, sPath, sText, &uBytes))
	{
		this->Error("Save", sText);
		return false;
	}
	if(this->sPath != sPath)
	{
		strcpy(this->sPath, sPath);
	}
	this->UpdateTitle();
	snprintf(sText, sizeof(sText), "Saved %s, %u bytes.", this->FileName(), uBytes);
	this->Status.SetText(sText);
	return true;
}

bool MarkDownForm::SaveAs(void)
{
	SaveFileDialog Dialog;
	char sDirectory[APPLICATION_MAX_PATH];
	this->GetDirectory(sDirectory);
	if(sDirectory[0])
	{
		Dialog.SetDirectory(sDirectory);
	}
	Dialog.SetFileName(this->sPath[0] ? this->FileName() : "Untitled.md");
	if(Dialog.ShowDialog(this) != DIALOG_OK)
	{
		return false;
	}
	return this->SaveFile(Dialog.FileName()); //The dialog asked before replacing a file.
}

void MarkDownForm::OnNew(Component *pSender)
{
	if(this->AskToSave())
	{
		this->Editor.LoadText("", 0);
		this->sPath[0] = '\0';
		this->UpdateTitle();
		this->ShowTab(TAB_EDIT);
		this->Status.SetText("A new file.");
	}
}

void MarkDownForm::OnOpen(Component *pSender)
{
	if(!this->AskToSave())
	{
		return;
	}
	OpenFileDialog Dialog;
	char sDirectory[APPLICATION_MAX_PATH];
	this->GetDirectory(sDirectory);
	if(this->sPath[0])
	{
		Dialog.SetDirectory(sDirectory);
	}
	if(Dialog.ShowDialog(this) == DIALOG_OK)
	{
		this->LoadFile(Dialog.FileName(), false);
	}
}

void MarkDownForm::OnSave(Component *pSender)
{
	if(this->sPath[0])
	{
		this->SaveFile(this->sPath);
	}
	else{
		this->SaveAs();
	}
}

void MarkDownForm::OnSaveAs(Component *pSender)
{
	this->SaveAs();
}

void MarkDownForm::OnExit(Component *pSender)
{
	this->Close();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Edit. The keys of the menu also come while the preview is displayed, and must not change the text then:

void MarkDownForm::OnEditOpening(Component *pSender)
{
	const bool bEdit = !this->Previewing();
	const bool bSelection = bEdit && this->Editor.HasSelection();
	this->UndoItem->SetEnabled(bEdit && this->Editor.CanUndo());
	this->RedoItem->SetEnabled(bEdit && this->Editor.CanRedo());
	this->CutItem->SetEnabled(bSelection);
	this->CopyItem->SetEnabled(bSelection);
	this->PasteItem->SetEnabled(bEdit && TextEditor::CanPaste());
	this->SelectAllItem->SetEnabled(bEdit);
	this->TextCutItem->SetEnabled(bSelection);
	this->TextCopyItem->SetEnabled(bSelection);
	this->TextPasteItem->SetEnabled(TextEditor::CanPaste());
}

void MarkDownForm::OnUndo(Component *pSender)
{
	if(!this->Previewing())
	{
		this->Editor.Undo();
	}
}

void MarkDownForm::OnRedo(Component *pSender)
{
	if(!this->Previewing())
	{
		this->Editor.Redo();
	}
}

void MarkDownForm::OnCut(Component *pSender)
{
	if(!this->Previewing())
	{
		this->Editor.Cut();
	}
}

void MarkDownForm::OnCopy(Component *pSender)
{
	if(!this->Previewing())
	{
		this->Editor.Copy();
	}
}

void MarkDownForm::OnPaste(Component *pSender)
{
	if(!this->Previewing())
	{
		this->Editor.Paste();
	}
}

void MarkDownForm::OnSelectAll(Component *pSender)
{
	if(!this->Previewing())
	{
		this->Editor.SelectAll();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Search, always in the editor:

void MarkDownForm::Find(bool bAsk)
{
	this->ShowTab(TAB_EDIT);
	if(bAsk && !InputBox::Show(this, "Find", "Find what:", this->sFind, sizeof(this->sFind)))
	{
		return;
	}
	if(this->sFind[0] == '\0')
	{
		return;
	}
	bool bWrapped;
	if(!this->Editor.Find(this->sFind, &bWrapped))
	{
		char sText[MARKDOWN_MAX_FIND + 32];
		snprintf(sText, sizeof(sText), "\"%s\" was not found.", this->sFind);
		MessageBox::Show(this, sText, "Find", MB_OK, ICON_INFORMATION);
		return;
	}
	this->Status.SetText(bWrapped ? "Found it after starting again at the top." : "");
}

void MarkDownForm::OnFind(Component *pSender)
{
	this->Find(true);
}

void MarkDownForm::OnFindNext(Component *pSender)
{
	this->Find(this->sFind[0] == '\0');
}

void MarkDownForm::OnReplace(Component *pSender)
{
	this->ShowTab(TAB_EDIT);
	if(!InputBox::Show(this, "Replace all", "Find what:", this->sFind, sizeof(this->sFind)) || this->sFind[0] == '\0'
		|| !InputBox::Show(this, "Replace all", "Replace it with:", this->sReplace, sizeof(this->sReplace)))
	{
		return;
	}
	const int iCount = this->Editor.ReplaceAll(this->sFind, this->sReplace);
	char sText[64];
	snprintf(sText, sizeof(sText), (iCount == 1) ? "Replaced %d time, Ctrl+Z undoes it." : "Replaced %d times, Ctrl+Z undoes it.",
		iCount);
	this->Status.SetText(sText);
}

void MarkDownForm::OnGoTo(Component *pSender)
{
	this->ShowTab(TAB_EDIT);
	char sText[16];
	char sPrompt[48];
	snprintf(sText, sizeof(sText), "%d", this->Editor.CursorPosition().iLine + 1);
	snprintf(sPrompt, sizeof(sPrompt), "Line number, 1 to %d:", this->Editor.Document()->LineCount());
	if(InputBox::Show(this, "Go to line", sPrompt, sText, sizeof(sText)))
	{
		this->Editor.GoToLine(atoi(sText));
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//View and Help:

void MarkDownForm::OnShowEdit(Component *pSender)
{
	this->ShowTab(TAB_EDIT);
	this->Editor.Focus();
}

void MarkDownForm::OnShowPreview(Component *pSender)
{
	this->ShowTab(TAB_PREVIEW);
	this->View.Focus();
}

void MarkDownForm::OnKeys(Component *pSender)
{
	MessageBox::Show(this, sKeysText, "Keys", MB_OK, ICON_INFORMATION);
}

void MarkDownForm::OnAbout(Component *pSender)
{
	char sVerBlurb[255];
	char sVerTitle[255];

	snprintf(sVerBlurb, sizeof(sVerBlurb), "%s v%s by %s\n\n%s", TOS_APP_NAME, TOS_APP_VERSION, TOS_APP_COMPANY, TOS_APP_DESCRIPTION);
	snprintf(sVerTitle, sizeof(sVerTitle), "About %s", TOS_APP_NAME);

	MessageBox::Show(this, sVerBlurb, sVerTitle, MB_OK, ICON_INFORMATION);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
