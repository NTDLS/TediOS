////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _VISUALDEV_MAINFORMDOCUMENTS_CPP_
#define _VISUALDEV_MAINFORMDOCUMENTS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    MainForm, see MainForm.h: the tabs, editing and finding.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/String.H"
#include "../../../../Common/sprintf.H"
#include "../../../../Common/Application/API.h"

#include "../../../ApplicationBuilder/Source/Files.h"
#include "MainForm.h"
#include "TOSVersion.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The tabs.

Document *MainForm::Current(void)
{
	const int iTab = this->Tabs.SelectedIndex();
	return (iTab >= 0 && iTab < (int)this->Documents.Count()) ? this->Documents[iTab] : NULL;
}

TextEditor *MainForm::FocusedEditor(void)
{
	OutputView *pView = this->Output.View(this->Output.Current());
	Document *pDocument = this->Current();
	return pView->Focused() ? (TextEditor *)pView : pDocument ? (TextEditor *)&pDocument->Editor : NULL;
}

int MainForm::IndexOfPath(const String &Path)
{
	for(uint uDocument = 0; uDocument < this->Documents.Count(); uDocument++)
	{
		if(this->Documents[uDocument]->Path().IsSameName(Path.Text()))
		{
			return (int)uDocument;
		}
	}
	return -1;
}

Document *MainForm::AddDocument(void)
{
	Document *pDocument = new Document();
	pDocument->Editor.SetLineNumbers(this->bLineNumbers);
	pDocument->Editor.SetBounds(0, 0, this->Empty.Width(), this->Empty.Height());
	pDocument->Editor.SetContextMenu(&this->CodeMenu);
	pDocument->Editor.CursorMoved.Add(this, &MainForm::OnCursor);
	pDocument->Editor.Changed.Add(this, &MainForm::OnChanged);
	pDocument->Editor.MarkClicked.Add(this, &MainForm::OnMarkClicked);
	pDocument->Editor.SetVisible(false);
	this->Empty.Add(&pDocument->Editor);
	this->Documents.Add(pDocument);
	const int iTab = this->Tabs.Add("");
	if(iTab == this->Tabs.SelectedIndex())
	{
		this->OnTab(this); //The first one is selected without an event.
	}
	else{
		this->Tabs.SetSelectedIndex(iTab);
	}
	return pDocument;
}

Document *MainForm::OpenDocument(const String &Path, bool bQuiet)
{
	const int iOpen = this->IndexOfPath(Path);
	if(iOpen >= 0)
	{
		this->Tabs.SetSelectedIndex(iOpen);
		(void)this->Documents[iOpen]->Editor.Focus();
		return this->Documents[iOpen];
	}
	//Checked before there is a tab for it.
	SYSFILEINFO Info;
	if(!FileSystem::GetFileInfo(Path.Text(), &Info) || (Info.uAttributes & FILEATTRIB_DIRECTORY))
	{
		if(!bQuiet)
		{
			this->ShowError(Path + " does not exist.");
		}
		return NULL;
	}
	if(this->Documents.Count() == 1 && this->Documents[0]->IsUnused())
	{
		(void)this->CloseDocument(0);
	}
	Document *pDocument = this->AddDocument();
	String Why;
	if(!pDocument->Load(Path.Text(), &Why))
	{
		(void)this->CloseDocument(this->Documents.Count() - 1);
		if(!bQuiet)
		{
			this->ShowError(Why);
		}
		return NULL;
	}
	this->MarkErrors(pDocument);
	this->ShowBreakpoints(pDocument);
	this->ShowTabText(this->Documents.Count() - 1);
	this->OnCursor(this);
	this->UpdateState();
	return pDocument;
}

void MainForm::ShowTabText(uint uDocument)
{
	Document *pDocument = this->Documents[uDocument];
	this->Tabs.SetTabText(uDocument, (pDocument->Name() + (pDocument->IsModified() ? " *" : "")).Text());
}

void MainForm::OnTab(Component *pSender)
{
	Document *pCurrent = this->Current();
	for(uint uDocument = 0; uDocument < this->Documents.Count(); uDocument++)
	{
		if(this->Documents[uDocument] != pCurrent)
		{
			this->Documents[uDocument]->Editor.SetVisible(false);
		}
	}
	if(pCurrent)
	{
		pCurrent->Editor.SetVisible(true);
		(void)pCurrent->Editor.Focus();
	}
	this->OnCursor(this);
	this->UpdateState();
}

void MainForm::OnCursor(Component *pSender)
{
	Document *pDocument = this->Current();
	char sPlace[64] = "";
	if(pDocument)
	{
		const TEXTPOS Cursor = pDocument->Editor.CursorPosition();
		//The column as it is displayed, with the tabs.
		const char *pText = pDocument->Editor.Document()->LineText(Cursor.iLine);
		int iColumn = 0;
		for(int iByte = 0; iByte < Cursor.iColumn; iByte++)
		{
			iColumn += (pText[iByte] == '\t') ? TEXTEDITOR_TAB_SIZE - iColumn % TEXTEDITOR_TAB_SIZE : 1;
		}
		snprintf(sPlace, sizeof(sPlace), "Ln %d, Col %d", Cursor.iLine + 1, iColumn + 1);
	}
	this->Status.SetPanelText(this->iPlacePanel, sPlace);
	this->Status.SetPanelText(this->iModePanel, !pDocument ? "" : pDocument->Editor.Overwrite() ? "OVR" : "INS");
}

void MainForm::OnChanged(Component *pSender)
{
	const int iTab = this->Tabs.SelectedIndex();
	if(this->Current())
	{
		this->ShowTabText(iTab);
	}
	this->OnCursor(this);
	this->UpdateState();
}

bool MainForm::SaveDocument(Document *pDocument, bool bAsk)
{
	String Path = pDocument->Path();
	if(bAsk || Path.IsEmpty())
	{
		SaveFileDialog Dialog;
		if(!Path.IsEmpty() || this->Work.IsOpen())
		{
			Dialog.SetDirectory((Path.IsEmpty() ? this->Work.Directory() : Files::Directory(Path)).Text());
		}
		Dialog.SetFileName(pDocument->Name().Text());
		if(Dialog.ShowDialog(this) != DIALOG_OK)
		{
			return false;
		}
		Path = Dialog.FileName();
		const int iOther = this->IndexOfPath(Path);
		if(iOther >= 0 && this->Documents[iOther] != pDocument)
		{
			this->ShowError(Path + " is open in another tab. Close that one first.");
			return false;
		}
	}
	String Why;
	if(!pDocument->Save(Path.Text(), &Why))
	{
		this->ShowError(Why);
		return false;
	}
	for(uint uDocument = 0; uDocument < this->Documents.Count(); uDocument++)
	{
		this->ShowTabText(uDocument);
	}
	this->UpdateState();
	return true;
}

bool MainForm::SaveAll(void)
{
	for(uint uDocument = 0; uDocument < this->Documents.Count(); uDocument++)
	{
		Document *pDocument = this->Documents[uDocument];
		if(pDocument->IsModified() && !pDocument->Path().IsEmpty() && !this->SaveDocument(pDocument, false))
		{
			return false;
		}
	}
	return true;
}

bool MainForm::AskToSave(Document *pDocument)
{
	if(!pDocument->IsModified())
	{
		return true;
	}
	const int iAnswer = MessageBox::Show(this, (String("Save the changes to ") + pDocument->Name() + "?").Text(), TOS_APP_NAME, MB_YESNOCANCEL,
		ICON_QUESTION);
	return iAnswer == DIALOG_NO || (iAnswer == DIALOG_YES && this->SaveDocument(pDocument, false));
}

bool MainForm::CloseDocument(uint uDocument)
{
	Document *pDocument = this->Documents[uDocument];
	if(!this->AskToSave(pDocument))
	{
		return false;
	}
	if(!pDocument->IsModified())
	{
		this->ReadBreakpoints(pDocument); //They are still there without the tab.
	}
	List<Document *> Rest;
	for(uint uOther = 0; uOther < this->Documents.Count(); uOther++)
	{
		if(uOther != uDocument)
		{
			Rest.Add(this->Documents[uOther]);
		}
	}
	this->Documents = Rest;
	this->Empty.Remove(&pDocument->Editor);
	delete pDocument;
	this->Tabs.Remove(uDocument); //Raises OnTab() when it was the current one.
	if(!this->Documents.Count())
	{
		this->OnTab(this);
	}
	return true;
}

bool MainForm::CloseAll(void)
{
	//All questions first: after "Cancel" nothing is closed.
	for(uint uDocument = 0; uDocument < this->Documents.Count(); uDocument++)
	{
		if(this->Documents[uDocument]->IsModified())
		{
			this->Tabs.SetSelectedIndex(uDocument);
			if(!this->AskToSave(this->Documents[uDocument]))
			{
				return false;
			}
		}
	}
	for(uint uDocument = 0; uDocument < this->Documents.Count(); uDocument++)
	{
		this->Empty.Remove(&this->Documents[uDocument]->Editor);
		delete this->Documents[uDocument];
	}
	this->Documents.Clear();
	this->Tabs.Clear();
	this->OnTab(this);
	return true;
}

void MainForm::OnCloseTab(Component *pSender)
{
	(void)this->CloseDocument(this->Tabs.ClosingIndex());
}

void MainForm::OnNew(Component *pSender)
{
	char sName[32];
	snprintf(sName, sizeof(sName), "Untitled%u", ++this->uUntitled);
	Document *pDocument = this->AddDocument();
	pDocument->SetUntitled(sName);
	this->ShowTabText(this->Documents.Count() - 1);
	this->UpdateState();
}

void MainForm::OnOpen(Component *pSender)
{
	OpenFileDialog Dialog;
	Document *pCurrent = this->Current();
	if(pCurrent && !pCurrent->Path().IsEmpty())
	{
		Dialog.SetDirectory(Files::Directory(pCurrent->Path()).Text());
	}
	else if(this->Work.IsOpen())
	{
		Dialog.SetDirectory(this->Work.Directory().Text());
	}
	if(Dialog.ShowDialog(this) == DIALOG_OK)
	{
		const String Path(Dialog.FileName());
		if(Files::Extension(Path).IsSameName(PROJECT_EXTENSION))
		{
			(void)this->OpenProject(Path);
		}
		else{
			(void)this->OpenDocument(Path);
		}
	}
}

void MainForm::OnSave(Component *pSender)
{
	if(this->Current())
	{
		(void)this->SaveDocument(this->Current(), false);
	}
}

void MainForm::OnSaveAs(Component *pSender)
{
	if(this->Current())
	{
		(void)this->SaveDocument(this->Current(), true);
	}
}

void MainForm::OnSaveAll(Component *pSender)
{
	(void)this->SaveAll();
}

void MainForm::OnClose(Component *pSender)
{
	if(this->Current())
	{
		(void)this->CloseDocument(this->Tabs.SelectedIndex());
	}
}

void MainForm::OnCloseAll(Component *pSender)
{
	(void)this->CloseAll();
}

void MainForm::OnNextTab(Component *pSender)
{
	if(this->Documents.Count())
	{
		this->Tabs.SetSelectedIndex((this->Tabs.SelectedIndex() + 1) % this->Documents.Count());
	}
}

void MainForm::OnPreviousTab(Component *pSender)
{
	if(this->Documents.Count())
	{
		this->Tabs.SetSelectedIndex((this->Tabs.SelectedIndex() + this->Documents.Count() - 1) % this->Documents.Count());
	}
}

void MainForm::OnDocumentsMenu(Component *pSender)
{
	this->pDocumentsMenu->Clear();
	for(uint uDocument = 0; uDocument < this->Documents.Count(); uDocument++)
	{
		MenuItem *pItem = this->pDocumentsMenu->Add(this->Tabs.TabText(uDocument), this, &MainForm::OnPickDocument);
		pItem->SetTag((void *)(size_t)uDocument);
		pItem->SetChecked((int)uDocument == this->Tabs.SelectedIndex());
	}
}

void MainForm::OnPickDocument(Component *pSender)
{
	this->Tabs.SetSelectedIndex((int)(size_t)((MenuItem *)pSender)->Tag());
}

//Without changes it is read again at once, otherwise the user decides.
void MainForm::CheckDisk(void)
{
	if(this->bBusy)
	{
		return;
	}
	this->bBusy = true;
	for(uint uDocument = 0; uDocument < this->Documents.Count(); uDocument++)
	{
		Document *pDocument = this->Documents[uDocument];
		if(!pDocument->ChangedOnDisk())
		{
			continue;
		}
		if(!pDocument->IsModified() || MessageBox::Show(this, (pDocument->Path()
			+ " was changed by another application.\n\nRead it again, and lose the changes that were made here?").Text(), TOS_APP_NAME, MB_YESNO,
			ICON_QUESTION) == DIALOG_YES)
		{
			String Why;
			if(!pDocument->Load(pDocument->Path().Text(), &Why))
			{
				this->ShowError(Why);
			}
			this->MarkErrors(pDocument);
			this->ShowBreakpoints(pDocument);
		}
		pDocument->Remember();
		this->ShowTabText(uDocument);
	}
	this->bBusy = false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Editing.

EditTarget *MainForm::FocusedTarget(void)
{
	return this->Values.Editor() ? this->Values.Editor() : (EditTarget *)this->FocusedEditor();
}

void MainForm::OnEditMenu(Component *pSender)
{
	TextEditor *pEditor = this->FocusedEditor();
	this->pUndoItem->SetEnabled(pEditor && !pEditor->ReadOnly() && pEditor->CanUndo());
	this->pRedoItem->SetEnabled(pEditor && !pEditor->ReadOnly() && pEditor->CanRedo());
	EditTarget *pTarget = this->FocusedTarget();
	this->pCutItem->SetEnabled(pTarget && pTarget->CanCut());
	this->pCopyItem->SetEnabled(pTarget && pTarget->CanCopy());
	this->pPasteItem->SetEnabled(pTarget && pTarget->CanPaste());
}

void MainForm::OnUndo(Component *pSender)
{
	if(this->Current())
	{
		this->Current()->Editor.Undo();
	}
}

void MainForm::OnRedo(Component *pSender)
{
	if(this->Current())
	{
		this->Current()->Editor.Redo();
	}
}

void MainForm::OnCut(Component *pSender)
{
	if(this->FocusedTarget())
	{
		this->FocusedTarget()->Cut();
	}
}

void MainForm::OnCopy(Component *pSender)
{
	if(this->FocusedTarget())
	{
		this->FocusedTarget()->Copy();
	}
}

void MainForm::OnPaste(Component *pSender)
{
	if(this->FocusedTarget() && this->FocusedTarget()->CanPaste())
	{
		this->FocusedTarget()->Paste();
	}
}

void MainForm::OnSelectAll(Component *pSender)
{
	if(this->FocusedTarget())
	{
		this->FocusedTarget()->SelectAll();
	}
}

void MainForm::OnCutLine(Component *pSender)
{
	if(this->Current())
	{
		this->Current()->Editor.CutLine();
	}
}

void MainForm::OnDeleteLine(Component *pSender)
{
	if(this->Current())
	{
		this->Current()->Editor.DeleteLine();
	}
}

void MainForm::OnUpperCase(Component *pSender)
{
	if(this->Current())
	{
		this->Current()->Editor.ChangeCase(true);
	}
}

void MainForm::OnLowerCase(Component *pSender)
{
	if(this->Current())
	{
		this->Current()->Editor.ChangeCase(false);
	}
}

void MainForm::OnBrace(Component *pSender)
{
	if(this->Current() && !this->Current()->Editor.GoToMatchingBrace())
	{
		this->ShowMessage("There is no brace here, or it has no other one.");
	}
}

void MainForm::OnBookmark(Component *pSender)
{
	if(this->Current())
	{
		this->Current()->Editor.ToggleBookmark();
	}
}

void MainForm::OnNextBookmark(Component *pSender)
{
	if(this->Current() && !this->Current()->Editor.GoToBookmark(true))
	{
		this->ShowMessage("This file has no bookmarks.");
	}
}

void MainForm::OnPreviousBookmark(Component *pSender)
{
	if(this->Current() && !this->Current()->Editor.GoToBookmark(false))
	{
		this->ShowMessage("This file has no bookmarks.");
	}
}

void MainForm::OnClearBookmarks(Component *pSender)
{
	if(this->Current())
	{
		this->Current()->Editor.ClearMarks(TEXTMARK_BOOKMARK);
	}
}

void MainForm::OnGoToLine(Component *pSender)
{
	Document *pDocument = this->Current();
	char sLine[16];
	if(!pDocument)
	{
		return;
	}
	snprintf(sLine, sizeof(sLine), "%d", pDocument->Editor.CursorPosition().iLine + 1);
	if(InputBox::Show(this, "Go to line", "Line:", sLine, sizeof(sLine)) && atoi(sLine) > 0)
	{
		pDocument->Editor.GoToLine(atoi(sLine));
	}
}

//iColumn is from 1, 0 for the start of the line.
void MainForm::GoTo(const String &Path, int iLine, int iColumn)
{
	Document *pDocument = this->OpenDocument(Path);
	if(!pDocument)
	{
		return;
	}
	pDocument->Editor.GoToLine(iLine);
	if(iColumn > 0)
	{
		TEXTPOS Place = pDocument->Editor.CursorPosition();
		Place.iColumn = iColumn - 1;
		pDocument->Editor.Select(Place, Place);
	}
	(void)pDocument->Editor.Focus();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Finding.

void MainForm::FindAgain(bool bOpposite)
{
	Document *pDocument = this->Current();
	if(!pDocument)
	{
		return;
	}
	if(this->FindWhat.Find.IsEmpty())
	{
		this->OnFind(this);
		return;
	}
	bool bWrapped;
	const uint uFlags = this->FindWhat.uFlags ^ (bOpposite ? FIND_UP : 0);
	if(!pDocument->Editor.Find(this->FindWhat.Find.Text(), &bWrapped, uFlags))
	{
		this->ShowMessage((String("\"") + this->FindWhat.Find + "\" was not found.").Text());
	}
	else{
		this->ShowMessage(!bWrapped ? "" : (uFlags & FIND_UP) ? "Continued at the end of the file." : "Continued at the top of the file.");
	}
}

void MainForm::OnFind(Component *pSender)
{
	Document *pDocument = this->Current();
	if(!pDocument)
	{
		return;
	}
	const String Word = pDocument->Editor.WordAtCursor();
	this->FindWhat.Find = Word.IsEmpty() ? this->FindWhat.Find : Word;
	FindDialog Form(FINDMODE_FIND, &this->FindWhat, NULL);
	if(Form.ShowDialog(this) == DIALOG_OK)
	{
		this->FindAgain(false);
	}
}

void MainForm::OnFindNext(Component *pSender)
{
	this->FindAgain(false);
}

void MainForm::OnFindPrevious(Component *pSender)
{
	this->FindAgain(true);
}

void MainForm::OnFindWord(Component *pSender)
{
	if(this->Current())
	{
		this->FindWhat.Find = this->Current()->Editor.WordAtCursor();
		this->FindWhat.uFlags &= ~FIND_UP;
		this->FindAgain(false);
	}
}

void MainForm::OnFindWordUp(Component *pSender)
{
	if(this->Current())
	{
		this->FindWhat.Find = this->Current()->Editor.WordAtCursor();
		this->FindWhat.uFlags |= FIND_UP;
		this->FindAgain(false);
	}
}

void MainForm::OnReplace(Component *pSender)
{
	Document *pDocument = this->Current();
	if(pDocument)
	{
		const String Word = pDocument->Editor.WordAtCursor();
		this->FindWhat.Find = Word.IsEmpty() ? this->FindWhat.Find : Word;
		FindDialog Form(FINDMODE_REPLACE, &this->FindWhat, &pDocument->Editor);
		(void)Form.ShowDialog(this);
	}
}

//The files of the project, or those that are open when there is none. It reads them from the disk, so they are saved first.
void MainForm::OnFindInFiles(Component *pSender)
{
	const String Word = this->Current() ? this->Current()->Editor.WordAtCursor() : String();
	this->FindWhat.Find = Word.IsEmpty() ? this->FindWhat.Find : Word;
	FindDialog Form(FINDMODE_FILES, &this->FindWhat, NULL);
	if(Form.ShowDialog(this) != DIALOG_OK || !this->SaveAll())
	{
		return;
	}
	this->Search.Start(this->FindWhat.Find, this->FindWhat.uFlags);
	for(uint uFolder = 0; uFolder < this->Work.Folders.Count(); uFolder++)
	{
		for(uint uFile = 0; uFile < this->Work.Folders[uFolder].Files.Count(); uFile++)
		{
			this->Search.AddFile(this->Work.FullPath(this->Work.Folders[uFolder].Files[uFile]));
		}
	}
	for(uint uDocument = 0; uDocument < this->Documents.Count(); uDocument++)
	{
		const String &Path = this->Documents[uDocument]->Path();
		if(!Path.IsEmpty() && !(this->Work.IsOpen() && this->Work.FindFile(this->Work.RelativePath(Path))))
		{
			this->Search.AddFile(Path);
		}
	}
	char sHeaders[APPLICATION_MAX_PATH];
	if(this->FindWhat.bSystem && FindSystemFile("Development\\Includes", sHeaders))
	{
		this->Search.AddTree(sHeaders);
	}
	this->bOutput = true;
	this->PlaceControls();
	this->Output.Show(OUTPUT_FIND);
	this->Output.ClearText(OUTPUT_FIND);
	this->Output.Append(OUTPUT_FIND, (String("Searching for \"") + this->FindWhat.Find + "\"...\n").Text());
	this->Poll.Start();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The header of an #include.

String MainForm::FindHeader(const String &Name, bool bSystem)
{
	static const char * const gSystem[] = { "Development\\Includes\\Newlib", "Development\\Includes\\c++", "Development\\Includes" };
	List<String> Places;
	if(!bSystem && !this->Current()->Path().IsEmpty())
	{
		Places.Add(Files::Directory(this->Current()->Path()));
	}
	for(uint uHeaders = 0; uHeaders < this->Work.Headers.Count() && this->Work.IsOpen(); uHeaders++)
	{
		Places.Add(this->Work.FullPath(this->Work.Headers[uHeaders]));
	}
	for(uint uSystem = 0; uSystem < sizeof(gSystem) / sizeof(gSystem[0]); uSystem++)
	{
		char sPath[APPLICATION_MAX_PATH];
		if(FindSystemFile(gSystem[uSystem], sPath))
		{
			Places.Add(String(sPath));
		}
	}
	for(uint uPlace = 0; uPlace < Places.Count(); uPlace++)
	{
		char sPath[APPLICATION_MAX_PATH];
		SYSFILEINFO Info;
		if(FullPath((Places[uPlace] + "\\" + Name).Text(), sPath) && FileSystem::GetFileInfo(sPath, &Info) && !(Info.uAttributes & FILEATTRIB_DIRECTORY))
		{
			return String(sPath);
		}
	}
	return String();
}

void MainForm::OnOpenHeader(Component *pSender)
{
	String Name;
	bool bSystem;
	if(!this->Current() || !this->Current()->Editor.IncludeAtCursor(&Name, &bSystem))
	{
		this->ShowMessage("There is no #include in this line.");
		return;
	}
	const String Path = this->FindHeader(Name, bSystem);
	if(Path.IsEmpty())
	{
		this->ShowError(Name + " was not found. The header directories are in the settings of the project.");
		return;
	}
	(void)this->OpenDocument(Path);
}

void MainForm::OnCodeMenu(Component *pSender)
{
	String Name;
	bool bSystem;
	CodeEditor *pEditor = this->Current() ? &this->Current()->Editor : NULL;
	const bool bInclude = pEditor && pEditor->IncludeAtCursor(&Name, &bSystem);
	this->pOpenHeaderItem->SetText((String("&Open ") + (bInclude ? Name : String("the header"))).Text());
	this->pOpenHeaderItem->SetEnabled(bInclude);
	this->pCodeCutItem->SetEnabled(pEditor && pEditor->CanCut());
	this->pCodeCopyItem->SetEnabled(pEditor && pEditor->CanCopy());
	this->pCodePasteItem->SetEnabled(pEditor && pEditor->CanPaste());
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
