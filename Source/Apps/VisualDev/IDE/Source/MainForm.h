////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _VISUALDEV_MAINFORM_H_
#define _VISUALDEV_MAINFORM_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    MainForm: the form of Visual Dev. The project is at the left, the files in tabs, and the output at the bottom. The keys are those of
        Visual C++ 6.0.

    Its functions are in several files: MainForm.cpp has the controls and menus, MainFormDocuments.cpp the tabs, editing and finding,
        MainFormProject.cpp the project, MainFormBuild.cpp building and running, and MainFormDebug.cpp debugging.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Forms/Forms.h"

#include "../../Project/Project.h"
#include "DebugPane.h"
#include "Document.h"
#include "Dialogs.h"
#include "FileSearch.h"
#include "OutputPane.h"
#include "ProjectPane.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//What happens when the build was successful.
enum AFTERBUILD {
	AFTER_NOTHING = 0,
	AFTER_EXECUTE,		//Run it on its own.
	AFTER_GO,			//Debug it.
	AFTER_STEP,			//The same, and it stops at the first line.
	AFTER_CURSOR		//At the line with the cursor.
};

class MainForm : public Form {
public:
	MainForm(void);
	virtual ~MainForm(void);
	void Start(const char *sFile);	//Opens it, or the last project when it is empty.

protected:
	virtual void OnResize(void);
	virtual bool OnClosing(void);
	virtual bool OnKeyDown(const KEYPRESS *pKey);	//What the menus and the control with the focus did not want.

private:
	//MainForm.cpp
	void AddMenus(void);
	void AddKeys(void);
	void AddTools(void);
	void AddControls(void);
	void PlaceControls(void);
	void UpdateState(void);
	void ShowMessage(const char *sText);	//In the status bar.
	void ShowError(const String &Text);
	void LoadSettings(void);
	void SaveSettings(void);
	void OnBar(Component *pSender);
	void OnOutputBar(Component *pSender);
	void OnValueBar(Component *pSender);
	void OnHint(Component *pSender);
	void OnShowProject(Component *pSender);
	void OnShowOutput(Component *pSender);
	void OnLineNumbers(Component *pSender);
	void OnViewMenu(Component *pSender);
	void OnActivated(Component *pSender);
	void OnExit(Component *pSender);
	void OnKeyHelp(Component *pSender);
	void OnAbout(Component *pSender);

	//MainFormDocuments.cpp
	Document *Current(void);				//NULL without one.
	ScintillaEditor *FocusedEditor(void);		//That of the output, or of the current document.
	EditTarget *FocusedTarget(void);		//The same, or the box in which a value is typed.
	Document *AddDocument(void);			//A new tab, selected.
	Document *OpenDocument(const String &Path, bool bQuiet = false);	//Or selects its tab. NULL, after a message, if that is not possible.
	int IndexOfPath(const String &Path);	//-1 if it is not open.
	void ShowTabText(uint uDocument);		//With a "*" when it was changed.
	bool SaveDocument(Document *pDocument, bool bAsk);	//bAsk: for the name. False if it was not saved.
	bool SaveAll(void);						//Those with a name.
	bool AskToSave(Document *pDocument);	//Before it is closed. False: do not close it.
	bool CloseDocument(uint uDocument);
	bool CloseAll(void);
	void GoTo(const String &Path, int iLine, int iColumn);
	void FindAgain(bool bOpposite);
	String FindHeader(const String &Name, bool bSystem);
	void OnTab(Component *pSender);
	void OnCloseTab(Component *pSender);
	void OnCursor(Component *pSender);
	void OnChanged(Component *pSender);
	void OnNew(Component *pSender);
	void OnOpen(Component *pSender);
	void OnSave(Component *pSender);
	void OnSaveAs(Component *pSender);
	void OnSaveAll(Component *pSender);
	void OnClose(Component *pSender);
	void OnCloseAll(Component *pSender);
	void OnNextTab(Component *pSender);
	void OnPreviousTab(Component *pSender);
	void OnDocumentsMenu(Component *pSender);
	void OnPickDocument(Component *pSender);
	void OnEditMenu(Component *pSender);
	void OnUndo(Component *pSender);
	void OnRedo(Component *pSender);
	void OnCut(Component *pSender);
	void OnCopy(Component *pSender);
	void OnPaste(Component *pSender);
	void OnSelectAll(Component *pSender);
	void OnCutLine(Component *pSender);
	void OnDeleteLine(Component *pSender);
	void OnUpperCase(Component *pSender);
	void OnLowerCase(Component *pSender);
	void OnFind(Component *pSender);
	void OnFindNext(Component *pSender);
	void OnFindPrevious(Component *pSender);
	void OnFindWord(Component *pSender);
	void OnFindWordUp(Component *pSender);
	void OnReplace(Component *pSender);
	void OnFindInFiles(Component *pSender);
	void OnGoToLine(Component *pSender);
	void OnBrace(Component *pSender);
	void OnBookmark(Component *pSender);
	void OnNextBookmark(Component *pSender);
	void OnPreviousBookmark(Component *pSender);
	void OnClearBookmarks(Component *pSender);
	void OnOpenHeader(Component *pSender);
	void OnCodeMenu(Component *pSender);
	void CheckDisk(void);					//Files that another application has changed.

	//MainFormProject.cpp
	bool OpenProject(const String &Path);
	bool CloseProject(void);				//False if the user does not want to.
	bool SaveProject(void);
	void AddRecent(const String &Path);
	void ReadRecent(void);
	String TabsPath(void);					//The file with the tabs that were open.
	void SaveTabs(void);
	void LoadTabs(void);
	bool PickFolder(uint *pFolder);			//The one of the selected item.
	void OnNewProject(Component *pSender);
	void OnOpenProject(Component *pSender);
	void OnCloseProject(Component *pSender);
	void OnRecentMenu(Component *pSender);
	void OnRecent(Component *pSender);
	void OnProjectMenu(Component *pSender);
	void OnItemActivated(Component *pSender);
	void OnOpenItem(Component *pSender);
	void OnNewFile(Component *pSender);
	void OnAddFile(Component *pSender);
	void OnNewFolder(Component *pSender);
	void OnRenameItem(Component *pSender);
	void OnRemoveItem(Component *pSender);
	void OnSettings(Component *pSender);
	void OnDragItem(Component *pSender);
	void OnDragOver(Component *pSender);
	void OnDrop(Component *pSender);

	//MainFormBuild.cpp
	bool Build(const char *sOption, AFTERBUILD eAfter);	//sOption: for vdbuild. False if it did not start.
	void ReadBuild(void);
	void ReadApplication(void);
	void EndBuild(int iExitCode);
	void Run(AFTERBUILD eHow);
	bool StopApplication(bool bAsk);		//False: it still runs, and the user wants that.
	void MarkErrors(Document *pDocument);	//Of the last build, in its lines.
	bool GoToError(int iStep);				//1 is the next one, -1 the one before.
	bool IsRunning(void);
	void OnBuildMenu(Component *pSender);
	void OnCompile(Component *pSender);
	void OnBuild(Component *pSender);
	void OnRebuild(Component *pSender);
	void OnClean(Component *pSender);
	void OnStopBuild(Component *pSender);
	void OnExecute(Component *pSender);
	void OnStop(Component *pSender);
	void OnNextError(Component *pSender);
	void OnPreviousError(Component *pSender);
	void OnOutputLine(Component *pSender);
	void OnTimer(Component *pSender);

	//MainFormDebug.cpp
	void Debug(AFTERBUILD eStart, DEBUGOPERATION eOperation);
	bool PrepareDebugger(const String &Path, AFTERBUILD eStart);
	void HasContinued(void);
	void ShowDebugState(void);
	void StopDebugger(void);
	void PollDebugger(void);
	void ClearPlace(void);
	void ShowPlace(void);
	void ReadBreakpoints(Document *pDocument);
	void ShowBreakpoints(Document *pDocument);
	void MoveBreakpoints(const String &From, const String &To);
	void ToggleBreakpoint(int iLine);
	void OnFrameChosen(Component *pSender);
	void OnMarkClicked(Component *pSender);
	void OnBreakpoint(Component *pSender);
	void OnClearBreakpoints(Component *pSender);
	void OnGo(Component *pSender);
	void OnStepInto(Component *pSender);
	void OnStepOver(Component *pSender);
	void OnStepOut(Component *pSender);
	void OnRunToCursor(Component *pSender);
	void OnBreak(Component *pSender);
	void OnRestart(Component *pSender);
	void OnShowPlace(Component *pSender);
	void OnQuickWatch(Component *pSender);

	Project Work;
	List<String> Recent;
	List<Document *> Documents;				//In the order of the tabs.
	uint uUntitled;							//For their names.
	FINDSETTINGS FindWhat;
	FileSearch Search;
	bool bBusy;								//A message is open: it does not ask twice.

	PipedProcess *pBuild;					//vdbuild, NULL when there is none.
	AFTERBUILD eAfterBuild;
	PipedProcess *pApplication;				//What F5 started, with its text in the output.
	uint uConsoleId;						//Or the form that a console application runs in, 0 for none.
	bool bDebugged;							//One of these two was started for the debugger.
	Debugger Target;
	int iErrorLine;							//In the output of the build, -1 before the first.
	Timer Poll;

	MainMenu Menu;
	ContextMenu MoreKeys;					//Other keys for items of the menus.
	ToolBar Tools;
	StatusBar Status;
	int iPlacePanel;
	int iModePanel;
	Splitter Bar;
	Splitter OutputBar;
	ProjectPane Pane;
	TabStrip Tabs;
	Panel Empty;							//Behind the editors.
	OutputPane Output;
	Splitter ValueBar;
	DebugPane Values;						//At the right of the output, while something is debugged.
	ContextMenu PaneMenu;
	ContextMenu TabMenu;
	ContextMenu CodeMenu;
	int iPaneWidth;
	int iOutputHeight;
	int iValueWidth;
	bool bValues;
	bool bPane;
	bool bOutput;
	bool bLineNumbers;

	//The items that are not always possible.
	MenuItem *pSaveItem;
	MenuItem *pSaveAsItem;
	MenuItem *pSaveAllItem;
	MenuItem *pCloseItem;
	MenuItem *pCloseProjectItem;
	ContextMenu *pRecentMenu;
	MenuItem *pUndoItem;
	MenuItem *pRedoItem;
	MenuItem *pCutItem;
	MenuItem *pCopyItem;
	MenuItem *pPasteItem;
	List<MenuItem *> CodeItems;				//Those that need a document.
	MenuItem *pPaneItem;
	MenuItem *pOutputItem;
	MenuItem *pNumbersItem;
	List<MenuItem *> ProjectItems;			//Those that need a project.
	MenuItem *pCompileItem;
	List<MenuItem *> BuildItems;			//Those that need a project, while nothing is built.
	MenuItem *pStopBuildItem;
	MenuItem *pStopItem;
	MenuItem *pGoItem;
	MenuItem *pRestartItem;
	MenuItem *pBreakItem;
	List<MenuItem *> StepItems;				//Those that go on, or start it.
	List<MenuItem *> StoppedItems;			//Those that need a stopped application.
	ContextMenu *pDocumentsMenu;
	MenuItem *pOpenItemItem;
	MenuItem *pRenameItem;
	MenuItem *pRemoveItem;
	MenuItem *pOpenHeaderItem;
	MenuItem *pCodeCutItem;
	MenuItem *pCodeCopyItem;
	MenuItem *pCodePasteItem;
	ToolBarButton *pSaveButton;
	ToolBarButton *pSaveAllButton;
	ToolBarButton *pUndoButton;
	ToolBarButton *pRedoButton;
	ToolBarButton *pFindButton;
	ToolBarButton *pCompileButton;
	ToolBarButton *pBuildButton;
	ToolBarButton *pStopBuildButton;
	ToolBarButton *pExecuteButton;
	ToolBarButton *pGoButton;
	ToolBarButton *pStopButton;
	ToolBarButton *pBreakButton;
	ToolBarButton *pBreakpointButton;
	ToolBarButton *pStepIntoButton;
	ToolBarButton *pStepOverButton;
	ToolBarButton *pStepOutButton;
	ToolBarButton *pQuickWatchButton;
	ToolBarButton *pSettingsButton;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
