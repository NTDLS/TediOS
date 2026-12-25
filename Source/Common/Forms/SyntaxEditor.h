////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_SYNTAXEDITOR_H_
#define _FORMS_SYNTAXEDITOR_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    SyntaxEditor: a TextEditor that gives the parts of the text colors, like comments and keywords. A Highlighter knows the language:

            this->Editor.SetHighlighter(&this->SQLColors);
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "TextEditor.h"
#include "Highlighter.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class SyntaxEditor : public TextEditor {
public:
	SyntaxEditor(void);
	virtual ~SyntaxEditor(void);

	void SetHighlighter(Highlighter *pHighlighter);	//The editor does not own it. NULL for none.
	Highlighter *GetHighlighter(void) { return this->pHighlighter; }

protected:
	virtual void PaintText(Painter *pPainter, int iX, int iY, const char *pText, int iLength, int iLine, int iScreenColumn);

	const byte *Highlight(int iLine);	//SYNTAX_* of each byte of the line, until the next call. NULL without a highlighter or memory.

private:
	Highlighter *pHighlighter;
	int *pStates;						//What the highlighter gave for the line before each line.
	int iStates;						//How many of them are right.
	int iStateCapacity;
	byte *pKinds;						//Of the line that was highlighted last.
	int iKindCapacity;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
