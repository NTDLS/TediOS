////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MARKDOWN_MARKDOWNFORM_H_
#define _MARKDOWN_MARKDOWNFORM_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The window of MarkDown: the tabs Edit, with a SyntaxEditor, and Preview, with a MarkdownView. Only one of them is displayed.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Forms/Forms.h"
#include "MarkdownHighlighter.h"
#include "MarkdownView.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MARKDOWN_MAX_FILE_SIZE	(4 * 1024 * 1024)
#define MARKDOWN_MAX_FIND		128

class MarkDownForm : public Form {
public:
	MarkDownForm(void);

	//Opens the file and displays the preview, or starts a new file with that name if it does not exist.
	void Start(const char *sPath);

protected:
	virtual bool OnClosing(void);

private:
	bool Previewing(void) { return this->Tabs.SelectedIndex() != 0; }
	void ShowTab(int iTab);
	void UpdatePreview(void);
	bool AskToSave(void);	//False if the user cancelled.
	bool LoadFile(const char *sPath, bool bNewIfMissing);
	bool SaveFile(const char *sPath);
	bool SaveAs(void);
	void Find(bool bAsk);
	void GetDirectory(char *sOut);
	void Open(const char *sApplication, const char *sFile);
	void UpdateTitle(void);
	const char *FileName(void);
	void Error(const char *sCaption, const char *sText);

	void OnTab(Component *pSender);
	void OnLink(Component *pSender);
	void OnLinkChanged(Component *pSender);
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
	void OnSelectAll(Component *pSender);
	void OnFind(Component *pSender);
	void OnFindNext(Component *pSender);
	void OnReplace(Component *pSender);
	void OnGoTo(Component *pSender);
	void OnShowEdit(Component *pSender);
	void OnShowPreview(Component *pSender);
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
	MenuItem *SelectAllItem;
	MenuItem *EditItem;
	MenuItem *PreviewItem;
	ContextMenu TextMenu;	//On the text.
	MenuItem *TextCutItem;
	MenuItem *TextCopyItem;
	MenuItem *TextPasteItem;
	TabStrip Tabs;
	MarkdownHighlighter Colors;
	SyntaxEditor Editor;
	MarkdownView View;
	StatusBar Status;
	int iPositionPanel;
	bool bWasModified;		//To change the title only when it changes.

	char sPath[APPLICATION_MAX_PATH];	//Empty for a new file that was never saved.
	char sFind[MARKDOWN_MAX_FIND];
	char sReplace[MARKDOWN_MAX_FIND];
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
