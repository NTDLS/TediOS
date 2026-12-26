////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SCINTILLA_SCINTILLAEDITOR_H_
#define _SCINTILLA_SCINTILLAEDITOR_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ScintillaEditor: Scintilla as a control, an editor for source code. It gives the parts of the text colors, for more than a hundred languages.

        class EditForm : public Form {
            ...
            this->Editor.SetBounds(0, 0, 640, 400);
            this->Editor.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT | ANCHOR_BOTTOM);
            this->Editor.SetLanguage("cpp");
            this->Editor.SetLineNumbers(true);
            this->Editor.LoadText(pText, iLength);
            this->Editor.Changed.Add(this, &EditForm::OnChanged);
            this->Add(&this->Editor);

    The functions here are for what most applications need. Scintilla does much more, like folding, marks, lists of words and more than one cursor. All of that
        is a message, see "Original/scintilla/include/Scintilla.h" and scintilla.org:

            this->Editor.Send(SCI_SETWRAPMODE, SC_WRAP_WORD);

    A position is a byte from the start of the text. Lines and columns are from 0.
    The text has code page 437, like everywhere in TediOS, unless the application changes that: Send(SCI_SETCODEPAGE, SC_CP_UTF8).
    An application that uses it names the directory in its Build.bat: BuildApplication.bat "%~dp0" NAME Forms Imaging Scintilla
    Only the thread with the forms can use it.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Forms/Forms.h"
#include "Original/scintilla/include/Scintilla.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SCINTILLA_STYLES	256

//For SetMark(), at the left of a line. Several can be added together.
#define LINEMARK_BOOKMARK		0x0001	//A blue ribbon.
#define LINEMARK_WARNING		0x0002	//A yellow bar.
#define LINEMARK_ERROR			0x0004	//A red bar.
#define LINEMARK_BREAKPOINT		0x0008	//A red circle.
#define LINEMARK_CALLER			0x0010	//A green arrow, and the line has a color too: a call that has not returned.
#define LINEMARK_CURRENT		0x0020	//The same in yellow: where a debugger has stopped.
#define LINEMARK_COUNT			6

class EditorEngine;
class ControlHost;

class ScintillaEditor : public Control, public EditTarget {
public:
	ScintillaEditor(void);
	virtual ~ScintillaEditor(void);

	//A message of Scintilla, SCI_*. The functions below send them too.
	long Send(uint uMessage, size_t uFirst = 0, long iSecond = 0);
	long Send(uint uMessage, size_t uFirst, int iSecond) { return this->Send(uMessage, uFirst, (long)iSecond); }
	long Send(uint uMessage, size_t uFirst, const char *sSecond) { return this->Send(uMessage, uFirst, (long)sSecond); }

	//Replaces the text, and forgets the steps to undo. New lines get the line breaks that this text has. False without memory: it is empty then.
	bool LoadText(const char *pText, long iLength);
	//The same with a file. sWhy, of TEXTFILE_WHY_SIZE, gets the reason if it did not work. See TextFile.h.
	bool LoadFile(const char *sPath, uint uMaxSize, char *sWhy);
	bool SaveFile(const char *sPath, char *sWhy);
	char *Text(long *pLength = NULL);			//With a zero at the end. Free it with free(). NULL without memory.
	long Length(void) { return this->Send(SCI_GETLENGTH); }
	int LineCount(void) { return (int)this->Send(SCI_GETLINECOUNT); }
	bool IsModified(void) { return this->Send(SCI_GETMODIFY) != 0; }
	void SetSaved(void) { this->Send(SCI_SETSAVEPOINT); }	//It is as on the disk now.

	long CursorPosition(void) { return this->Send(SCI_GETCURRENTPOS); }
	int CursorLine(void) { return (int)this->Send(SCI_LINEFROMPOSITION, this->CursorPosition()); }
	int CursorColumn(void) { return (int)this->Send(SCI_GETCOLUMN, this->CursorPosition()); }	//On the screen, with the tabs.
	bool HasSelection(void) { return !this->Send(SCI_GETSELECTIONEMPTY); }
	void Select(long iStart, long iEnd);		//And scrolls there. The cursor is at the end.
	char *SelectedText(long *pLength = NULL);	//Like Text().
	virtual void SelectAll(void) { this->Send(SCI_SELECTALL); }
	void GoToLine(int iLine);					//In the middle of the view.
	bool IsLineVisible(int iLine);				//Without scrolling.

	bool CanUndo(void) { return this->Send(SCI_CANUNDO) != 0; }
	bool CanRedo(void) { return this->Send(SCI_CANREDO) != 0; }
	void Undo(void) { this->Send(SCI_UNDO); }
	void Redo(void) { this->Send(SCI_REDO); }
	virtual bool CanCut(void) { return this->HasSelection() && !this->ReadOnly(); }
	virtual bool CanCopy(void) { return this->HasSelection(); }
	virtual bool CanPaste(void) { return this->Send(SCI_CANPASTE) != 0; }
	virtual void Cut(void) { this->Send(SCI_CUT); }
	virtual void Copy(void) { this->Send(SCI_COPY); }
	virtual void Paste(void) { this->Send(SCI_PASTE); }
	void InsertText(const char *sText);			//In place of the selection. A '\n' becomes the line break of this text.

	//Finds the text after the selection, or before it with FIND_UP, and selects it. pWrapped: it started again at the top, or at the end.
	//	uFlags: FIND_* of TextDocument.h.
	bool Find(const char *sText, bool *pWrapped, uint uFlags = 0);
	int ReplaceAll(const char *sFind, const char *sReplace, uint uFlags = 0);	//How many, one step to undo.

	void SetReadOnly(bool bReadOnly) { this->Send(SCI_SETREADONLY, bReadOnly); }
	bool ReadOnly(void) { return this->Send(SCI_GETREADONLY) != 0; }
	bool Overwrite(void) { return this->Send(SCI_GETOVERTYPE) != 0; }	//Typing replaces what is after the cursor. The Insert key changes it.
	void SetLineNumbers(bool bShow);
	bool LineNumbers(void) { return this->bLineNumbers; }

	//Marks at the left of the lines, like bookmarks and errors: LINEMARK_*. They move with their lines, and LoadText() removes them.
	//	They are the marks 0 to 7 of Scintilla.
	void SetMarks(bool bShow);
	uint Mark(int iLine);
	void SetMark(int iLine, uint uMarks);		//All that the line has from then on.
	void ClearMarks(uint uMarks);				//These, of all lines.
	int FindMark(int iLine, uint uMarks, bool bForward = true);	//The first line with one of these, from this line on. -1 if there is none.
	int ClickedLine(void) { return this->iClickedLine; }		//During MarkClicked.

	//One of Languages.cpp, with its keywords: "cpp", "csharp", "java", "javascript", "json", "sql", "markdown", "yaml", "html", "xml", "css", "python", "lua",
	//	"rust", "bash", "batch", "asm", "makefile", "diff" and "ini". Or the name of any lexer of Lexilla, which has no keywords until SetKeywords().
	//	NULL for none. False if there is no such language.
	bool SetLanguage(const char *sName);
	static const char *LanguageOfFile(const char *sFileName);	//By its extension, NULL if it is not known.
	void SetKeywords(int iList, const char *sWords);			//With spaces between them. What each list is for differs between the languages.

	//One of System\Fonts. NULL, as at first, is the font of the user if that one has a fixed width, or else the one of the BIOS.
	void SetFont(const Font *pFont);
	//Another color for a style: SCE_* of the language or STYLE_*. A COLOR_* follows the theme. Until the next SetLanguage().
	void SetStyleColors(int iStyle, uint uFore, uint uBack = COLOR_CONTENT);
	void SetStyleBold(int iStyle, bool bBold);

	EventHandler MarkClicked;	//A click at the left of a line, where the marks are.
	EventHandler CursorMoved;	//Or the selection, or whether it overwrites.
	EventHandler Changed;		//The text, or whether it is modified.
	//Everything that Scintilla tells, SCN_*. It is in the middle of something: the text can not be changed here.
	EventHandler Notified;
	const SCNotification *Notification(void) { return this->pNotification; }	//During Notified.

protected:
	//The start of the line that Enter makes at iPosition. sText has *pLength characters, at first the indentation of the line before.
	virtual void IndentLine(long iPosition, char *sText, int *pLength, int iSize) { }
	virtual ContextMenu *ClickMenu(void);
	virtual void OnPaint(Painter *pPainter);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);
	virtual void OnMouseMove(const MOUSEEVENT *pMouse);
	virtual void OnMouseUp(const MOUSEEVENT *pMouse);
	virtual void OnMouseLeave(void);
	virtual bool OnMouseWheel(const MOUSEEVENT *pMouse);
	virtual bool OnKeyDown(const KEYPRESS *pKey);
	virtual void OnResize(void);
	virtual void OnFontChanged(void);
	virtual void OnGotFocus(void);
	virtual void OnLostFocus(void);

private:
	friend class ControlHost;

	void Layout(void);
	void ApplyStyles(void);			//The font and the colors of all styles.
	void UpdateNumberWidth(void);
	void UpdateCursorLine(void);
	bool NewLine(void);
	uint ThemeSum(void);
	Rect TextArea(void);			//Without the border and the scroll bars.
	void OnVerticalScroll(Component *pSender);
	void OnHorizontalScroll(Component *pSender);
	void Settled(void);

	EditorEngine *pEngine;			//NULL without memory: then it stays empty.
	ControlHost *pHost;
	ScrollBar VBar;
	ScrollBar HBar;
	EditMenu *pEditMenu;			//Made when it is needed.
	const Font *pFont;				//What SetFont() got.
	const SCNotification *pNotification;
	uint uStyleFore[SCINTILLA_STYLES];
	uint uStyleBack[SCINTILLA_STYLES];
	bool bStyleBold[SCINTILLA_STYLES];
	uint uThemeSum;					//Of the colors that Scintilla has now.
	bool bLineNumbers;
	int iNumberDigits;
	bool bCursorLine;				//The line with the cursor has a color of its own.
	bool bTextChanged;				//For the events, see Settled().
	bool bMarkClicked;
	int iClickedLine;
	bool bAsking;					//Nothing changes, so there are no events.
	long iLastCursor;
	long iLastAnchor;
	bool bLastOverwrite;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
