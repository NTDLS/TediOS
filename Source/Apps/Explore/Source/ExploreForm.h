////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _EXPLORE_EXPLOREFORM_H_
#define _EXPLORE_EXPLOREFORM_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Explore, a Forms application laid out like the Explorer of Windows: the disks and their directories in a tree on the
        left, what is in the selected directory on the right.

    ExploreForm.cpp has the window, the tree and the list. Operations.cpp changes files: new directory, rename, delete,
        copy, cut and paste, and zip files. Refresh.cpp keeps the tree and the list the same as the disks.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Forms/Forms.h"
#include "../../../Common/Associations/OpenWith.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_PATH_SIZE		512
#define MAX_DISKS			16
#define TREE_WIDTH			210
#define TOOLBAR_HEIGHT		32
#define DISK_TIME			500		//Milliseconds between two looks at the disks.

struct DIRECTORYWATCH;

class ExploreForm : public Form {
public:
	ExploreForm(void);
	virtual ~ExploreForm(void);

	void Start(const char *sDirectory);	//Empty: the first hard disk.

private:
	//ExploreForm.cpp, the disks, the tree and the list:
	const SYSDISKINFO *DiskOf(const char *sPath);
	bool IsReadOnly(void);					//The current directory can not be changed.
	void NodePath(TreeNode *pNode, char *sOut);
	TreeNode *FindNode(const char *sPath, bool bRead = true);	//NULL if it is not there.
	bool Navigate(const char *sPath, bool bQuiet = false);
	static bool Before(const SYSFILEINFO *pA, const SYSFILEINFO *pB);	//In the list.
	bool ReadItems(SYSFILEINFO **pOut, int *iOut);
	void AddItem(int iIndex, const SYSFILEINFO *pInfo);
	void SetItemSize(int iIndex, const SYSFILEINFO *pInfo);
	void LoadList(void);
	void SelectName(const char *sName);		//In the list.
	void UpdateStatus(void);
	void UpdatePanels(void);
	bool TreeIsSource(void);				//The tree has the focus: commands work on the current directory.

	//Refresh.cpp:
	void Refresh(void);
	void UpdateDisks(void);
	void UpdateDirectories(TreeNode *pNode);
	void UpdateOpen(TreeNode *pNode);
	void SyncNodes(TreeNode *pParent, char **sNames, const uint *pIcons, int iCount);
	bool UpdateList(void);
	void StartWatching(void);
	void Watch(const char *sPath);
	void WatchOpen(TreeNode *pNode);
	bool CompareWatched(DIRECTORYWATCH *pWatch);
	void CheckChanges(void);
	bool IsSilent(const char *sPath);

	void OnTreeSelect(Component *pSender);
	void OnTreeExpand(Component *pSender);
	void OnListSelect(Component *pSender);
	void OnListActivate(Component *pSender);
	void OnFileOpening(Component *pSender);
	void OnOpenWith(Component *pSender);
	void OnEditOpening(Component *pSender);
	void OnOpen(Component *pSender);
	void OnNewDirectory(Component *pSender);
	void OnRename(Component *pSender);
	void OnDelete(Component *pSender);
	void OnExit(Component *pSender);
	void OnCopy(Component *pSender);
	void OnCut(Component *pSender);
	void OnPaste(Component *pSender);
	void OnDiskTimer(Component *pSender);
	void OnExtract(Component *pSender);
	void OnAddToZip(Component *pSender);
	void OnUp(Component *pSender);
	void OnRefresh(Component *pSender);
	void OnKeys(Component *pSender);
	void OnAbout(Component *pSender);
	void OnItemDrag(Component *pSender);
	void OnDragOver(Component *pSender);
	void OnDragLeave(Component *pSender);
	void OnDragDrop(Component *pSender);
	void OnDropMove(Component *pSender);
	void OnDropCopy(Component *pSender);

protected:
	virtual bool OnKeyDown(const KEYPRESS *pKey);

private:
	//Operations.cpp:
	void Open(int iItem);
	void StartWith(const char *sApplication, const char *sArguments);	//In the current directory.
	void OpenFile(const char *sPath);
	void GoUp(void);
	void NewDirectory(void);
	void Rename(void);
	void Delete(void);
	void ToClipboard(bool bCut);
	void Paste(const char *sDirectory);
	void Transfer(char **sSources, int iCount, const char *sDirectory, bool bMove);
	bool AreZips(char **sPaths, int iCount);	//All of them are zip files.
	void ExtractHere(void);
	uint Extract(const char *sZip, uint *uFailed, char *sError, int iSize);	//How many files it extracted.
	void AddToZip(void);
	static bool ZipProgress(void *pUser, const char *sName, uint uDone, uint uTotal);	//ZIPPROGRESS, pUser is the form.
	bool DropDirectory(Component *pTarget, char *sOut);	//The directory that a drop on the tree or the list goes into.
	uint DropEffect(const char *sDirectory);			//DRAG_*: what dropping the dragged items there does.
	bool CanDrop(const char *sDirectory, bool bMove);
	void DropDone(void);								//Forgets what was dragged.
	static void Describe(char **sPaths, int iCount, char *sOut, int iSize);	//"Notes.txt", or "3 items".
	int GetSources(char ***sOut);	//What the command works on, as full paths. Free them with FreePaths().
	void FreePaths(char **sPaths, int iCount);
	bool DeleteTree(const char *sPath);	//Displays the error if it failed.
	static bool CopyProgress(FILEOPERATION *pOperation);	//FILEOPERATION.OnProgress, pUserData is the form.
	char **ReadNames(const char *sDirectory, int *iCount);	//The names in a directory, NULL if it failed.
	void Fail(const char *sWhat, const char *sPath);	//Displays the last error of the file system.
	void Fail(const FILEOPERATION *pOperation);			//Displays why copying or deleting failed, nothing if it was stopped.
	void Message(const char *sCaption, const char *sText);
	bool InputName(const char *sCaption, const char *sPrompt, char *sName, int iSize);	//Asks until it is valid.
	void ShowProgress(const char *sWhat, const char *sName, ui64 uDone, ui64 uTotal);	//In the status bar.

	MainMenu Menu;
	OpenWithMenu OpenWith[2];
	MenuItem *OpenItem[2];		//[0] on the menu bar, [1] on the menu of the right button.
	MenuItem *NewDirectoryItem[2];
	MenuItem *RenameItem[2];
	MenuItem *DeleteItem[2];
	MenuItem *CopyItem[2];
	MenuItem *CutItem[2];
	MenuItem *PasteItem[2];
	MenuItem *ExtractItem[2];
	MenuItem *AddToZipItem[2];
	ContextMenu ItemMenu;		//On the list and the tree.
	Button Up;
	Button Reload;
	Label PathLabel;
	TreeView Tree;
	ListBox List;
	StatusBar Status;
	int iCountPanel;
	int iDiskPanel;

	SYSDISKINFO Disks[MAX_DISKS];
	int iDiskCount;
	Timer DiskTimer;			//Looks whether something has changed.
	bool bSyncing;				//The tree is being changed by Navigate(), not by the user.

	char sDirectory[MAX_PATH_SIZE];
	SYSFILEINFO *pItems;		//What is in it, in the order of the list: directories first, by name.
	int iItemCount;
	char sListed[MAX_PATH_SIZE];	//The directory that they are of. sDirectory can be another one until Refresh().
	bool bUpdatingList;
	bool bListSelected;			//Meanwhile, the selection or what the status bar says about it has changed.
	DIRECTORYWATCH *pWatches[2];	//For the disks of this PC, and the drives of a Remote Desktop client. NULL without memory.

	const char *sZipWhat;		//While a zip file is made or extracted: "Zipping" or "Extracting".
	ui64 uZipDone;				//Bytes of the files that are done, the current file not included.
	ui64 uZipFile;				//The size of the current file.
	ui64 uZipTotal;
	uint uZipShown;				//When the status bar was drawn, drawing it for each small file would take most of the time.
	bool bZipStop;				//Cancelled.

	char **sDragged;			//Full paths, while they are dragged.
	int iDragCount;
	ContextMenu DropMenu;		//After dragging with the right button.
	MenuItem *DropMoveItem;
	MenuItem *DropCopyItem;
	char sDropDirectory[MAX_PATH_SIZE];
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
