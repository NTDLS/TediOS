////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_TEXTDOCUMENT_H_
#define _FORMS_TEXTDOCUMENT_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The text of a TextEditor: a list of lines, and the steps to undo and redo every change.

    A position is a line and a byte in that line, both from 0. The lines do not include their line breaks: text that
        goes in or comes out has '\n' between the lines.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Types.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_UNDO_STEPS		2000	//The oldest are forgotten.

typedef struct _tag_Text_Position {
	int iLine;
	int iColumn;	//The byte in the line, a tab is one.
} TEXTPOS;

typedef struct _tag_Text_Line {
	char *pText;	//Not ended by a null.
	int iLength;
	int iCapacity;
	uint uMark;		//Anything, for the control. It stays with the line when others are added or deleted.
} TEXTLINE;

typedef struct _tag_Undo_Step {
	bool bInsert;	//The text was inserted at Start, otherwise it was deleted from there.
	TEXTPOS Start;
	TEXTPOS End;	//The end of the text, while it is in the document.
	char *pText;
	int iLength;
	uint uGroup;	//Steps of one action have the same group, and are undone together.
	uint uId;		//Tells if the document is still as it was saved.
} UNDOSTEP;

//For Find().
#define FIND_CASE			0x0001	//Upper and lower case are different.
#define FIND_WORD			0x0002	//Not a part of a longer word.
#define FIND_UP				0x0004	//Backwards.

//How the last change can grow, so that typing a word is one step to undo.
enum MERGEKIND {
	MERGE_NONE = 0,
	MERGE_TYPING,		//Text inserted right after the last inserted text.
	MERGE_BACKSPACE,	//Text deleted right before the last deleted text.
	MERGE_DELETE		//Text deleted at the same place as the last deleted text.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class TextDocument {
public:
	bool Initialize(void);
	void Destroy(void);

	//Replaces everything, and forgets the steps to undo. '\r' before '\n' is removed. Returns false without memory.
	bool SetText(const char *pText, int iLength);
	bool UsesCRLF(void) { return this->bCRLF; }	//The line breaks of the text that was loaded, to save it the same way.

	//The first line that was changed since the last call, or a line after the end when nothing was. For a control that remembers something about each line, like SyntaxEditor.
	int TakeFirstChanged(void);

	int LineCount(void) { return this->iLineCount; }
	const char *LineText(int iLine) { return this->pLines[iLine].pText; }
	int LineLength(int iLine) { return this->pLines[iLine].iLength; }
	uint LineMark(int iLine) { return this->pLines[iLine].uMark; }
	void SetLineMark(int iLine, uint uMark) { this->pLines[iLine].uMark = uMark; }
	static bool IsWordChar(char cChar);			//A letter, a digit or _.

	//Makes the position valid: inside the document, and inside its line.
	TEXTPOS Clamp(TEXTPOS Pos);
	static int Compare(TEXTPOS A, TEXTPOS B);	//<0, 0 or >0, like strcmp().

	/*
		Changes that can be undone. A new group starts each action: every change after BeginGroup() is undone at once.
			Merge lets typing grow the last step, instead of adding one for each key. Both return false without memory.
	*/
	void BeginGroup(void);
	bool Insert(TEXTPOS At, const char *pText, int iLength, TEXTPOS *pEnd, MERGEKIND Merge = MERGE_NONE);
	bool Delete(TEXTPOS Start, TEXTPOS End, MERGEKIND Merge = MERGE_NONE);

	//The text from Start to End, with '\n' between lines. Free it with free(). NULL without memory.
	char *GetText(TEXTPOS Start, TEXTPOS End, int *pLength);

	bool CanUndo(void) { return this->iUndoCount > 0; }
	bool CanRedo(void) { return this->iRedoCount > 0; }
	bool Undo(TEXTPOS *pCursor);	//Sets the cursor to where the change was.
	bool Redo(TEXTPOS *pCursor);

	bool IsModified(void);
	void SetSaved(void);	//The text is as it is on the disk now.

	//Finds sText from From, or before it with FIND_UP. Wraps to the top, or to the end. Lines are searched one by one. uFlags: FIND_*.
	bool Find(const char *sText, TEXTPOS From, TEXTPOS *pStart, TEXTPOS *pEnd, bool *pWrapped, uint uFlags = 0);

private:
	//The changes themselves, without undo.
	bool RawInsert(TEXTPOS At, const char *pText, int iLength, TEXTPOS *pEnd);
	void RawDelete(TEXTPOS Start, TEXTPOS End);

	bool Matches(int iLine, int iColumn, const char *sText, int iLength, uint uFlags);
	void LineChanged(int iLine) { this->iFirstChanged = (iLine < this->iFirstChanged) ? iLine : this->iFirstChanged; }
	bool Reserve(TEXTLINE *pLine, int iCapacity);
	bool InsertLines(int iAt, int iCount);	//Empty lines.
	void FreeLines(void);

	bool AddStep(bool bInsert, TEXTPOS Start, TEXTPOS End, const char *pText, int iLength, MERGEKIND Merge);
	void FreeSteps(UNDOSTEP *pSteps, int *pCount);
	uint TopId(void) { return (this->iUndoCount > 0) ? this->pUndo[this->iUndoCount - 1].uId : 0; }

	TEXTLINE *pLines;
	int iLineCount;
	int iLineCapacity;
	bool bCRLF;
	int iFirstChanged;

	UNDOSTEP *pUndo;
	int iUndoCount;
	UNDOSTEP *pRedo;
	int iRedoCount;
	uint uGroup;
	uint uNextId;
	uint uSavedId;		//The top undo step when it was saved.
	MERGEKIND LastMerge;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
