////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILEMANAGER_H_
#define _FILEMANAGER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    A graphical file manager, laid out like the Explorer of Windows: the disks and their directories on the left, the
        contents of the selected directory on the right.

    FileManager.cpp has the layout, the drawing and the input, Operations.cpp changes files, Prompts.cpp asks the user.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Types.H"
#include "../../../Common/SysCall.H"
#include "../../../Common/Application/API/Preferences.h"

#include "../../../Common/UI/Canvas.h"
#include "../../../Common/UI/Dialogs.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_PATH_SIZE		512
#define MAX_DRAG_WIDTH		360

//Sizes, in pixels.
#define ROW_HEIGHT			18
#define SCROLL_WIDTH		14
#define TITLE_HEIGHT		24
#define TOOLBAR_HEIGHT		32
#define STATUS_HEIGHT		22
#define HEADER_HEIGHT		20
#define TREE_INDENT			16
#define LABEL_HEIGHT		20

#define DRAG_DISTANCE		5

//The other colors are in "Common/UI/Theme.h".
#define COLOR_DROP			RGB(255, 226, 140)

//Where the mouse button went down.
#define PRESS_NONE			0
#define PRESS_TREE			1
#define PRESS_LIST			2
#define MAX_DISKS			16
#define MAX_TREE_NODES		1024

#define FOCUS_TREE			0
#define FOCUS_LIST			1

//What the toolbar, the menus and the keys can do.
enum FILEMANAGERACTION {
	ACTION_NONE = 0,
	ACTION_OPEN,
	ACTION_UP,
	ACTION_NEWDIRECTORY,
	ACTION_RENAME,
	ACTION_DELETE,
	ACTION_COPY,
	ACTION_CUT,
	ACTION_PASTE,
	ACTION_REFRESH,
	ACTION_ABOUT,
	ACTION_EXIT,
	ACTION_COPYHERE,	//Only in the menu after dragging with the right button.
	ACTION_MOVEHERE
};

//A disk or a directory in the tree on the left. The tree is a list in the order that it is drawn: the parent of a node is
//	the closest node above it with one less depth.
typedef struct _tag_Tree_Node {
	char sName[FILE_MAX_NAME];	//"C:" for a disk.
	int iDisk;					//Index in Disks, for every node.
	byte uDepth;				//0 for a disk.
	bool bExpanded;
	bool bEmpty;				//It has been expanded once, and has no directories.
} TREENODE;

//A file or directory in the list on the right.
typedef struct _tag_List_Item {
	SYSFILEINFO Info;
	bool bSelected;
} LISTITEM;

//A rectangle of the screen that does something when it is clicked.
typedef struct _tag_Button {
	const char *sText;
	FILEMANAGERACTION Action;
	int iX;
	int iWidth;
} TOOLBUTTON;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class FileManager {
public:
	bool Initialize(int iWidth, int iHeight, const char *sStartDirectory); //sStartDirectory can be empty.
	void Run(void);
	void Destroy(void);

	//Prompts.cpp, also used by Operations.cpp:
	void Message(const char *sTitle, const char *sText);
	bool Confirm(const char *sTitle, const char *sText);
	int Ask(const char *sTitle, const char *sText, const char **sButtons, int iButtons); //-1 if cancelled.
	bool InputText(const char *sTitle, const char *sPrompt, char *sInOut, int iMaxSize);
	void ShowProgress(const char *sTitle, const char *sText, uint uDone, uint uTotal);
	bool Cancelled(void); //Esc was pressed during a long operation.

private:
	//FileManager.cpp, layout and drawing:
	void Layout(void);
	void Draw(void);
	void DrawTitle(void);
	void DrawToolbar(void);
	void DrawTree(void);
	void DrawList(void);
	void DrawStatus(void);
	void DrawScrollBar(int iX, int iY, int iHeight, int iTotal, int iVisible, int iTop);
	void DrawIcon(int iX, int iY, const SYSFILEINFO *pInfo);
	void DrawDiskIcon(int iX, int iY, const SYSDISKINFO *pDisk);
	void DrawButton(int iX, int iY, int iWidth, int iHeight, const char *sText, bool bEnabled, bool bPressed);
	bool IsEnabled(FILEMANAGERACTION Action);

	//FileManager.cpp, input:
	void HandleKey(const KEYPRESS *pKey);
	void HandleTreeKey(const KEYPRESS *pKey);
	void HandleListKey(const KEYPRESS *pKey);
	void HandleMouse(const MOUSEEVENT *pEvent);
	void HandleLeftDown(const MOUSEEVENT *pEvent);
	void HandleLeftUp(const MOUSEEVENT *pEvent);
	void HandleRightDown(const MOUSEEVENT *pEvent);
	void HandleMove(const MOUSEEVENT *pEvent);
	void HandleWheel(const MOUSEEVENT *pEvent);
	int TreeRowAt(int iX, int iY);	//-1 if there is none.
	int ListRowAt(int iX, int iY);	//-1 if there is none.
	FILEMANAGERACTION ButtonAt(int iX, int iY);
	void MoveCursor(int iItem, bool bExtend);
	void SelectOnly(int iItem);
	void SelectRange(int iFrom, int iTo);
	void JumpToLetter(char cLetter);
	void ScrollList(int iRows);
	void ScrollTree(int iRows);
	void KeepCursorVisible(void);
	void KeepTreeVisible(void);

	//FileManager.cpp, drag and drop:
	void StartDrag(int iX, int iY);
	void MoveDrag(int iX, int iY);
	void EndDrag(int iX, int iY, bool bAsk);
	void DrawDragLabel(int iX, int iY);
	void HideDragLabel(void);
	bool DropTarget(int iX, int iY, char *sOut);	//The directory under the pointer, if something can be dropped there.

	//FileManager.cpp, disks, tree and list:
	void LoadDisks(void);
	void BuildTree(void);
	void NodePath(int iNode, char *sOut);
	int ParentNode(int iNode);
	void Expand(int iNode);
	void Collapse(int iNode);
	int FindNode(const char *sPath);	//Expands the tree on the way. -1 if it is not there.
	bool Navigate(const char *sPath);
	void LoadList(void);
	void Refresh(void);	//After changes: reads the disks, the tree and the list again, and keeps the selection.
	const SYSDISKINFO *CurrentDisk(void);
	bool IsReadOnly(void);
	int SelectedCount(void);

	//Operations.cpp:
	void DoAction(FILEMANAGERACTION Action, int iListItem); //iListItem: what was right-clicked, or -1.
	void ShowAbout(void);
	void ShowContextMenu(int iX, int iY, int iListItem);
	void Open(int iItem);
	//In the current directory of File Manager. Text applications get a moment to be read before File Manager comes back.
	void RunApplication(const char *sPath, const char *sArguments, bool bGraphical);
	void EditFile(const char *sPath);
	void GoUp(void);
	void NewDirectory(void);
	void Rename(void);
	void Delete(void);
	void ToClipboard(bool bCut);
	void Paste(const char *sDirectory);
	void Transfer(char **sSources, int iCount, const char *sDirectory, bool bMove);
	int GetSources(char ***sOut);	//The selected items as full paths. Free them with FreePaths().
	void FreePaths(char **sPaths, int iCount);
	bool DeleteTree(const char *sPath);	//Displays the error if it failed.
	char **ReadNames(const char *sDirectory, int *iCount);	//The names in a directory, NULL if it failed.
	void Fail(const char *sWhat, const char *sPath);	//Displays the last error of the file system.
	void Fail(const FILEOPERATION *pOperation);			//Displays why copying or deleting failed, nothing if it was stopped.

	//Prompts.cpp, using "Common/UI/Dialogs.h":
	FILEMANAGERACTION ContextMenu(int iX, int iY, const FILEMANAGERACTION *pActions, int iCount);

	Canvas Screen;
	Dialogs UI;
	int iWidth;
	int iHeight;
	bool bExit;
	bool bDirty;			//Draw() is needed.

	//Layout, in pixels:
	int iPaneTop;
	int iPaneBottom;
	int iTreeWidth;
	int iListX;
	int iListRowsTop;
	int iTreeRows;			//That fit on the screen.
	int iListRows;
	int iNameWidth;
	int iSizeRight;
	int iDateX;
	TOOLBUTTON Buttons[10];
	int iButtonCount;

	//Disks and tree:
	SYSDISKINFO Disks[MAX_DISKS];
	int iDiskCount;
	TREENODE *pNodes;
	int iNodeCount;
	int iTreeCursor;		//The node of the current directory.
	int iTreeTop;			//The first node that is visible.

	//The current directory:
	char sDirectory[MAX_PATH_SIZE];
	char sListError[128];	//Displayed instead of the files if the directory could not be read.
	LISTITEM *pItems;
	int iItemCount;
	int iItemSpace;
	int iCursor;			//The item with the keyboard focus, -1 if there are none.
	int iAnchor;			//Where Shift+click and Shift+arrows start.
	int iListTop;
	int iFocus;				//FOCUS_*

	//Mouse:
	uint uLastClickTicks;
	Preferences *pPrefs;	//A pointer, because the constructors of global objects do not run.
	int iLastClickItem;
	bool bLastClickTree;
	bool bPressPending;		//A button is down on an item, which may become a drag.
	bool bPressRight;		//It is the right button.
	bool bSelectOnUp;		//Clicked on a selected item: select only that one, unless it becomes a drag.
	bool bDeselectOnUp;		//Ctrl+clicked on a selected item: remove it from the selection, unless it becomes a drag.
	int iPressArea;			//PRESS_*
	int iPressItem;
	int iPressX;
	int iPressY;
	bool bDragging;
	bool bRightDrag;
	char sDropTarget[MAX_PATH_SIZE];
	int iDropNode;			//What the drop target looks like, -1 if it is not in the tree or the list.
	int iDropItem;
	ushort uDragModifiers;	//KEYMOD_* during the last mouse event.
	uint *pDragSave;		//What is under the label while dragging.
	int iDragX;
	int iDragY;
	int iDragWidth;
	bool bDragShown;

	//Clipboard:
	char **sClipboard;
	int iClipCount;
	bool bClipCut;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
