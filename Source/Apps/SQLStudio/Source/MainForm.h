///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SQLSTUDIO_MAINFORM_H_
#define _SQLSTUDIO_MAINFORM_H_
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    MainForm: the tables of the database at the left, and at the right the rows of the selected one or the statements to execute and
        their results.
*/
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Database.h"
#include "SQLHighlighter.h"

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TABLE_NAME_SIZE		256

class MainForm : public Form {
public:
	MainForm(void);
	virtual ~MainForm(void);
	void Start(const char *sPath);	//Opens this database, "" for none.

protected:
	virtual bool OnClosing(void);
	virtual void OnResize(void);

private:
	//The form.
	void AddMenus(void);
	void AddControls(void);
	void AddButton(Button *pButton, const char *sText, int iWidth, void (MainForm::*pMethod)(Component *));
	void PlaceControls(void);
	void UpdateState(void);			//The title, the status bar and what can be clicked.
	void ShowError(const char *sText);
	void OnBar(Component *pSender);
	void OnQueryBar(Component *pSender);
	void OnTab(Component *pSender);
	void OnAbout(Component *pSender);
	void OnExit(Component *pSender);

	//The database.
	bool OpenDatabase(const char *sPath, bool bCreate);
	void CloseDatabase(void);
	bool AskToStop(void);			//False if a job still runs.
	bool AskToSave(void);			//False to stay.
	bool SaveChanges(void);
	void OnNew(Component *pSender);
	void OnOpen(Component *pSender);
	void OnSave(Component *pSender);
	void OnRollback(Component *pSender);
	void OnRefresh(Component *pSender);

	//Jobs.
	void WaitForJob(void);			//For a moment. The timer looks after those that take longer.
	void JobDone(DATABASEJOB eJob);
	void OnTimer(Component *pSender);
	void OnStop(Component *pSender);

	//The tables.
	void FillTree(void);
	TreeNode *AddGroup(const char *sName, const char *sType);
	int SelectedObject(void);		//The row in Objects(), -1 if it is something else.
	int FindTable(void);			//The row of the table that is browsed, -1 if it is gone.
	void OnTreeSelect(Component *pSender);
	void OnTreeActivated(Component *pSender);
	void OnTreeMenu(Component *pSender);
	void OnBrowseObject(Component *pSender);
	void OnSelectStatement(Component *pSender);
	void OnShowStatement(Component *pSender);

	//The rows of a table.
	void Browse(void);				//Reads the page, if it can be seen. Otherwise later.
	void GoToPage(sqlite3_int64 iFirst);
	void ShowPage(void);
	void OnFirst(Component *pSender);
	void OnPrevious(Component *pSender);
	void OnNext(Component *pSender);
	void OnLast(Component *pSender);
	void OnSort(Component *pSender);

	//Statements.
	void ShowResults(void);
	void ShowErrorPlace(void);
	bool LoadScript(const char *sPath);
	bool SaveScript(const char *sPath);
	void OnRun(Component *pSender);
	void OnResultTab(Component *pSender);
	void OnOpenScript(Component *pSender);
	void OnSaveScript(Component *pSender);
	void OnEditorMenu(Component *pSender);
	void OnCut(Component *pSender);
	void OnCopy(Component *pSender);
	void OnPaste(Component *pSender);
	void OnSelectAll(Component *pSender);

	//The menu of both grids.
	DataGrid *ActiveGrid(void);
	void OnGridMenu(Component *pSender);
	void OnShowValue(Component *pSender);
	void OnCopyValue(Component *pSender);
	void OnCopyRow(Component *pSender);

	Database Data;
	Timer JobTimer;
	bool bFilling;					//The tree is being filled: its events mean nothing.

	char sSchema[8];				//Of the table that is browsed.
	char sTable[TABLE_NAME_SIZE];	//"" for none.
	sqlite3_int64 iFirst;			//Its first row that is displayed.
	sqlite3_int64 iTotal;			//Its rows, -1 if they have to be counted.
	int iSort;						//-1 for none.
	bool bSortDown;
	bool bBrowseLater;				//The page is not up to date.
	TEXTPOS ScriptStart;			//Where the statements that were executed start in the editor.

	int iTreeWidth;
	int iEditorHeight;

	MainMenu Menu;
	MenuItem *pNewItem;
	MenuItem *pOpenItem;
	MenuItem *pSaveItem;
	MenuItem *pRollbackItem;
	MenuItem *pRefreshItem;
	MenuItem *pRunItem;
	MenuItem *pStopItem;
	StatusBar Status;
	int iStatePanel;

	Button OpenButton;
	Button SaveButton;
	Button RollbackButton;
	Button RunButton;
	Button StopButton;

	TreeView Tree;
	ContextMenu TreeMenu;
	MenuItem *pBrowseObjectItem;
	MenuItem *pSelectStatementItem;
	MenuItem *pShowStatementItem;
	Splitter Bar;
	TabStrip Tabs;

	Panel BrowsePage;
	DataGrid Rows;
	Button FirstButton;
	Button PreviousButton;
	Button NextButton;
	Button LastButton;
	Label RowsLabel;

	Panel QueryPage;
	SQLHighlighter SQLColors;
	SyntaxEditor Editor;
	ContextMenu EditorMenu;
	MenuItem *pCutItem;
	MenuItem *pCopyItem;
	MenuItem *pPasteItem;
	Splitter QueryBar;
	TabStrip ResultTabs;
	DataGrid Results;
	TextEditor Messages;

	ContextMenu GridMenu;
	MenuItem *pShowValueItem;
	MenuItem *pCopyValueItem;
	MenuItem *pCopyRowItem;
};

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
