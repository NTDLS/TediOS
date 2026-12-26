////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _VISUALDEV_CODEEDITOR_H_
#define _VISUALDEV_CODEEDITOR_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    CodeEditor: a ScintillaEditor that knows about blocks, words and bookmarks. The menu of the form has the keys for them.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Scintilla/ScintillaEditor.h"
#include "../../../ApplicationBuilder/Source/Strings.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class CodeEditor : public ScintillaEditor {
public:
	CodeEditor(void);

	bool GoToMatchingBrace(void);		//From the brace at the cursor, or before it. False if there is none.
	void CutLine(void) { this->Send(SCI_LINECUT); }
	void DeleteLine(void) { this->Send(SCI_LINEDELETE); }
	void ChangeCase(bool bUpper) { this->Send(bUpper ? SCI_UPPERCASE : SCI_LOWERCASE); }	//Of the selection.
	void GoToPlace(int iLine, int iColumn);	//The column is a byte. The cursor stays in the line.
	String WordAtCursor(void);			//The selection if it is in one line, or the word there.
	String ExpressionAtCursor(void);	//Like WordAtCursor(), but with what is before a member: pForm->Items.
	void ToggleBookmark(void);
	bool GoToBookmark(bool bForward);	//Wraps. False if there is none.
	bool IncludeAtCursor(String *pName, bool *pSystem);	//The file of an #include in this line. *pSystem: with "<".

	static String LineText(ScintillaEditor *pEditor, int iLine);	//Without the line break.

protected:
	virtual bool OnKeyDown(const KEYPRESS *pKey);
	virtual void IndentLine(long iPosition, char *sText, int *pLength, int iSize);

private:
	long FindMatchingBrace(long iBrace);	//-1 if it has none, or if there is no brace.
	bool TypeClosingBrace(void);
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
