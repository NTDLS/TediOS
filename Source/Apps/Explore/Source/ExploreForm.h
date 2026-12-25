////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _EXPLORE_EXPLOREFORM_H_
#define _EXPLORE_EXPLOREFORM_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Explore, a Forms application laid out like the Explorer of Windows: the disks and their directories in a tree on the
        left, what is in the selected directory on the right.

    ExploreForm.cpp has the form, the tree and the list. Operations.cpp opens files, and connects the form to the commands for files that it shares
        with Desktop: FileCommands of the FileTools library. Refresh.cpp keeps the tree and the list the same as the disks.

    Where the bar between the tree and the list is, the widths of the columns, and the column that the list is sorted by, are kept in
        AppData\Explore\Settings.yaml.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Forms/Forms.h"
#include "../../../Common/FileTools/FileCommands.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_PATH_SIZE		512
#define MAX_DISKS			16
#define TREE_WIDTH			210
#define TOOLBAR_HEIGHT		32
#define DISK_TIME			500		//Milliseconds between two looks at the disks.

struct DIRECTORYWATCH;

class ExploreForm : public Form, private FileView {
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
	bool Before(const SYSFILEINFO *pA, const SYSFILEINFO *pB);	//In the list.
	void SortItems(SYSFILEINFO *pItems, int iCount);
	bool ReadItems(SYSFILEINFO **pOut, int *iOut);
	void FillList(void);					//The rows, from pItems.
	void LoadList(void);
	void PlaceControls(void);
	void SaveView(void);					//To AppData\Explore\Settings.yaml.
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
	void OnListSort(Component *pSender);
	void OnColumnResized(Component *pSender);
	void OnBar(Component *pSender);
	void OnViewOpening(Component *pSender);
	void OnShowExtensions(Component *pSender);
	void OnExit(Component *pSender);
	void OnDiskTimer(Component *pSender);
	void OnUp(Component *pSender);
	void OnRefresh(Component *pSender);
	void OnAddress(Component *pSender);
	void OnKeys(Component *pSender);
	void OnAbout(Component *pSender);
	void OnItemDrag(Component *pSender);
	void OnDragOver(Component *pSender);
	void OnDragDrop(Component *pSender);

protected:
	virtual bool OnKeyDown(const KEYPRESS *pKey);
	virtual void OnResize(void);

private:
	//Operations.cpp, a FileView:
	virtual Form *OwnerForm(void) { return this; }
	virtual void SelectedFiles(PathList *pOut);
	virtual void CurrentDirectory(char *sOut);
	virtual bool CanOpen(uint uSelected);
	virtual void OpenSelected(void);
	virtual void FileMoved(const char *sFrom, const char *sTo);
	virtual void FilesChanged(const char *sSelect);
	virtual void ShowStatus(const char *sText);

	void Open(int iItem);
	void OpenFile(const char *sPath);
	void OpenAddress(void);				//What the user typed as the path.
	void GoUp(void);
	bool DropDirectory(Component *pTarget, char *sOut);	//The directory that a drop on the tree or the list goes into.
	char **ReadNames(const char *sDirectory, int *iCount);	//The names in a directory, NULL if it failed.
	void FreeNames(char **sNames, int iCount);
	void Fail(const char *sWhat, const char *sPath);	//Displays the last error of the file system.

	MainMenu Menu;
	FileCommands Files;
	ContextMenu ItemMenu;		//On the list and the tree.
	ContextMenu DiskMenu;		//On a disk in the tree.
	MenuItem *pExtensionsItem;
	Button Up;
	Button Reload;
	TextBox Address;
	TreeView Tree;
	Splitter Bar;
	ListView List;
	StatusBar Status;
	int iCountPanel;
	int iDiskPanel;
	int iTreeWidth;

	SYSDISKINFO Disks[MAX_DISKS];
	int iDiskCount;
	Timer DiskTimer;			//Looks whether something has changed.
	bool bSyncing;				//The tree is being changed by Navigate(), not by the user.

	char sDirectory[MAX_PATH_SIZE];
	SYSFILEINFO *pItems;		//What is in it, in the order of the list: directories first.
	int iItemCount;
	char sListed[MAX_PATH_SIZE];	//The directory that they are of. sDirectory can be another one until Refresh().
	uint uSettingChecked;		//When the setting of the extensions was read.
	DIRECTORYWATCH *pWatches[2];	//For the disks of this PC, and the drives of a Remote Desktop client. NULL without memory.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
