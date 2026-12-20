////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _EDITOR_H_
#define _EDITOR_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Edit: a text editor in the spirit of the Edit of MS-DOS, in graphics mode and with the mouse.

    Editor.cpp has the layout, the drawing, the keyboard and the mouse. Commands.cpp has the menus and everything they
        do: files, the clipboard and searching. Document.cpp holds the text and undo.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Types.H"
#include "../../../Common/SysCall.H"
#include "../../../Common/Application/API/Preferences.h"
#include "../../../Common/UI/Canvas.h"
#include "../../../Common/UI/Dialogs.h"

#include "Document.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TAB_SIZE			4

#define MENUBAR_HEIGHT		20
#define TITLE_HEIGHT		18	//The name of the file, above the text.
#define STATUS_HEIGHT		20
#define SCROLLBAR_SIZE		14
#define TEXT_MARGIN			4	//Pixels between the gutter or the left edge and the text.
#define MAX_FILE_SIZE		(8 * 1024 * 1024)

//The colors of the text are the blue of the old Edit, the rest is in "Common/UI/Theme.h".
#define COLOR_EDIT_BACK		RGB(0, 36, 128)
#define COLOR_EDIT_TEXT		RGB(228, 228, 228)
#define COLOR_EDIT_LINE		RGB(10, 50, 150)	//The line of the cursor.
#define COLOR_EDIT_SELECT	RGB(200, 200, 200)
#define COLOR_EDIT_SELTEXT	RGB(0, 36, 128)
#define COLOR_EDIT_CURSOR	RGB(255, 230, 110)
#define COLOR_GUTTER		RGB(0, 26, 96)
#define COLOR_GUTTER_TEXT	RGB(110, 140, 200)
#define COLOR_STATUS		RGB(0, 122, 140)
#define COLOR_STATUS_TEXT	RGB(255, 255, 255)

enum EDITCOMMAND {
	CMD_NONE = 0,
	CMD_NEW, CMD_OPEN, CMD_SAVE, CMD_SAVEAS, CMD_EXIT,
	CMD_UNDO, CMD_REDO, CMD_CUT, CMD_COPY, CMD_PASTE, CMD_DELETE, CMD_SELECTALL,
	CMD_FIND, CMD_FINDNEXT, CMD_REPLACE, CMD_GOTO,
	CMD_LINENUMBERS, CMD_OVERWRITE,
	CMD_KEYS, CMD_ABOUT
};

//What the last key did, so that typing a word is one step to undo.
enum EDITKIND {
	EDIT_OTHER = 0,
	EDIT_TYPE,
	EDIT_BACKSPACE,
	EDIT_DELETE
};

enum DRAGPART {
	DRAG_NONE = 0,
	DRAG_TEXT,		//Selecting with the mouse.
	DRAG_VTHUMB,	//The thumbs of the scroll bars.
	DRAG_HTHUMB
};

#define MENU_COUNT			5
extern const char *gMenuTitles[MENU_COUNT];	//Commands.cpp

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Editor {
public:
	bool Initialize(int iWidth, int iHeight);
	void Destroy(void);

	//Opens the file, or starts a new file with that name if it does not exist. sPath can be relative.
	void Start(const char *sPath);
	void Run(void);

	//Commands.cpp:
	void Execute(EDITCOMMAND Command);
	void ShowAbout(void);
	void OpenMenu(int iMenu);

private:
	//Editor.cpp, the layout and drawing:
	void Layout(void);
	void Draw(void);
	void DrawMenuBar(int iOpenMenu);
	void DrawTitle(void);
	void DrawText(void);
	void DrawLine(int iRow, int iLine, TEXTPOS SelStart, TEXTPOS SelEnd, bool bSelection);
	void DrawScrollBars(void);
	void DrawStatus(void);
	int MenuTitleX(int iMenu);
	int MenuAt(int iX);	//The menu title at iX in the menu bar, or -1.
	//Where the thumb of a scroll bar is in its track, its size, and how far it can scroll.
	void GetThumb(bool bVertical, int *pPosition, int *pLength, int *pMaxScroll);

	//Editor.cpp, positions:
	int ScreenColumn(int iLine, int iColumn);		//Where a byte is on the screen, with the tabs.
	int ColumnAt(int iLine, int iScreenColumn);		//The byte at a screen column.
	int LongestLine(void);							//In screen columns.
	TEXTPOS PositionAt(int iX, int iY);				//The text position of a pixel in the text area.
	bool HasSelection(void) { return Document::Compare(this->Cursor, this->Anchor) != 0; }
	void GetSelection(TEXTPOS *pStart, TEXTPOS *pEnd);
	void MoveCursor(TEXTPOS To, bool bExtend, bool bKeepWanted = false);
	void ScrollToCursor(void);
	void ScrollTo(int iTopLine, int iLeftColumn);
	TEXTPOS WordLeft(TEXTPOS Pos);
	TEXTPOS WordRight(TEXTPOS Pos);
	void SelectWord(TEXTPOS Pos);

	//Editor.cpp, input:
	void HandleKey(KEYPRESS *pKey);
	void HandleMouse(MOUSEEVENT *pEvent);
	void HandleTextPress(MOUSEEVENT *pEvent);
	void HandleScrollBarPress(MOUSEEVENT *pEvent);
	void HandleDrag(MOUSEEVENT *pEvent);

	//Editor.cpp, changing the text:
	void TypeText(const char *pText, int iLength, EDITKIND Kind);
	void Backspace(void);
	void DeleteForward(void);
	void NewLine(void);
	void Indent(bool bOut);
	bool DeleteSelection(void);
	void OutOfMemory(void);

	//Commands.cpp:
	bool AskToSave(void);	//False if the user cancelled.
	bool LoadFile(const char *sPath, bool bNewIfMissing);
	bool SaveFile(const char *sPath);
	bool SaveAs(void);
	void Copy(void);
	void Paste(void);
	void Find(bool bAsk);
	void Replace(void);
	void GoToLine(void);
	void ShowContextMenu(int iX, int iY);
	void SetStatus(const char *sText);
	const char *FileName(void);

	Canvas Screen;
	Dialogs UI;
	Document Doc;

	int iWidth;
	int iHeight;
	bool bDirty;			//Draw again.
	bool bExit;

	//The text area and where it is scrolled to.
	int iTextX;				//The first pixel of the text, after the gutter.
	int iTextY;
	int iTextWidth;			//To the vertical scroll bar.
	int iTextHeight;		//To the horizontal scroll bar.
	int iRows;				//Lines that fit.
	int iColumns;			//Characters that fit.
	int iGutterWidth;		//The line numbers, 0 when they are hidden.
	int iTopLine;
	int iLeftColumn;		//In screen columns.

	TEXTPOS Cursor;
	TEXTPOS Anchor;			//The other end of the selection. The same as Cursor without one.
	int iWantedColumn;		//The screen column that up and down try to keep.
	bool bOverwrite;
	bool bLineNumbers;
	EDITKIND LastEdit;

	char sPath[APPLICATION_MAX_PATH];	//Empty for a new file that was never saved.
	char sStatus[128];				//A message in the status bar, until the next key.
	char sFind[UI_MAX_TEXT];
	char sReplace[UI_MAX_TEXT];
	char *pClipboard;
	int iClipboardLength;

	//The mouse:
	DRAGPART Drag;
	int iDragOffset;		//Where in the thumb it was taken, in pixels.
	uint uLastClickTicks;
	Preferences *pPrefs;	//A pointer, because the constructors of global objects do not run.
	TEXTPOS LastClick;
	int iOpenMenu;			//The highlighted title in the menu bar, -1 for none.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
