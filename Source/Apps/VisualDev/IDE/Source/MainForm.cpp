////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _VISUALDEV_MAINFORM_CPP_
#define _VISUALDEV_MAINFORM_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    MainForm, see MainForm.h: the controls and menus.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/String.H"
#include "../../../../Common/sprintf.H"
#include "../../../../Common/Application/API.h"

#include "MainForm.h"
#include "TOSVersion.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MIN_PANE_WIDTH		100
#define MIN_CODE_WIDTH		200
#define MIN_CODE_HEIGHT		60
#define MIN_OUTPUT_HEIGHT	60
#define MIN_VALUE_WIDTH		160
#define POLL_INTERVAL		30		//Milliseconds.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

MainForm::MainForm(void) : OutputBar(false), Values(&Target)
{
	this->uUntitled = 0;
	this->FindWhat.uFlags = 0;
	this->FindWhat.bSystem = false;
	this->bBusy = false;
	this->pBuild = NULL;
	this->eAfterBuild = AFTER_NOTHING;
	this->pApplication = NULL;
	this->uConsoleId = 0;
	this->bDebugged = false;
	this->bValues = false;
	this->iValueWidth = 400;
	this->iErrorLine = -1;
	this->iPaneWidth = 190;
	this->iOutputHeight = 150;
	this->bPane = true;
	this->bOutput = true;
	this->bLineNumbers = true;
	this->LoadSettings();
	this->ReadRecent();

	this->SetSize(960, 680);
	this->SetMinimumSize(420, 300);
	this->AddMenus();
	this->AddKeys();
	this->AddTools();
	this->AddControls();
	this->PlaceControls();
	this->Activated.Add(this, &MainForm::OnActivated);
	this->Poll.SetInterval(POLL_INTERVAL);
	this->Poll.Tick.Add(this, &MainForm::OnTimer);
	this->UpdateState();
}

MainForm::~MainForm(void)
{
	delete this->pBuild;
	delete this->pApplication;
	for(uint uDocument = 0; uDocument < this->Documents.Count(); uDocument++)
	{
		delete this->Documents[uDocument];
	}
}

void MainForm::Start(const char *sFile)
{
	if(sFile[0])
	{
		char sPath[APPLICATION_MAX_PATH];
		if(!FullPath(sFile, sPath))
		{
			return;
		}
		const char *sExtension = PROJECT_EXTENSION;
		const uint uLength = strlen(sPath);
		if(uLength > strlen(sExtension) && strcmpi(sPath + uLength - strlen(sExtension), sExtension) == 0)
		{
			(void)this->OpenProject(sPath);
		}
		else{
			(void)this->OpenDocument(sPath);
		}
		return;
	}
	SYSFILEINFO Info;
	if(this->Recent.Count() && FileSystem::GetFileInfo(this->Recent[0].Text(), &Info))
	{
		(void)this->OpenProject(this->Recent[0]);
	}
}

void MainForm::LoadSettings(void)
{
	AppSettings Saved(TOS_APP_ID);
	this->iPaneWidth = Saved.Get("pane_width", this->iPaneWidth);
	this->iOutputHeight = Saved.Get("output_height", this->iOutputHeight);
	this->iValueWidth = Saved.Get("value_width", this->iValueWidth);
	this->bPane = Saved.Get("pane", 1) != 0;
	this->bOutput = Saved.Get("output", 1) != 0;
	this->bLineNumbers = Saved.Get("line_numbers", 1) != 0;
}

void MainForm::SaveSettings(void)
{
	AppSettings Saved(TOS_APP_ID);
	Saved.Set("pane_width", this->iPaneWidth);
	Saved.Set("output_height", this->iOutputHeight);
	Saved.Set("value_width", this->iValueWidth);
	Saved.Set("pane", this->bPane);
	Saved.Set("output", this->bOutput);
	Saved.Set("line_numbers", this->bLineNumbers);
	(void)Saved.Save(); //On a CD it is not possible.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The menus and the toolbar.

void MainForm::AddMenus(void)
{
	MenuItem *pItem;
	ContextMenu *pFile = this->Menu.Add("&File");
	pItem = pFile->Add("&New file", this, &MainForm::OnNew);
	pItem->SetShortcut(KEY_N, KEYMOD_CTRL);
	pItem = pFile->Add("&Open file...", this, &MainForm::OnOpen);
	pItem->SetShortcut(KEY_O, KEYMOD_CTRL);
	this->pCloseItem = pFile->Add("&Close file", this, &MainForm::OnClose);
	this->pCloseItem->SetShortcut(KEY_F4, KEYMOD_CTRL);
	pFile->AddSeparator();
	pFile->Add("New &project...", this, &MainForm::OnNewProject)->SetShortcut(KEY_N, KEYMOD_CTRL | KEYMOD_SHIFT);
	pFile->Add("Open pro&ject...", this, &MainForm::OnOpenProject)->SetShortcut(KEY_O, KEYMOD_CTRL | KEYMOD_SHIFT);
	this->pCloseProjectItem = pFile->Add("Close projec&t", this, &MainForm::OnCloseProject);
	this->pRecentMenu = pFile->AddSubMenu("&Recent projects");
	this->pRecentMenu->Opening.Add(this, &MainForm::OnRecentMenu);
	pFile->AddSeparator();
	this->pSaveItem = pFile->Add("&Save", this, &MainForm::OnSave);
	this->pSaveItem->SetShortcut(KEY_S, KEYMOD_CTRL);
	this->pSaveAsItem = pFile->Add("Save &as...", this, &MainForm::OnSaveAs);
	this->pSaveAllItem = pFile->Add("Save a&ll", this, &MainForm::OnSaveAll);
	this->pSaveAllItem->SetShortcut(KEY_S, KEYMOD_CTRL | KEYMOD_SHIFT);
	pFile->AddSeparator();
	pFile->Add("E&xit", this, &MainForm::OnExit);

	ContextMenu *pEdit = this->Menu.Add("&Edit");
	pEdit->Opening.Add(this, &MainForm::OnEditMenu);
	this->pUndoItem = pEdit->Add("&Undo", this, &MainForm::OnUndo);
	this->pUndoItem->SetShortcut(KEY_Z, KEYMOD_CTRL);
	this->pRedoItem = pEdit->Add("&Redo", this, &MainForm::OnRedo);
	this->pRedoItem->SetShortcut(KEY_Y, KEYMOD_CTRL);
	pEdit->AddSeparator();
	this->pCutItem = pEdit->Add("Cu&t", this, &MainForm::OnCut);
	this->pCutItem->SetShortcut(KEY_X, KEYMOD_CTRL);
	this->pCopyItem = pEdit->Add("&Copy", this, &MainForm::OnCopy);
	this->pCopyItem->SetShortcut(KEY_C, KEYMOD_CTRL);
	this->pPasteItem = pEdit->Add("&Paste", this, &MainForm::OnPaste);
	this->pPasteItem->SetShortcut(KEY_V, KEYMOD_CTRL);
	pEdit->Add("Select &all", this, &MainForm::OnSelectAll)->SetShortcut(KEY_A, KEYMOD_CTRL);
	pEdit->AddSeparator();
	pItem = pEdit->Add("&Find...", this, &MainForm::OnFind);
	pItem->SetShortcut(KEY_F, KEYMOD_CTRL);
	this->CodeItems.Add(pItem);
	pItem = pEdit->Add("Find &next", this, &MainForm::OnFindNext);
	pItem->SetShortcut(KEY_F3, 0);
	this->CodeItems.Add(pItem);
	pItem = pEdit->Add("R&eplace...", this, &MainForm::OnReplace);
	pItem->SetShortcut(KEY_H, KEYMOD_CTRL);
	this->CodeItems.Add(pItem);
	pEdit->Add("Find &in Files...", this, &MainForm::OnFindInFiles)->SetShortcut(KEY_F, KEYMOD_CTRL | KEYMOD_SHIFT);
	pItem = pEdit->Add("&Go to line...", this, &MainForm::OnGoToLine);
	pItem->SetShortcut(KEY_G, KEYMOD_CTRL);
	this->CodeItems.Add(pItem);
	pItem = pEdit->Add("Go to matching &brace", this, &MainForm::OnBrace);
	pItem->SetShortcut(KEY_BRACKET_RIGHT, KEYMOD_CTRL);
	this->CodeItems.Add(pItem);
	pEdit->AddSeparator();

	ContextMenu *pMarks = pEdit->AddSubMenu("Book&marks");
	pMarks->Add("&Toggle", this, &MainForm::OnBookmark)->SetShortcut(KEY_F2, KEYMOD_CTRL);
	pMarks->Add("&Next", this, &MainForm::OnNextBookmark)->SetShortcut(KEY_F2, 0);
	pMarks->Add("&Previous", this, &MainForm::OnPreviousBookmark)->SetShortcut(KEY_F2, KEYMOD_SHIFT);
	pMarks->Add("&Clear all", this, &MainForm::OnClearBookmarks)->SetShortcut(KEY_F2, KEYMOD_CTRL | KEYMOD_SHIFT);
	ContextMenu *pAdvanced = pEdit->AddSubMenu("A&dvanced");
	pAdvanced->Add("Cu&t line", this, &MainForm::OnCutLine)->SetShortcut(KEY_L, KEYMOD_CTRL);
	pAdvanced->Add("&Delete line", this, &MainForm::OnDeleteLine)->SetShortcut(KEY_L, KEYMOD_CTRL | KEYMOD_SHIFT);
	pAdvanced->Add("&Lower case", this, &MainForm::OnLowerCase)->SetShortcut(KEY_U, KEYMOD_CTRL);
	pAdvanced->Add("&Upper case", this, &MainForm::OnUpperCase)->SetShortcut(KEY_U, KEYMOD_CTRL | KEYMOD_SHIFT);
	pAdvanced->Add("&Open the header of this #include", this, &MainForm::OnOpenHeader)->SetShortcut(KEY_G, KEYMOD_CTRL | KEYMOD_SHIFT);

	ContextMenu *pView = this->Menu.Add("&View");
	pView->Opening.Add(this, &MainForm::OnViewMenu);
	this->pPaneItem = pView->Add("&Workspace", this, &MainForm::OnShowProject);
	this->pPaneItem->SetShortcut(KEY_0, KEYMOD_ALT);
	this->pOutputItem = pView->Add("&Output", this, &MainForm::OnShowOutput);
	this->pOutputItem->SetShortcut(KEY_2, KEYMOD_ALT);
	pView->AddSeparator();
	this->pNumbersItem = pView->Add("&Line numbers", this, &MainForm::OnLineNumbers);

	ContextMenu *pProject = this->Menu.Add("&Project");
	this->ProjectItems.Add(pProject->Add("Add &new file...", this, &MainForm::OnNewFile));
	this->ProjectItems.Add(pProject->Add("&Add file...", this, &MainForm::OnAddFile));
	this->ProjectItems.Add(pProject->Add("New &folder...", this, &MainForm::OnNewFolder));
	pProject->AddSeparator();
	pItem = pProject->Add("&Settings...", this, &MainForm::OnSettings);
	pItem->SetShortcut(KEY_F7, KEYMOD_ALT);
	this->ProjectItems.Add(pItem);

	ContextMenu *pBuildMenu = this->Menu.Add("&Build");
	pBuildMenu->Opening.Add(this, &MainForm::OnBuildMenu);
	this->pCompileItem = pBuildMenu->Add("&Compile this file", this, &MainForm::OnCompile);
	this->pCompileItem->SetShortcut(KEY_F7, KEYMOD_CTRL);
	pItem = pBuildMenu->Add("&Build", this, &MainForm::OnBuild);
	pItem->SetShortcut(KEY_F7, 0);
	this->BuildItems.Add(pItem);
	this->BuildItems.Add(pBuildMenu->Add("&Rebuild all", this, &MainForm::OnRebuild));
	this->BuildItems.Add(pBuildMenu->Add("C&lean", this, &MainForm::OnClean));
	this->pStopBuildItem = pBuildMenu->Add("&Stop build", this, &MainForm::OnStopBuild);
	this->pStopBuildItem->SetShortcut(KEY_BREAK, KEYMOD_CTRL);
	pBuildMenu->AddSeparator();
	pItem = pBuildMenu->Add("&Execute, without the debugger", this, &MainForm::OnExecute);
	pItem->SetShortcut(KEY_F5, KEYMOD_CTRL);
	this->BuildItems.Add(pItem);
	pBuildMenu->AddSeparator();
	pBuildMenu->Add("&Next error", this, &MainForm::OnNextError)->SetShortcut(KEY_F4, 0);
	pBuildMenu->Add("&Previous error", this, &MainForm::OnPreviousError)->SetShortcut(KEY_F4, KEYMOD_SHIFT);

	ContextMenu *pDebug = this->Menu.Add("&Debug");
	pDebug->Opening.Add(this, &MainForm::OnBuildMenu);
	this->pGoItem = pDebug->Add("&Go", this, &MainForm::OnGo);
	this->pGoItem->SetShortcut(KEY_F5, 0);
	this->pRestartItem = pDebug->Add("&Restart", this, &MainForm::OnRestart);
	this->pRestartItem->SetShortcut(KEY_F5, KEYMOD_CTRL | KEYMOD_SHIFT);
	this->pStopItem = pDebug->Add("&Stop the application", this, &MainForm::OnStop);
	this->pStopItem->SetShortcut(KEY_F5, KEYMOD_SHIFT);
	this->pBreakItem = pDebug->Add("&Break", this, &MainForm::OnBreak);
	pDebug->AddSeparator();
	pItem = pDebug->Add("Step &into", this, &MainForm::OnStepInto);
	pItem->SetShortcut(KEY_F11, 0);
	this->StepItems.Add(pItem);
	pItem = pDebug->Add("Step &over", this, &MainForm::OnStepOver);
	pItem->SetShortcut(KEY_F10, 0);
	this->StepItems.Add(pItem);
	pItem = pDebug->Add("Step o&ut", this, &MainForm::OnStepOut);
	pItem->SetShortcut(KEY_F11, KEYMOD_SHIFT);
	this->StoppedItems.Add(pItem);
	pItem = pDebug->Add("Run to &cursor", this, &MainForm::OnRunToCursor);
	pItem->SetShortcut(KEY_F10, KEYMOD_CTRL);
	this->StepItems.Add(pItem);
	pItem = pDebug->Add("Show the &next statement", this, &MainForm::OnShowPlace);
	this->StoppedItems.Add(pItem);
	pDebug->AddSeparator();
	pItem = pDebug->Add("&QuickWatch...", this, &MainForm::OnQuickWatch);
	pItem->SetShortcut(KEY_F9, KEYMOD_SHIFT);
	this->StoppedItems.Add(pItem);
	pDebug->AddSeparator();
	pItem = pDebug->Add("&Toggle breakpoint", this, &MainForm::OnBreakpoint);
	pItem->SetShortcut(KEY_F9, 0);
	this->CodeItems.Add(pItem);
	pDebug->Add("Remove &all breakpoints", this, &MainForm::OnClearBreakpoints)->SetShortcut(KEY_F9, KEYMOD_CTRL | KEYMOD_SHIFT);

	ContextMenu *pWindow = this->Menu.Add("&Window");
	pWindow->Add("&Next", this, &MainForm::OnNextTab)->SetShortcut(KEY_F6, KEYMOD_CTRL);
	pWindow->Add("&Previous", this, &MainForm::OnPreviousTab)->SetShortcut(KEY_F6, KEYMOD_CTRL | KEYMOD_SHIFT);
	pWindow->Add("Close &all", this, &MainForm::OnCloseAll);
	pWindow->AddSeparator();
	this->pDocumentsMenu = pWindow->AddSubMenu("&Files");
	this->pDocumentsMenu->Opening.Add(this, &MainForm::OnDocumentsMenu);

	ContextMenu *pHelp = this->Menu.Add("&Help");
	pHelp->Add("&Keys", this, &MainForm::OnKeyHelp)->SetShortcut(KEY_F1, 0);
	pHelp->Add("&About " TOS_APP_NAME, this, &MainForm::OnAbout);
	this->SetMainMenu(&this->Menu);

	this->iPlacePanel = this->Status.AddPanel(130);
	this->iModePanel = this->Status.AddPanel(50);
	this->SetStatusBar(&this->Status);

	this->PaneMenu.Opening.Add(this, &MainForm::OnProjectMenu);
	this->pOpenItemItem = this->PaneMenu.Add("&Open", this, &MainForm::OnOpenItem);
	this->PaneMenu.AddSeparator();
	this->PaneMenu.Add("Add &new file...", this, &MainForm::OnNewFile);
	this->PaneMenu.Add("&Add file...", this, &MainForm::OnAddFile);
	this->PaneMenu.Add("New &folder...", this, &MainForm::OnNewFolder);
	this->PaneMenu.AddSeparator();
	this->pRenameItem = this->PaneMenu.Add("&Rename...", this, &MainForm::OnRenameItem);
	this->pRemoveItem = this->PaneMenu.Add("Remo&ve from the project", this, &MainForm::OnRemoveItem);
	this->pRemoveItem->SetShortcut(KEY_DELETE, 0);
	this->PaneMenu.AddSeparator();
	this->PaneMenu.Add("&Build", this, &MainForm::OnBuild);
	this->PaneMenu.Add("&Settings...", this, &MainForm::OnSettings);

	this->TabMenu.Add("&Save", this, &MainForm::OnSave);
	this->TabMenu.Add("&Close", this, &MainForm::OnClose);
	this->TabMenu.Add("Close &all", this, &MainForm::OnCloseAll);

	this->CodeMenu.Opening.Add(this, &MainForm::OnCodeMenu);
	this->pCodeCutItem = this->CodeMenu.Add("Cu&t", this, &MainForm::OnCut);
	this->pCodeCopyItem = this->CodeMenu.Add("&Copy", this, &MainForm::OnCopy);
	this->pCodePasteItem = this->CodeMenu.Add("&Paste", this, &MainForm::OnPaste);
	this->CodeMenu.AddSeparator();
	this->pOpenHeaderItem = this->CodeMenu.Add("&Open the header", this, &MainForm::OnOpenHeader);
	this->CodeMenu.Add("Toggle &bookmark", this, &MainForm::OnBookmark);
	this->CodeMenu.Add("Toggle b&reakpoint", this, &MainForm::OnBreakpoint);
	MenuItem *pRunTo = this->CodeMenu.Add("Run to c&ursor", this, &MainForm::OnRunToCursor);
	this->StepItems.Add(pRunTo);
	MenuItem *pWatch = this->CodeMenu.Add("&QuickWatch...", this, &MainForm::OnQuickWatch);
	this->StoppedItems.Add(pWatch);
	this->CodeMenu.Add("Select &all", this, &MainForm::OnSelectAll);
}

//An item of a menu only has one key. These are for OnKeyDown().
void MainForm::AddKeys(void)
{
	this->MoreKeys.Add("", this, &MainForm::OnNextTab)->SetShortcut(KEY_TAB, KEYMOD_CTRL);
	this->MoreKeys.Add("", this, &MainForm::OnPreviousTab)->SetShortcut(KEY_TAB, KEYMOD_CTRL | KEYMOD_SHIFT);
	this->MoreKeys.Add("", this, &MainForm::OnFindPrevious)->SetShortcut(KEY_F3, KEYMOD_SHIFT);
	this->MoreKeys.Add("", this, &MainForm::OnFindWord)->SetShortcut(KEY_F3, KEYMOD_CTRL);
	this->MoreKeys.Add("", this, &MainForm::OnFindWordUp)->SetShortcut(KEY_F3, KEYMOD_CTRL | KEYMOD_SHIFT);
}

void MainForm::AddTools(void)
{
	this->Tools.Add("New", "New file (Ctrl+N)", this, &MainForm::OnNew);
	this->Tools.Add("Open", "Open file (Ctrl+O)", this, &MainForm::OnOpen);
	this->pSaveButton = this->Tools.Add("Save", "Save (Ctrl+S)", this, &MainForm::OnSave);
	this->pSaveAllButton = this->Tools.Add("Save3", "Save all (Ctrl+Shift+S)", this, &MainForm::OnSaveAll);
	this->Tools.AddSeparator();
	this->pUndoButton = this->Tools.Add("Undo", "Undo (Ctrl+Z)", this, &MainForm::OnUndo);
	this->pRedoButton = this->Tools.Add("Redo", "Redo (Ctrl+Y)", this, &MainForm::OnRedo);
	this->Tools.AddSeparator();
	this->pFindButton = this->Tools.Add("Find2", "Find (Ctrl+F)", this, &MainForm::OnFind);
	this->Tools.Add("Search", "Find in Files (Ctrl+Shift+F)", this, &MainForm::OnFindInFiles);
	this->Tools.AddSeparator();
	this->pCompileButton = this->Tools.Add("CodeFile", "Compile this file (Ctrl+F7)", this, &MainForm::OnCompile);
	this->pBuildButton = this->Tools.Add("Packager", "Build (F7)", this, &MainForm::OnBuild);
	this->pStopBuildButton = this->Tools.Add("Abort", "Stop build (Ctrl+Break)", this, &MainForm::OnStopBuild);
	this->Tools.AddSeparator();
	this->pExecuteButton = this->Tools.Add("Launch", "Execute, without the debugger (Ctrl+F5)", this, &MainForm::OnExecute);
	this->pGoButton = this->Tools.Add("ButtonPlay", "Go (F5)", this, &MainForm::OnGo);
	this->pBreakButton = this->Tools.Add("ButtonPause", "Break (Ctrl+Break)", this, &MainForm::OnBreak);
	this->pStopButton = this->Tools.Add("Stop", "Stop the application (Shift+F5)", this, &MainForm::OnStop);
	this->pStepIntoButton = this->Tools.Add("ArrowDown", "Step into (F11)", this, &MainForm::OnStepInto);
	this->pStepOverButton = this->Tools.Add("ArrowRight", "Step over (F10)", this, &MainForm::OnStepOver);
	this->pStepOutButton = this->Tools.Add("ArrowUp", "Step out (Shift+F11)", this, &MainForm::OnStepOut);
	this->pQuickWatchButton = this->Tools.Add("Preview", "QuickWatch (Shift+F9)", this, &MainForm::OnQuickWatch);
	this->pBreakpointButton = this->Tools.Add("ButtonCircleRed", "Toggle breakpoint (F9)", this, &MainForm::OnBreakpoint);
	this->Tools.AddSeparator();
	this->pSettingsButton = this->Tools.Add("Setting", "Project settings (Alt+F7)", this, &MainForm::OnSettings);
	this->Tools.HintChanged.Add(this, &MainForm::OnHint);
	this->Add(&this->Tools);
}

void MainForm::AddControls(void)
{
	this->Pane.NodeActivated.Add(this, &MainForm::OnItemActivated);
	this->Pane.SetContextMenu(&this->PaneMenu);
	this->Pane.SetAllowDrop(true);
	this->Pane.ItemDrag.Add(this, &MainForm::OnDragItem);
	this->Pane.DragOver.Add(this, &MainForm::OnDragOver);
	this->Pane.DragDrop.Add(this, &MainForm::OnDrop);
	this->Add(&this->Pane);
	this->Bar.Moved.Add(this, &MainForm::OnBar);
	this->Add(&this->Bar);
	this->Tabs.SetCloseButtons(true);
	this->Tabs.SetTabStop(false);
	this->Tabs.SetContextMenu(&this->TabMenu);
	this->Tabs.SelectedIndexChanged.Add(this, &MainForm::OnTab);
	this->Tabs.CloseClicked.Add(this, &MainForm::OnCloseTab);
	this->Add(&this->Tabs);
	this->Empty.SetBackColor(COLOR_SCROLL);
	this->Add(&this->Empty);
	this->OutputBar.Moved.Add(this, &MainForm::OnOutputBar);
	this->Add(&this->OutputBar);
	this->Output.LineActivated.Add(this, &MainForm::OnOutputLine);
	this->Add(&this->Output);
	this->ValueBar.Moved.Add(this, &MainForm::OnValueBar);
	this->Add(&this->ValueBar);
	this->Values.FrameChosen.Add(this, &MainForm::OnFrameChosen);
	this->Add(&this->Values);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A number between two others. The smaller one if there is no room.
static int Between(int iValue, int iMinimum, int iMaximum)
{
	iValue = (iValue > iMaximum) ? iMaximum : iValue;
	return (iValue < iMinimum) ? iMinimum : iValue;
}

void MainForm::PlaceControls(void)
{
	const Rect rContent = this->ContentRect();
	this->Tools.SetBounds(rContent.iX, rContent.iY, rContent.iWidth, TOOLBAR_DEFAULT_HEIGHT);
	const int iTop = rContent.iY + TOOLBAR_DEFAULT_HEIGHT;
	const int iHeight = rContent.Bottom() - iTop;
	const int iMaxPane = rContent.iWidth - MIN_CODE_WIDTH - SPLITTER_SIZE;
	const int iPane = this->bPane ? Between(this->iPaneWidth, MIN_PANE_WIDTH, iMaxPane) : 0;
	const int iLeft = rContent.iX + iPane + (this->bPane ? SPLITTER_SIZE : 0);
	const int iWidth = rContent.Right() - iLeft;
	const int iMaxOutput = iHeight - MIN_CODE_HEIGHT - TABSTRIP_HEIGHT - SPLITTER_SIZE;
	const bool bBottom = this->bOutput || this->bValues;
	const int iOutput = bBottom ? Between(this->iOutputHeight, MIN_OUTPUT_HEIGHT, iMaxOutput) : 0;
	const int iEnd = rContent.Bottom() - iOutput - (bBottom ? SPLITTER_SIZE : 0);
	const int iValues = !this->bValues ? 0 : !this->bOutput ? iWidth : Between(this->iValueWidth, MIN_VALUE_WIDTH, iWidth - MIN_VALUE_WIDTH - SPLITTER_SIZE);

	this->Pane.SetVisible(this->bPane);
	this->Bar.SetVisible(this->bPane);
	this->Output.SetVisible(this->bOutput);
	this->OutputBar.SetVisible(bBottom);
	this->Values.SetVisible(this->bValues);
	this->ValueBar.SetVisible(this->bValues && this->bOutput);
	if(this->bPane)
	{
		this->Pane.SetBounds(rContent.iX, iTop, iPane, iHeight);
		this->Bar.SetLimits(MIN_PANE_WIDTH, iMaxPane);
		this->Bar.SetBounds(rContent.iX + iPane, iTop, SPLITTER_SIZE, iHeight);
	}
	if(bBottom)
	{
		this->OutputBar.SetLimits(iTop + TABSTRIP_HEIGHT + MIN_CODE_HEIGHT, rContent.Bottom() - MIN_OUTPUT_HEIGHT - SPLITTER_SIZE);
		this->OutputBar.SetBounds(iLeft, iEnd, iWidth, SPLITTER_SIZE);
		this->Output.SetBounds(iLeft, iEnd + SPLITTER_SIZE, iWidth - iValues - (this->bValues ? SPLITTER_SIZE : 0), iOutput);
		this->ValueBar.SetLimits(iLeft + MIN_VALUE_WIDTH, rContent.Right() - MIN_VALUE_WIDTH - SPLITTER_SIZE);
		this->ValueBar.SetBounds(rContent.Right() - iValues - SPLITTER_SIZE, iEnd + SPLITTER_SIZE, SPLITTER_SIZE, iOutput);
		this->Values.SetBounds(rContent.Right() - iValues, iEnd + SPLITTER_SIZE, iValues, iOutput);
	}
	this->Tabs.SetBounds(iLeft, iTop, iWidth, TABSTRIP_HEIGHT);
	this->Empty.SetBounds(iLeft, iTop + TABSTRIP_HEIGHT, iWidth, iEnd - iTop - TABSTRIP_HEIGHT);
	for(uint uDocument = 0; uDocument < this->Documents.Count(); uDocument++)
	{
		this->Documents[uDocument]->Editor.SetBounds(0, 0, this->Empty.Width(), this->Empty.Height());
	}
}

void MainForm::OnResize(void)
{
	Form::OnResize();
	this->PlaceControls();
}

bool MainForm::OnKeyDown(const KEYPRESS *pKey)
{
	return this->MoreKeys.HandleShortcut(pKey) || Form::OnKeyDown(pKey);
}

void MainForm::OnBar(Component *pSender)
{
	this->iPaneWidth = this->Bar.Position() - this->ContentRect().iX;
	this->PlaceControls();
}

void MainForm::OnOutputBar(Component *pSender)
{
	this->iOutputHeight = this->ContentRect().Bottom() - this->OutputBar.Position() - SPLITTER_SIZE;
	this->PlaceControls();
}

void MainForm::OnValueBar(Component *pSender)
{
	this->iValueWidth = this->ContentRect().Right() - this->ValueBar.Position() - SPLITTER_SIZE;
	this->PlaceControls();
}

void MainForm::OnHint(Component *pSender)
{
	this->ShowMessage(this->Tools.Hint());
}

void MainForm::ShowMessage(const char *sText)
{
	this->Status.SetText(sText);
}

void MainForm::ShowError(const String &Text)
{
	MessageBox::Show(this, Text.Text(), TOS_APP_NAME, MB_OK, ICON_ERROR);
}

//What is possible now, and the title.
void MainForm::UpdateState(void)
{
	Document *pDocument = this->Current();
	const bool bProject = this->Work.IsOpen();
	const bool bIdle = bProject && !this->pBuild;
	bool bAnyModified = false;
	for(uint uDocument = 0; uDocument < this->Documents.Count(); uDocument++)
	{
		bAnyModified = bAnyModified || this->Documents[uDocument]->IsModified();
	}

	String Title;
	if(bProject)
	{
		Title = this->Work.Name + " - ";
	}
	Title += TOS_APP_NAME;
	if(pDocument)
	{
		Title += String(" - [") + (pDocument->Path().IsEmpty() ? pDocument->Name() : pDocument->Path()) + "]";
	}
	if(!Title.Is(this->Text()))
	{
		this->SetText(Title.Text());
	}

	this->pSaveItem->SetEnabled(pDocument != NULL);
	this->pSaveAsItem->SetEnabled(pDocument != NULL);
	this->pSaveAllItem->SetEnabled(bAnyModified);
	this->pCloseItem->SetEnabled(pDocument != NULL);
	this->pCloseProjectItem->SetEnabled(bIdle);
	for(uint uItem = 0; uItem < this->CodeItems.Count(); uItem++)
	{
		this->CodeItems[uItem]->SetEnabled(pDocument != NULL);
	}
	for(uint uItem = 0; uItem < this->ProjectItems.Count(); uItem++)
	{
		this->ProjectItems[uItem]->SetEnabled(bProject);
	}
	for(uint uItem = 0; uItem < this->BuildItems.Count(); uItem++)
	{
		this->BuildItems[uItem]->SetEnabled(bIdle);
	}
	const bool bCompile = bIdle && pDocument && Project::IsCompiled(Project::KindOf(pDocument->Path()))
		&& this->Work.FindFile(this->Work.RelativePath(pDocument->Path()));
	this->pCompileItem->SetEnabled(bCompile);
	this->pStopBuildItem->SetEnabled(this->pBuild != NULL);
	this->pStopItem->SetEnabled(this->IsRunning());
	const DEBUGSTATE eState = this->Target.State();
	const bool bStopped = eState == DEBUG_STOPPED;
	const bool bCanGo = bIdle && (eState == DEBUG_NONE || bStopped);
	this->pGoItem->SetText(bStopped ? "&Continue" : "&Go");
	this->pGoItem->SetEnabled(bCanGo);
	this->pRestartItem->SetEnabled(bIdle && eState != DEBUG_NONE);
	this->pBreakItem->SetEnabled(eState == DEBUG_RUNNING);
	//A key is only for one item.
	this->pStopBuildItem->SetShortcut(this->pBuild ? KEY_BREAK : 0, this->pBuild ? KEYMOD_CTRL : 0);
	this->pBreakItem->SetShortcut(this->pBuild ? 0 : KEY_BREAK, this->pBuild ? 0 : KEYMOD_CTRL);
	for(uint uItem = 0; uItem < this->StepItems.Count(); uItem++)
	{
		this->StepItems[uItem]->SetEnabled(bCanGo);
	}
	for(uint uItem = 0; uItem < this->StoppedItems.Count(); uItem++)
	{
		this->StoppedItems[uItem]->SetEnabled(bStopped);
	}

	this->pSaveButton->SetEnabled(pDocument && pDocument->IsModified());
	this->pSaveAllButton->SetEnabled(bAnyModified);
	this->pUndoButton->SetEnabled(pDocument && pDocument->Editor.CanUndo());
	this->pRedoButton->SetEnabled(pDocument && pDocument->Editor.CanRedo());
	this->pFindButton->SetEnabled(pDocument != NULL);
	this->pCompileButton->SetEnabled(bCompile);
	this->pBuildButton->SetEnabled(bIdle);
	this->pStopBuildButton->SetEnabled(this->pBuild != NULL);
	this->pExecuteButton->SetEnabled(bIdle);
	this->pGoButton->SetEnabled(bCanGo);
	this->pBreakButton->SetEnabled(eState == DEBUG_RUNNING);
	this->pStepIntoButton->SetEnabled(bCanGo);
	this->pStepOverButton->SetEnabled(bCanGo);
	this->pStepOutButton->SetEnabled(bStopped);
	this->pQuickWatchButton->SetEnabled(bStopped);
	this->pBreakpointButton->SetEnabled(pDocument != NULL);
	this->pStopButton->SetEnabled(this->IsRunning());
	this->pSettingsButton->SetEnabled(bProject);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void MainForm::OnViewMenu(Component *pSender)
{
	this->pPaneItem->SetChecked(this->bPane);
	this->pOutputItem->SetChecked(this->bOutput);
	this->pNumbersItem->SetChecked(this->bLineNumbers);
}

//Displays it and goes there, or hides it when it has the focus already.
void MainForm::OnShowProject(Component *pSender)
{
	this->bPane = !(this->bPane && this->Pane.Focused());
	this->PlaceControls();
	if(this->bPane)
	{
		(void)this->Pane.Focus();
	}
	else if(this->Current())
	{
		(void)this->Current()->Editor.Focus();
	}
}

void MainForm::OnShowOutput(Component *pSender)
{
	OutputView *pView = this->Output.View(this->Output.Current());
	this->bOutput = !(this->bOutput && pView->Focused());
	this->PlaceControls();
	if(this->bOutput)
	{
		(void)pView->Focus();
	}
	else if(this->Current())
	{
		(void)this->Current()->Editor.Focus();
	}
}

void MainForm::OnLineNumbers(Component *pSender)
{
	this->bLineNumbers = !this->bLineNumbers;
	for(uint uDocument = 0; uDocument < this->Documents.Count(); uDocument++)
	{
		this->Documents[uDocument]->Editor.SetLineNumbers(this->bLineNumbers);
	}
}

void MainForm::OnActivated(Component *pSender)
{
	this->CheckDisk();
}

void MainForm::OnExit(Component *pSender)
{
	this->Close();
}

bool MainForm::OnClosing(void)
{
	if(this->Work.IsOpen() ? !this->CloseProject() : !this->CloseAll())
	{
		return false;
	}
	this->SaveSettings();
	return Form::OnClosing();
}

void MainForm::OnKeyHelp(Component *pSender)
{
	MessageBox::Show(this,
		"F7:  Build\n"
		"Ctrl+F7:  Compile this file\n"
		"Ctrl+Break:  Stop build\n"
		"F4, Shift+F4:  Next and previous error\n"
		"Ctrl+F5:  Execute, without the debugger\n"
		"Alt+F7:  Project settings\n"
		"\n"
		"F5:  Go, or continue\n"
		"Shift+F5, Ctrl+Shift+F5:  Stop, restart\n"
		"F9:  Toggle breakpoint\n"
		"F10, F11, Shift+F11:  Step over, into, out\n"
		"Ctrl+F10:  Run to cursor\n"
		"Ctrl+Break:  Break\n"
		"Shift+F9:  QuickWatch\n"
		"\n"
		"Ctrl+Tab, Ctrl+F6:  Next file\n"
		"Ctrl+F4:  Close file\n"
		"Alt+0, Alt+2:  Workspace, output\n"
		"\n"
		"Ctrl+F, F3, Shift+F3:  Find, next, previous\n"
		"Ctrl+F3:  Find the word at the cursor\n"
		"Ctrl+H:  Replace\n"
		"Ctrl+G:  Go to line\n"
		"Ctrl+]:  Matching brace\n"
		"Ctrl+F2, F2, Shift+F2:  Bookmark, next, previous\n"
		"Ctrl+Shift+G:  Open the header of this #include\n"
		"Ctrl+L, Ctrl+Shift+L:  Cut line, delete line\n"
		"Ctrl+U, Ctrl+Shift+U:  Lower case, upper case", "Keys", MB_OK, ICON_NONE);
}

void MainForm::OnAbout(Component *pSender)
{
	MessageBox::Show(this, TOS_APP_NAME " v" TOS_APP_VERSION " by " TOS_APP_COMPANY "\n\n" TOS_APP_DESCRIPTION, "About " TOS_APP_NAME, MB_OK,
		ICON_INFORMATION);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
