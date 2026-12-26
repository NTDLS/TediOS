////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SCINTILLA_LANGUAGES_H_
#define _SCINTILLA_LANGUAGES_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The languages that ScintillaEditor knows by itself. Lexilla has more than a hundred lexers, which find the parts of a text, but it does not know the
        keywords, nor which parts should look the same: that is here.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Types.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define LANGUAGE_WORD_LISTS		4

typedef struct _tag_Language {
	const char *sName;							//For SetLanguage().
	const char *sLexer;							//Of Lexilla. More than one language can use the same.
	const char *sExtensions;					//Of its files, with a space before and after each: " .c .h ".
	const char *sWords[LANGUAGE_WORD_LISTS];	//The keywords, with spaces between them. What each list is for differs between the lexers.
} LANGUAGE;

namespace Languages {
	const LANGUAGE *Find(const char *sName);			//NULL if it is not here. It can still be the name of a lexer.
	const LANGUAGE *FindByFile(const char *sFileName);
	//What the styles of a lexer (SCLEX_*) are, one character for each, starting with style 0: 'c' a comment, 's' a string, 'n' a number, 'k' a keyword,
	//	'i' a name that is written in a special way, 'e' an error. All others, also those after the end, are normal text. NULL for no such lexer.
	const char *Styles(int iLexer);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
