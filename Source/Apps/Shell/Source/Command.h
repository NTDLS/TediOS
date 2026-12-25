////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _COMMAND_H_
#define _COMMAND_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What was typed, or what is in a batch file, as a tree: "if exist a.txt (type a.txt) else echo There is none" has a command for the text, for the
        block and for the if. CommandParser makes the tree, CommandShell::RunCommand() runs it.

    The texts are as they were written. Their variables are replaced after that, so that a value with a "&" or a ">" in it is only a value.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Types.H"
#include "../../../Common/Text/TextBuffer.h"

#define PIPELINE_STAGES		8

enum COMMANDTYPE {
	COMMAND_NOTHING = 0,	//A comment.
	COMMAND_SIMPLE,			//The commands between "|", with the files for "<" and ">".
	COMMAND_BLOCK,			//One after the other: from pFirst, by their pNext.
	COMMAND_AND,			//pFirst && pSecond
	COMMAND_OR,				//pFirst || pSecond
	COMMAND_IF,				//pSecond is for else, or NULL.
	COMMAND_FOR				//Runs pFirst.
};

enum IFTEST {
	TEST_EXIST = 0,			//sLeft
	TEST_DEFINED,			//sLeft
	TEST_ERRORLEVEL,		//sLeft
	TEST_SAME,				//sLeft == sRight, only as texts.
	TEST_EQUAL,				//The rest as numbers, if both are.
	TEST_NOT_EQUAL,
	TEST_LESS,
	TEST_LESS_EQUAL,
	TEST_GREATER,
	TEST_GREATER_EQUAL
};

enum FORKIND {
	FOR_ITEMS = 0,			//Texts, and the files that match a pattern.
	FOR_DIRECTORIES,		//The same with the directories, /D.
	FOR_NUMBERS,			//start,step,end: /L.
	FOR_LINES				//Of a file, a text or a command: /F.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Command {
public:
	Command(uint uType);
	~Command(void);

	//Calls Change for every text in the tree, which returns the text for in its place. False without memory.
	bool ChangeTexts(char *(*Change)(const char *sText, void *pUserData), void *pUserData);

	uint uType;					//COMMANDTYPE
	Command *pFirst;
	Command *pSecond;
	Command *pNext;				//In a block.

	//COMMAND_SIMPLE. Texts are allocated, NULL if there is none.
	uint uTexts;
	char *sTexts[PIPELINE_STAGES];
	char *sInput;				//As it was written, it can have quotes.
	char *sOutput;
	bool bAppend;

	//COMMAND_IF
	uint uTest;					//IFTEST
	bool bNot;
	bool bIgnoreCase;
	char *sLeft;
	char *sRight;

	//COMMAND_FOR
	uint uKind;					//FORKIND
	char cVariable;
	char *sOptions;				//Of /F.
	char *sSet;					//What is between the parentheses.

private:
	Command(const Command &);
	Command &operator=(const Command &);
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class CommandParser {
public:
	CommandParser(const char *sText);

	bool AtEnd(void);			//Goes to the next line that is not empty.
	//The next command, with everything that belongs to it, also when that is on more lines. NULL after an error, then Error() says what is wrong.
	Command *Next(void);
	const char *Error(void) const { return this->sError; }

	const char *Position(void) const { return this->sPos; }
	void GoTo(const char *sPosition) { this->sPos = sPosition; }

	static bool IsComment(const char *sText);	//REM, or a line that starts with ":".

private:
	Command *ParseList(void);
	Command *ParseOr(void);
	Command *ParseAnd(void);
	Command *ParseOne(void);
	Command *ParseBlock(void);
	Command *ParseIf(void);
	Command *ParseFor(void);
	Command *ParseSimple(void);
	bool ParseRedirection(Command *pCommand, TextBuffer *pText);
	Command *Fail(const char *sText);
	void SkipSpaces(void);
	void SkipLine(void);
	bool AtLineEnd(void) const;
	bool TakeWord(const char *sWord);
	char *TakeOperand(bool bLeft);
	bool Is(const char *sOperator) const;

	const char *sPos;
	const char *sError;
	uint uDepth;				//How many ( are open.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
