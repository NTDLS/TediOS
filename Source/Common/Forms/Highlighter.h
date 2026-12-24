////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_HIGHLIGHTER_H_
#define _FORMS_HIGHLIGHTER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Highlighter: tells a SyntaxEditor what the parts of the text are, like comments and keywords, so that it gives them colors. There is one
        for each language. This one is for .ini files:

            class IniHighlighter : public Highlighter {
            public:
                virtual int HighlightLine(const char *pText, int iLength, int iState, byte *pKinds)
                {
                    if(iLength > 0 && pText[0] == ';')
                    {
                        memset(pKinds, SYNTAX_COMMENT, iLength);
                    }
                    return 0;
                }
            };

            this->Editor.SetHighlighter(&this->Ini);
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Types.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//What a character is part of. The colors are in SyntaxEditor.cpp.
#define SYNTAX_TEXT			0
#define SYNTAX_KEYWORD		1
#define SYNTAX_STRING		2
#define SYNTAX_NUMBER		3
#define SYNTAX_COMMENT		4
#define SYNTAX_NAME			5	//A name that is written in a special way, like a variable with a "$" or a quoted column.
#define SYNTAX_KINDS		6

class Highlighter {
public:
	virtual ~Highlighter(void) { }

	//Sets SYNTAX_* for each byte of a line, which are all SYNTAX_TEXT before. The text is not ended by a null.
	//	iState is what this function returned for the line before, 0 for the first line. With it, comments and strings can be
	//	longer than one line. It can be called for any line at any time, so nothing else can be remembered.
	virtual int HighlightLine(const char *pText, int iLength, int iState, byte *pKinds) = 0;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
