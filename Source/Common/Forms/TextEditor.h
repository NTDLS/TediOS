////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_TEXTEDITOR_H_
#define _FORMS_TEXTEDITOR_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    TextEditor: text of many lines, with a cursor, a selection, scroll bars, undo and redo. The text is a TextDocument.
        A right click displays the menu of the clipboard, unless SetContextMenu() was called.

    The keys: the arrows, Home, End, Page Up and Page Down, with Shift to select and with Ctrl by words or to the
        start and end. Ctrl+Z undo, Ctrl+Y redo, Ctrl+X, Ctrl+C and Ctrl+V the clipboard (and Shift+Delete,
        Ctrl+Insert, Shift+Insert), Ctrl+A selects all, Insert toggles overwrite. Tab and Shift+Tab with lines
        selected indent them. A double click selects a word.

        Editor.Document()->LineCount() ...
        Editor.CursorMoved.Add(this, &EditForm::OnCursorMoved);
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Control.h"
#include "EditMenu.h"
#include "ScrollBar.h"
#include "TextDocument.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TEXTEDITOR_TAB_SIZE		4

//For SetMark(), at the left of a line.
#define TEXTMARK_BOOKMARK		0x0001	//Blue.
#define TEXTMARK_ERROR			0x0002	//Red.
#define TEXTMARK_WARNING		0x0004	//Yellow.
#define TEXTMARK_BREAKPOINT		0x0008	//A red circle.
#define TEXTMARK_CURRENT		0x0010	//A yellow arrow, and the line has a color too: where a debugger has stopped.
#define TEXTMARK_CALLER			0x0020	//The same in green: a call that has not returned.

class TextEditor : public Control, public EditTarget {
public:
	TextEditor(void);
	virtual ~TextEditor(void);

	//Replaces the text, and forgets the steps to undo. False without memory.
	bool LoadText(const char *pText, int iLength);
	TextDocument *Document(void) { return &this->Doc; }
	bool IsModified(void) { return this->Doc.IsModified(); }
	void SetSaved(void);		//It is as on the disk now.

	TEXTPOS CursorPosition(void) { return this->Cursor; }
	bool HasSelection(void) { return TextDocument::Compare(this->Cursor, this->Anchor) != 0; }
	TEXTPOS SelectionStart(void);						//The cursor if nothing is selected.
	void Select(TEXTPOS Start, TEXTPOS End);			//And scrolls there. Places outside of the text are moved into it.
	virtual void SelectAll(void);
	char *SelectedText(int *pLength);					//With a zero at the end. Free it with free(). NULL without a selection or memory.
	void GoToLine(int iLine);	//From 1, in the middle of the view.
	bool IsLineVisible(int iLine) { return iLine > this->iTopLine && iLine <= this->iTopLine + this->iRows; }	//From 1.

	bool CanUndo(void) { return this->Doc.CanUndo(); }
	bool CanRedo(void) { return this->Doc.CanRedo(); }
	void Undo(void);
	void Redo(void);
	virtual bool CanCut(void) { return this->HasSelection() && !this->bReadOnly; }
	virtual bool CanCopy(void) { return this->HasSelection(); }
	virtual bool CanPaste(void);
	virtual void Cut(void);
	virtual void Copy(void);
	virtual void Paste(void);
	void Delete(void);			//The selection, or the character after the cursor.
	void InsertText(const char *sText);	//In place of the selection, as if it was pasted. Also when it is read-only.

	//Finds the text after the selection, or before it with FIND_UP, and selects it. pWrapped: it started again at the top, or at the end.
	//	uFlags: FIND_* of TextDocument.h. Without them, upper and lower case are the same.
	bool Find(const char *sText, bool *pWrapped, uint uFlags = 0);
	int ReplaceAll(const char *sFind, const char *sReplace, uint uFlags = 0);	//How many, one step to undo.

	//The user can select and copy, but not change the text. The application still can, with LoadText() and InsertText().
	void SetReadOnly(bool bReadOnly) { this->bReadOnly = bReadOnly; }
	bool ReadOnly(void) { return this->bReadOnly; }
	void SetOverwrite(bool bOverwrite);
	bool Overwrite(void) { return this->bOverwrite; }
	void SetLineNumbers(bool bShow);
	bool LineNumbers(void) { return this->bLineNumbers; }
	//Marks at the left of the lines, like bookmarks and errors: TEXTMARK_*, several can be added together. They move with their lines.
	void SetMarks(bool bShow);
	void SetMark(int iLine, uint uMark);		//From 0.
	int ClickedLine(void) { return this->iClickedLine; }	//During MarkClicked.
	EventHandler MarkClicked;	//A click at the left of a line, where the marks are. Without a handler it is one into the line.
	uint Mark(int iLine) { return this->Doc.LineMark(iLine); }
	void ClearMarks(uint uMarks);				//These, of all lines.
	//One of System\Fonts. False if its characters do not all have the same width. NULL, as at first, is the font of the user if that one has
	//	a fixed width, or else the one of the BIOS: see Painter::FixedFont().
	bool SetFont(const Font *pFont);
	const Font *TextFont(void) { return this->pFont; }

	EventHandler CursorMoved;	//Or the selection.
	EventHandler Changed;		//The text, or whether it is modified.

protected:
	virtual ContextMenu *ClickMenu(void);
	virtual void OnPaint(Painter *pPainter);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);
	virtual void OnMouseMove(const MOUSEEVENT *pMouse);
	virtual void OnMouseUp(const MOUSEEVENT *pMouse);
	virtual bool OnMouseWheel(const MOUSEEVENT *pMouse);
	virtual void OnDoubleClick(void);
	virtual bool OnKeyDown(const KEYPRESS *pKey);
	virtual void OnResize(void);
	virtual void OnFontChanged(void);
	virtual void OnGotFocus(void);
	virtual void OnLostFocus(void);

	//Draws a part of a line that is not selected, see SyntaxEditor. pText is what can be seen of it, with spaces for the tabs, and
	//	iScreenColumn is where that starts in the line, with the tabs.
	virtual void PaintText(Painter *pPainter, int iX, int iY, const char *pText, int iLength, int iLine, int iScreenColumn);
	//The start of the line that Enter makes. sText has *pLength characters, at first the indentation of the line before. For an editor of code.
	virtual void IndentLine(char *sText, int *pLength, int iSize) { }
	int CharWidth(void) { return this->iCharWidth; }
	const Font *DrawFont(void) { return this->pDrawFont; }	//The one that the text has, NULL for the font of the BIOS.

private:
	void Layout(void);
	void UseFont(void);
	void OnScroll(Component *pSender);
	void PaintLine(Painter *pPainter, int iRow, int iLine, TEXTPOS SelStart, TEXTPOS SelEnd);

	int ScreenColumn(int iLine, int iColumn);		//Where a byte is on the screen, with the tabs.
	int ColumnAt(int iLine, int iScreenColumn);		//The byte at a screen column.
	TEXTPOS PositionAt(int iX, int iY);
	void GetSelection(TEXTPOS *pStart, TEXTPOS *pEnd);
	void MoveCursor(TEXTPOS To, bool bExtend, bool bKeepWanted = false);
	void ScrollToCursor(void);
	void ScrollTo(int iTopLine, int iLeftColumn);
	TEXTPOS WordLeft(TEXTPOS Pos);
	TEXTPOS WordRight(TEXTPOS Pos);
	void SelectWord(TEXTPOS Pos);

	void TypeText(const char *pText, int iLength, bool bTyping);
	void Replace(const char *pText, int iLength);
	bool DeleteSelection(void);	//The caller starts the group to undo.
	void Backspace(void);
	void DeleteForward(void);
	void NewLine(void);
	void Indent(bool bOut);
	void AfterChange(bool bRecount);
	void OutOfMemory(void);

	TextDocument Doc;
	ScrollBar VBar;
	ScrollBar HBar;

	Rect rText;				//Where the text is, without the gutter and the scroll bars.
	const Font *pFont;		//What SetFont() got.
	const Font *pDrawFont;
	int iCharWidth;
	int iLineHeight;
	int iGutterWidth;		//The line numbers, 0 when they are hidden.
	int iRows;				//Lines that fit.
	int iColumns;			//Characters that fit.
	int iTopLine;
	int iLeftColumn;		//In screen columns.
	int iLongest;			//The longest line, in bytes.
	bool bRecount;			//iLongest has to be counted again.

	TEXTPOS Cursor;
	TEXTPOS Anchor;			//The other end of the selection, the same as Cursor without one.
	int iWantedColumn;		//The screen column that up and down try to keep.
	int iLastEdit;			//What the last key did, so that a word typed is one step to undo.
	bool bReadOnly;
	bool bOverwrite;
	bool bLineNumbers;
	bool bMarks;
	int iClickedLine;
	bool bDragging;
	EditMenu *pEditMenu;	//Made when it is needed.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
