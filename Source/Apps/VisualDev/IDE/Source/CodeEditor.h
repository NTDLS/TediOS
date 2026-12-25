////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _VISUALDEV_CODEEDITOR_H_
#define _VISUALDEV_CODEEDITOR_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    CodeEditor: a SyntaxEditor that knows about blocks, lines and bookmarks. The menu of the form has the keys for them.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Forms/SyntaxEditor.h"
#include "../../../ApplicationBuilder/Source/Strings.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class CodeEditor : public SyntaxEditor {
public:
	CodeEditor(void);

	bool GoToMatchingBrace(void);		//From the brace at the cursor, or before it. False if there is none.
	void CutLine(void);
	void DeleteLine(void);
	void ChangeCase(bool bUpper);		//Of the selection.
	String WordAtCursor(void);			//The selection if it is in one line, or the word there.
	String ExpressionAtCursor(void);	//Like WordAtCursor(), but with what is before a member: pForm->Items.
	void ToggleBookmark(void);
	bool GoToBookmark(bool bForward);	//Wraps. False if there is none.
	bool IncludeAtCursor(String *pName, bool *pSystem);	//The file of an #include in this line. *pSystem: with "<".

protected:
	virtual bool OnKeyDown(const KEYPRESS *pKey);
	virtual void IndentLine(char *sText, int *pLength, int iSize);

private:
	bool FindMatchingBrace(TEXTPOS From, TEXTPOS *pOut);
	void SelectLine(void);				//With the line break.
	bool TypeClosingBrace(void);
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
