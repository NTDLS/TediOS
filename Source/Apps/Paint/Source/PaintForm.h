////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PAINT_PAINTFORM_H_
#define _PAINT_PAINTFORM_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The window of Paint: the menus, the tools on the left, the colors below, and the picture. Drawing.h changes the picture, Controls.h has
        the controls, this has the files and the menus.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Forms/Forms.h"
#include "Controls.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class PaintForm : public Form {
public:
	PaintForm(void);

	//Opens the picture, or starts a new one with that name if it does not exist. "" for a new one without a name.
	void Start(const char *sPath);

protected:
	virtual bool OnClosing(void);

private:
	bool AskToSave(void);	//False if the user cancelled.
	bool NewPicture(void);
	bool LoadFile(const char *sPath);
	bool SaveFile(const char *sPath);
	bool SaveAs(void);
	void UpdateTitle(void);
	void UpdateStatus(void);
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
	void OnSize(Component *pSender);
	void OnZoomIn(Component *pSender);
	void OnZoomOut(Component *pSender);
	void OnActual(Component *pSender);
	void OnToolsOpening(Component *pSender);
	void OnToolItem(Component *pSender);
	void OnKeys(Component *pSender);
	void OnAbout(Component *pSender);

	void OnToolChanged(Component *pSender);
	void OnWidthChanged(Component *pSender);
	void OnColorsChanged(Component *pSender);
	void OnPicked(Component *pSender);
	void OnDrawn(Component *pSender);
	void OnMoved(Component *pSender);

	Drawing Work;
	MainMenu Menu;
	MenuItem *UndoItem;
	MenuItem *RedoItem;
	MenuItem *ToolItems[TOOL_COUNT];
	ToolBox Tools;
	WidthBox Widths;
	Palette Colors;
	PaintView View;
	StatusBar Status;
	int iPlacePanel;
	int iSizePanel;
	int iZoomPanel;

	char sPath[APPLICATION_MAX_PATH];	//"" for a new picture that was never saved.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
