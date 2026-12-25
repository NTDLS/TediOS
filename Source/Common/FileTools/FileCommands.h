////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILETOOLS_FILECOMMANDS_H_
#define _FILETOOLS_FILECOMMANDS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What a user can do with files: the menu of the right button, its shortcuts, and drag and drop. Explore and Desktop share it, so that both
        have the same commands and ask the same questions.

    A form or control that displays files implements FileView, which says what is selected and gets told what has changed:

            class ExploreForm : public Form, private FileView { ... };

            this->Files.SetView(this);
            this->Files.AddTo(&this->ItemMenu, FILECOMMANDS_ITEM, false);
            this->List.SetContextMenu(&this->ItemMenu);

    AddTo() adds the commands that it is asked for, in the order that they have here, with a line between their groups. Call it for each menu. Before
        a menu is displayed, the commands that can not be used now are disabled.

    Drag and drop: call Drag() for ItemDrag, DragOver() for DragOver and Drop() for DragDrop. The left button moves, with Ctrl it copies. With
        the right button a menu asks.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Forms/Forms.h"
#include "../Associations/OpenWith.h"
#include "FilePaths.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define FILECOMMAND_OPEN			0x0001
#define FILECOMMAND_OPEN_WITH		0x0002
#define FILECOMMAND_CUT				0x0004
#define FILECOMMAND_COPY			0x0008
#define FILECOMMAND_PASTE			0x0010
#define FILECOMMAND_COPY_NAME		0x0020
#define FILECOMMAND_COPY_PATH		0x0040
#define FILECOMMAND_RENAME			0x0080
#define FILECOMMAND_DELETE			0x0100
#define FILECOMMAND_EXTRACT			0x0200
#define FILECOMMAND_ADD_TO_ZIP		0x0400
#define FILECOMMAND_NEW_DIRECTORY	0x0800
#define FILECOMMAND_DISK_PROPERTIES	0x1000

//For files and directories, and for an empty place between them.
#define FILECOMMANDS_ITEM	(FILECOMMAND_OPEN | FILECOMMAND_OPEN_WITH | FILECOMMAND_CUT | FILECOMMAND_COPY | FILECOMMAND_PASTE | \
	FILECOMMAND_COPY_NAME | FILECOMMAND_COPY_PATH | FILECOMMAND_RENAME | FILECOMMAND_DELETE | FILECOMMAND_EXTRACT | FILECOMMAND_ADD_TO_ZIP | \
	FILECOMMAND_NEW_DIRECTORY)
#define FILECOMMANDS_EMPTY	(FILECOMMAND_PASTE | FILECOMMAND_COPY_PATH | FILECOMMAND_NEW_DIRECTORY)

#define FILECOMMANDS_MAX_ITEMS		64	//In all of its menus.
#define FILECOMMANDS_MAX_MENUS		8

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//What displays the files.
class FileView {
public:
	virtual ~FileView(void) { }

	virtual Form *OwnerForm(void) = 0;						//For messages.
	virtual void SelectedFiles(PathList *pOut) = 0;			//Complete paths.
	virtual void CurrentDirectory(char *sOut) = 0;			//Where new and pasted files go. Room for APPLICATION_MAX_PATH.
	virtual bool CanOpen(uint uSelected) { return uSelected == 1; }
	virtual void OpenSelected(void) = 0;

	virtual void FileMoved(const char *sFrom, const char *sTo) { }	//Also when it has another name now. sTo is NULL when it was deleted.
	virtual void FilesChanged(const char *sSelect) = 0;		//Display them again. sSelect is the name of the new one in the directory, or NULL.
	virtual void ShowStatus(const char *sText) { }			//Something was done.
	virtual void ProcessStarted(uint uId) { }

	//The dragged files are in its directory already, and are dropped there: a view where each has its place puts them there.
	virtual bool CanArrange(void) { return false; }
	virtual void Arrange(const char *const *sPaths, uint uCount) { }
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class FileCommands : public Component {
public:
	FileCommands(void);
	virtual ~FileCommands(void);

	void SetView(FileView *pView) { this->pView = pView; }
	void AddTo(ContextMenu *pMenu, uint uCommands, bool bShortcuts);	//FILECOMMAND_*. With bShortcuts its items have their shortcuts.
	void Run(uint uCommand);				//As if it was chosen, nothing if it can not be used now.

	void Drag(Control *pSource);			//The selected files.
	//sDirectory is what is under the mouse, sName how that is displayed. NULL if nothing can be dropped there.
	void DragOver(Control *pTarget, const char *sDirectory, const char *sName);
	void Drop(Control *pTarget, const char *sDirectory);

private:
	FileCommands(const FileCommands &);
	FileCommands &operator=(const FileCommands &);

	uint Usable(void);						//FILECOMMAND_*, now.
	void Choose(uint uCommand);
	void Open(void);
	void NewDirectory(void);
	void Rename(void);
	void Delete(void);
	void ToClipboard(bool bCut);
	void CopyText(bool bPath);
	void Paste(void);
	void ExtractHere(void);
	void AddToZip(void);
	void Transfer(const char *const *sPaths, uint uCount, const char *sDirectory, bool bMove);

	bool CanDrop(const char *const *sPaths, uint uCount, const char *sDirectory, bool bMove);
	bool IsArranging(const char *const *sPaths, uint uCount, const char *sDirectory);
	uint DropEffect(Form *pForm, const char *sDirectory);	//DRAG_*
	void Fail(const char *sWhat, const char *sPath);	//With the last error of the file system.
	bool InputName(const char *sCaption, const char *sPrompt, char *sName, uint uSize);	//Asks until it is valid.

	void OnOpening(Component *pSender);
	void OnItem(Component *pSender);
	void OnOpenWith(Component *pSender);
	void OnDropMove(Component *pSender);
	void OnDropCopy(Component *pSender);
	void OnDropShortcut(Component *pSender);

	FileView *pView;
	MenuItem *pItems[FILECOMMANDS_MAX_ITEMS];	//Their tag is the command.
	uint uItems;
	OpenWithMenu *pOpenWith[FILECOMMANDS_MAX_MENUS];
	uint uOpenWith;

	ContextMenu DropMenu;					//After dragging with the right button.
	MenuItem *pDropMove;
	MenuItem *pDropCopy;
	MenuItem *pDropShortcut;
	PathList Dropped;
	char sDropDirectory[APPLICATION_MAX_PATH];
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
