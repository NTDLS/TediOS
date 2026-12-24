////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _NOTEPAD_NOTEPADFORM_H_
#define _NOTEPAD_NOTEPADFORM_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The window of Notepad: a menu bar, a TextEditor and a status bar. The text and its keys are the TextEditor's, this
        has the files, searching and the menus.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Forms/Forms.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define NOTEPAD_MAX_FILE_SIZE	(8 * 1024 * 1024)
#define NOTEPAD_MAX_FIND		128

class NotepadForm : public Form {
public:
	NotepadForm(void);

	//Opens the file, or starts a new file with that name if it does not exist.
	void Start(const char *sPath);

protected:
	virtual bool OnClosing(void);

private:
	bool AskToSave(void);	//False if the user cancelled.
	bool LoadFile(const char *sPath, bool bNewIfMissing);
	bool SaveFile(const char *sPath);
	bool SaveAs(void);
	void Find(bool bAsk);
	void LoadFont(void);
	void UpdateTitle(void);
	void SetStatus(const char *sText);
	const char *FileName(void);
	void Error(const char *sCaption, const char *sText);

	void OnNew(Component *pSender);
	void OnOpen(Component *pSender);
	void OnSave(Component *pSender);
	void OnSaveAs(Component *pSender);
	void OnExit(Component *pSender);
	void OnEditOpening(Component *pSender);
	void OnUndo(Component *pSender);
	void OnRedo(Component *pSender);
	void OnCut(Component *pSender);
	void OnCopy(Component *pSender);
	void OnPaste(Component *pSender);
	void OnDelete(Component *pSender);
	void OnSelectAll(Component *pSender);
	void OnFind(Component *pSender);
	void OnFindNext(Component *pSender);
	void OnReplace(Component *pSender);
	void OnGoTo(Component *pSender);
	void OnLineNumbers(Component *pSender);
	void OnFont(Component *pSender);
	void OnKeys(Component *pSender);
	void OnAbout(Component *pSender);
	void OnCursorMoved(Component *pSender);
	void OnChanged(Component *pSender);

	MainMenu Menu;
	MenuItem *UndoItem;
	MenuItem *RedoItem;
	MenuItem *CutItem;
	MenuItem *CopyItem;
	MenuItem *PasteItem;
	MenuItem *LineNumbersItem;
	ContextMenu TextMenu;	//On the text.
	MenuItem *TextCutItem;
	MenuItem *TextCopyItem;
	MenuItem *TextPasteItem;
	TextEditor Editor;
	StatusBar Status;
	int iPositionPanel;
	int iModePanel;
	bool bWasModified;		//To change the title only when it changes.

	char sPath[APPLICATION_MAX_PATH];	//Empty for a new file that was never saved.
	char sFind[NOTEPAD_MAX_FIND];
	char sReplace[NOTEPAD_MAX_FIND];
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
