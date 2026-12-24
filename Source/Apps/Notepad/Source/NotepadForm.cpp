////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _NOTEPAD_NOTEPADFORM_CPP_
#define _NOTEPAD_NOTEPADFORM_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    NotepadForm, see NotepadForm.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Application/API.h"

#include "NotepadForm.h"
#include "TOSVersion.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define WRITE_BUFFER_SIZE	32768

static const char *sKeysText =
	"Arrows, Home, End, PgUp and PgDn move, Ctrl+Left and Ctrl+Right by words, Ctrl+Home and Ctrl+End to the ends. "
	"Hold Shift to select.\n"
	"\n"
	"Ctrl+X, Ctrl+C and Ctrl+V cut, copy and paste. Shift+Del, Ctrl+Ins and Shift+Ins do it too. "
	"Ctrl+Z undoes, Ctrl+Y redoes. Tab and Shift+Tab indent the selected lines. Ins switches between inserting and "
	"overwriting.\n"
	"\n"
	"Ctrl+F finds, F3 finds the next, Ctrl+H replaces, Ctrl+G goes to a line. Ctrl+N, Ctrl+O and Ctrl+S: new, open "
	"and save.\n"
	"\n"
	"Alt and the underlined letter opens a menu, so does F10. A double click selects a word.";

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

NotepadForm::NotepadForm(void)
{
	this->sPath[0] = '\0';
	this->sFind[0] = '\0';
	this->sReplace[0] = '\0';
	this->bWasModified = false;
	this->SetSize(720, 520);
	this->SetMinimumSize(360, 240);

	ContextMenu *pFile = this->Menu.Add("&File");
	pFile->Add("&New", this, &NotepadForm::OnNew)->SetShortcut(KEY_N, KEYMOD_CTRL);
	pFile->Add("&Open...", this, &NotepadForm::OnOpen)->SetShortcut(KEY_O, KEYMOD_CTRL);
	pFile->Add("&Save", this, &NotepadForm::OnSave)->SetShortcut(KEY_S, KEYMOD_CTRL);
	pFile->Add("Save &as...", this, &NotepadForm::OnSaveAs);
	pFile->AddSeparator();
	pFile->Add("E&xit", this, &NotepadForm::OnExit);

	ContextMenu *pEdit = this->Menu.Add("&Edit");
	pEdit->Opening.Add(this, &NotepadForm::OnEditOpening);
	this->UndoItem = pEdit->Add("&Undo", this, &NotepadForm::OnUndo);
	this->UndoItem->SetShortcut(KEY_Z, KEYMOD_CTRL);
	this->RedoItem = pEdit->Add("&Redo", this, &NotepadForm::OnRedo);
	this->RedoItem->SetShortcut(KEY_Y, KEYMOD_CTRL);
	pEdit->AddSeparator();
	this->CutItem = pEdit->Add("Cu&t", this, &NotepadForm::OnCut);
	this->CutItem->SetShortcut(KEY_X, KEYMOD_CTRL);
	this->CopyItem = pEdit->Add("&Copy", this, &NotepadForm::OnCopy);
	this->CopyItem->SetShortcut(KEY_C, KEYMOD_CTRL);
	this->PasteItem = pEdit->Add("&Paste", this, &NotepadForm::OnPaste);
	this->PasteItem->SetShortcut(KEY_V, KEYMOD_CTRL);
	pEdit->Add("&Delete", this, &NotepadForm::OnDelete);
	pEdit->AddSeparator();
	pEdit->Add("Select &all", this, &NotepadForm::OnSelectAll)->SetShortcut(KEY_A, KEYMOD_CTRL);

	ContextMenu *pSearch = this->Menu.Add("&Search");
	pSearch->Add("&Find...", this, &NotepadForm::OnFind)->SetShortcut(KEY_F, KEYMOD_CTRL);
	pSearch->Add("Find &next", this, &NotepadForm::OnFindNext)->SetShortcut(KEY_F3, 0);
	pSearch->Add("&Replace all...", this, &NotepadForm::OnReplace)->SetShortcut(KEY_H, KEYMOD_CTRL);
	pSearch->AddSeparator();
	pSearch->Add("&Go to line...", this, &NotepadForm::OnGoTo)->SetShortcut(KEY_G, KEYMOD_CTRL);

	ContextMenu *pView = this->Menu.Add("&View");
	this->LineNumbersItem = pView->Add("&Line numbers", this, &NotepadForm::OnLineNumbers);
	this->LineNumbersItem->SetShortcut(KEY_L, KEYMOD_CTRL);
	pView->AddSeparator();
	pView->Add("&Font...", this, &NotepadForm::OnFont);

	ContextMenu *pHelp = this->Menu.Add("&Help");
	pHelp->Add("&Keys", this, &NotepadForm::OnKeys)->SetShortcut(KEY_F1, 0);
	pHelp->AddSeparator();
	pHelp->Add("&About " TOS_APP_NAME, this, &NotepadForm::OnAbout);
	this->SetMainMenu(&this->Menu);

	this->iPositionPanel = this->Status.AddPanel(150);
	this->iModePanel = this->Status.AddPanel(40);
	this->SetStatusBar(&this->Status);

	this->TextMenu.Opening.Add(this, &NotepadForm::OnEditOpening);
	this->TextCutItem = this->TextMenu.Add("Cu&t", this, &NotepadForm::OnCut);
	this->TextCopyItem = this->TextMenu.Add("&Copy", this, &NotepadForm::OnCopy);
	this->TextPasteItem = this->TextMenu.Add("&Paste", this, &NotepadForm::OnPaste);
	this->TextMenu.AddSeparator();
	this->TextMenu.Add("Select &all", this, &NotepadForm::OnSelectAll);

	const Rect rContent = this->ContentRect();
	this->Editor.SetBounds(rContent.iX, rContent.iY, rContent.iWidth, rContent.iHeight);
	this->Editor.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT | ANCHOR_BOTTOM);
	this->Editor.SetContextMenu(&this->TextMenu);
	this->Editor.CursorMoved.Add(this, &NotepadForm::OnCursorMoved);
	this->Editor.Changed.Add(this, &NotepadForm::OnChanged);
	this->Add(&this->Editor);
	this->LoadFont();
	this->Editor.Focus();

	this->UpdateTitle();
	this->OnCursorMoved(this);
}

void NotepadForm::Start(const char *sPath)
{
	char sFull[APPLICATION_MAX_PATH];
	if(sPath[0] && FullPath(sPath, sFull))
	{
		this->LoadFile(sFull, true);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The title and the status bar:

const char *NotepadForm::FileName(void)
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

void NotepadForm::UpdateTitle(void)
{
	char sTitle[FILE_MAX_NAME + 16];
	this->bWasModified = this->Editor.IsModified();
	snprintf(sTitle, sizeof(sTitle), "%s%s - Notepad", this->bWasModified ? "*" : "", this->FileName());
	this->SetText(sTitle);
}

void NotepadForm::SetStatus(const char *sText)
{
	this->Status.SetText(sText);
}

void NotepadForm::Error(const char *sCaption, const char *sText)
{
	MessageBox::Show(this, sText, sCaption, MB_OK, ICON_ERROR);
}

void NotepadForm::OnCursorMoved(Component *pSender)
{
	const TEXTPOS Cursor = this->Editor.CursorPosition();
	char sText[48];
	snprintf(sText, sizeof(sText), "Ln %d, Col %d", Cursor.iLine + 1, Cursor.iColumn + 1);
	this->Status.SetPanelText(this->iPositionPanel, sText);
	this->Status.SetPanelText(this->iModePanel, this->Editor.Overwrite() ? "OVR" : "INS");
}

void NotepadForm::OnChanged(Component *pSender)
{
	if(this->Editor.IsModified() != this->bWasModified)
	{
		this->UpdateTitle();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Files:

bool NotepadForm::OnClosing(void)
{
	return this->AskToSave();
}

bool NotepadForm::AskToSave(void)
{
	if(!this->Editor.IsModified())
	{
		return true;
	}
	char sText[FILE_MAX_NAME + 48];
	snprintf(sText, sizeof(sText), "Save the changes to %s?", this->FileName());
	switch(MessageBox::Show(this, sText, "Notepad", MB_YESNOCANCEL, ICON_QUESTION))
	{
		case DIALOG_YES:	return this->sPath[0] ? this->SaveFile(this->sPath) : this->SaveAs();
		case DIALOG_NO:		return true;
		default:			return false;
	}
}

bool NotepadForm::LoadFile(const char *sPath, bool bNewIfMissing)
{
	char sText[APPLICATION_MAX_PATH + 96];
	SYSFILEINFO Info;
	if(!FileSystem::GetFileInfo(sPath, &Info))
	{
		if(bNewIfMissing)
		{
			//A name that does not exist yet is a new file, saved there.
			this->Editor.LoadText("", 0);
			strcpy(this->sPath, sPath);
			this->UpdateTitle();
			this->SetStatus("A new file.");
			return true;
		}
		snprintf(sText, sizeof(sText), "%s could not be opened: %s.", sPath, FileSystem::LastErrorText());
		this->Error("Open", sText);
		return false;
	}
	if(Info.uAttributes & FILEATTRIB_DIRECTORY)
	{
		snprintf(sText, sizeof(sText), "%s is a directory.", sPath);
		this->Error("Open", sText);
		return false;
	}
	if(Info.uSize > NOTEPAD_MAX_FILE_SIZE)
	{
		snprintf(sText, sizeof(sText), "%s is too large, Notepad opens files up to %d MB.", sPath, NOTEPAD_MAX_FILE_SIZE / (1024 * 1024));
		this->Error("Open", sText);
		return false;
	}

	char *pBuffer = (char *)malloc(Info.uSize + 1);
	File Input;
	uint uRead = 0;
	if(pBuffer && Input.Open(sPath, FILE_READ))
	{
		while(uRead < Info.uSize)
		{
			const uint uBytes = Input.Read(pBuffer + uRead, (uint)(Info.uSize - uRead));
			if(uBytes == 0 || uBytes == FILE_ERROR)
			{
				break;
			}
			uRead += uBytes;
		}
		Input.Close();
	}

	bool bOK = false;
	if(!pBuffer)
	{
		this->Error("Open", "There is not enough memory for this file.");
	}
	else if(uRead != Info.uSize)
	{
		snprintf(sText, sizeof(sText), "%s could not be read: %s.", sPath, FileSystem::LastErrorText());
		this->Error("Open", sText);
	}
	else if(!this->Editor.LoadText(pBuffer, (int)Info.uSize))
	{
		this->sPath[0] = '\0';
		this->Error("Open", "There is not enough memory for this file.");
	}
	else{
		strcpy(this->sPath, sPath);
		snprintf(sText, sizeof(sText), "%d lines.", this->Editor.Document()->LineCount());
		this->SetStatus(sText);
		bOK = true;
	}
	free(pBuffer);
	this->UpdateTitle();
	return bOK;
}

//Writes all lines, with the line breaks that the file had.
bool NotepadForm::SaveFile(const char *sPath)
{
	char sText[APPLICATION_MAX_PATH + 96];
	TextDocument *pDoc = this->Editor.Document();
	char *pBuffer = (char *)malloc(WRITE_BUFFER_SIZE);
	if(!pBuffer)
	{
		this->Error("Save", "There is not enough memory to save.");
		return false;
	}
	File Output(sPath, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE);
	if(!Output.IsOpen())
	{
		free(pBuffer);
		snprintf(sText, sizeof(sText), "%s could not be saved: %s.", sPath, FileSystem::LastErrorText());
		this->Error("Save", sText);
		return false;
	}

	const char *sBreak = pDoc->UsesCRLF() ? "\r\n" : "\n";
	const int iBreak = strlen(sBreak);
	bool bOK = true;
	uint uTotal = 0;
	int iUsed = 0;
	for(int iLine = 0; iLine < pDoc->LineCount() && bOK; iLine++)
	{
		//Each line, and then its line break, in parts that fit the buffer.
		for(int iPart = 0; iPart < 2 && bOK; iPart++)
		{
			const char *pText = (iPart == 0) ? pDoc->LineText(iLine) : sBreak;
			int iLength = (iPart == 0) ? pDoc->LineLength(iLine) : (iLine < pDoc->LineCount() - 1) ? iBreak : 0;
			while(iLength > 0 && bOK)
			{
				const int iCopy = (iLength < WRITE_BUFFER_SIZE - iUsed) ? iLength : WRITE_BUFFER_SIZE - iUsed;
				memcpy(pBuffer + iUsed, pText, iCopy);
				iUsed += iCopy;
				pText += iCopy;
				iLength -= iCopy;
				if(iUsed == WRITE_BUFFER_SIZE)
				{
					bOK = Output.Write(pBuffer, iUsed) == (uint)iUsed;
					uTotal += iUsed;
					iUsed = 0;
				}
			}
		}
	}
	if(bOK && iUsed > 0)
	{
		bOK = Output.Write(pBuffer, iUsed) == (uint)iUsed;
		uTotal += iUsed;
	}
	Output.Close();
	free(pBuffer);

	if(!bOK)
	{
		snprintf(sText, sizeof(sText), "%s could not be saved completely: %s.", sPath, FileSystem::LastErrorText());
		this->Error("Save", sText);
		return false;
	}
	if(this->sPath != sPath)
	{
		strcpy(this->sPath, sPath);
	}
	this->Editor.SetSaved();
	this->UpdateTitle();
	snprintf(sText, sizeof(sText), "Saved %s, %u bytes.", this->FileName(), uTotal);
	this->SetStatus(sText);
	return true;
}

bool NotepadForm::SaveAs(void)
{
	SaveFileDialog Dialog;
	if(this->sPath[0])
	{
		char sDirectory[APPLICATION_MAX_PATH];
		strcpy(sDirectory, this->sPath);
		char *pLast = NULL;
		for(char *pPos = sDirectory; *pPos; pPos++)
		{
			pLast = (*pPos == '\\') ? pPos : pLast;
		}
		if(pLast)
		{
			pLast[1] = '\0';
			Dialog.SetDirectory(sDirectory);
		}
	}
	Dialog.SetFileName(this->sPath[0] ? this->FileName() : "Untitled.txt");
	if(Dialog.ShowDialog(this) != DIALOG_OK)
	{
		return false;
	}
	return this->SaveFile(Dialog.FileName()); //The dialog asked before replacing a file.
}

void NotepadForm::OnNew(Component *pSender)
{
	if(this->AskToSave())
	{
		this->Editor.LoadText("", 0);
		this->sPath[0] = '\0';
		this->UpdateTitle();
		this->SetStatus("A new file.");
	}
}

void NotepadForm::OnOpen(Component *pSender)
{
	if(!this->AskToSave())
	{
		return;
	}
	OpenFileDialog Dialog;
	if(Dialog.ShowDialog(this) == DIALOG_OK)
	{
		this->LoadFile(Dialog.FileName(), false);
	}
}

void NotepadForm::OnSave(Component *pSender)
{
	if(this->sPath[0])
	{
		this->SaveFile(this->sPath);
	}
	else{
		this->SaveAs();
	}
}

void NotepadForm::OnSaveAs(Component *pSender)
{
	this->SaveAs();
}

void NotepadForm::OnExit(Component *pSender)
{
	this->Close();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Edit:

void NotepadForm::OnEditOpening(Component *pSender)
{
	const bool bSelection = this->Editor.HasSelection();
	this->UndoItem->SetEnabled(this->Editor.CanUndo());
	this->RedoItem->SetEnabled(this->Editor.CanRedo());
	this->CutItem->SetEnabled(bSelection);
	this->CopyItem->SetEnabled(bSelection);
	this->PasteItem->SetEnabled(TextEditor::CanPaste());
	this->TextCutItem->SetEnabled(bSelection);
	this->TextCopyItem->SetEnabled(bSelection);
	this->TextPasteItem->SetEnabled(TextEditor::CanPaste());
}

void NotepadForm::OnUndo(Component *pSender)
{
	this->Editor.Undo();
}

void NotepadForm::OnRedo(Component *pSender)
{
	this->Editor.Redo();
}

void NotepadForm::OnCut(Component *pSender)
{
	this->Editor.Cut();
}

void NotepadForm::OnCopy(Component *pSender)
{
	this->Editor.Copy();
	if(this->Editor.HasSelection())
	{
		this->SetStatus("Copied.");
	}
}

void NotepadForm::OnPaste(Component *pSender)
{
	this->Editor.Paste();
}

void NotepadForm::OnDelete(Component *pSender)
{
	this->Editor.Delete();
}

void NotepadForm::OnSelectAll(Component *pSender)
{
	this->Editor.SelectAll();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Search:

void NotepadForm::Find(bool bAsk)
{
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
		char sText[NOTEPAD_MAX_FIND + 32];
		snprintf(sText, sizeof(sText), "\"%s\" was not found.", this->sFind);
		MessageBox::Show(this, sText, "Find", MB_OK, ICON_INFORMATION);
		return;
	}
	this->SetStatus(bWrapped ? "Found it after starting again at the top." : "");
}

void NotepadForm::OnFind(Component *pSender)
{
	this->Find(true);
}

void NotepadForm::OnFindNext(Component *pSender)
{
	this->Find(this->sFind[0] == '\0');
}

void NotepadForm::OnReplace(Component *pSender)
{
	if(!InputBox::Show(this, "Replace all", "Find what:", this->sFind, sizeof(this->sFind)) || this->sFind[0] == '\0'
		|| !InputBox::Show(this, "Replace all", "Replace it with:", this->sReplace, sizeof(this->sReplace)))
	{
		return;
	}
	const int iCount = this->Editor.ReplaceAll(this->sFind, this->sReplace);
	char sText[64];
	snprintf(sText, sizeof(sText), (iCount == 1) ? "Replaced %d time, Ctrl+Z undoes it." : "Replaced %d times, Ctrl+Z undoes it.",
		iCount);
	this->SetStatus(sText);
}

void NotepadForm::OnGoTo(Component *pSender)
{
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

void NotepadForm::OnLineNumbers(Component *pSender)
{
	this->Editor.SetLineNumbers(!this->Editor.LineNumbers());
	this->LineNumbersItem->SetChecked(this->Editor.LineNumbers());
}

//The font of the last time. The one of the BIOS when there was none, or when it is not there anymore.
void NotepadForm::LoadFont(void)
{
	AppSettings Saved(TOS_APP_NAME);
	this->Editor.SetFont(Font::Get(Saved.GetText("font"), Saved.Get("font_size"), Saved.Get("font_bold") != 0));
}

void NotepadForm::OnFont(Component *pSender)
{
	FontDialog *pDialog = new FontDialog();
	pDialog->SetFixedWidthOnly(true);
	pDialog->SetSelectedFont(this->Editor.TextFont());
	if(pDialog->ShowDialog(this) == DIALOG_OK)
	{
		const Font *pFont = pDialog->SelectedFont();
		this->Editor.SetFont(pFont);
		AppSettings Saved(TOS_APP_NAME);
		Saved.SetText("font", pFont ? pFont->Name() : "");
		Saved.Set("font_size", pFont ? pFont->Size() : 0);
		Saved.Set("font_bold", (pFont && pFont->IsBold()) ? 1 : 0);
		if(!Saved.Save())
		{
			this->SetStatus("The font could not be saved for the next time.");
		}
	}
	delete pDialog;
}

void NotepadForm::OnKeys(Component *pSender)
{
	MessageBox::Show(this, sKeysText, "Keys", MB_OK, ICON_INFORMATION);
}

void NotepadForm::OnAbout(Component *pSender)
{
	char sVerBlurb[255];
	char sVerTitle[255];

	snprintf(sVerBlurb, sizeof(sVerBlurb), "%s v%s by %s\n\n%s", TOS_APP_NAME, TOS_APP_VERSION, TOS_APP_COMPANY, TOS_APP_DESCRIPTION);
	snprintf(sVerTitle, sizeof(sVerTitle), "About %s", TOS_APP_NAME);

	MessageBox::Show(this, sVerBlurb, sVerTitle, MB_OK, ICON_INFORMATION);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
