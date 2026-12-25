////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _COMPLETION_H_
#define _COMPLETION_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Completes the name before the cursor when Tab is pressed, as in Windows: the first Tab puts in the first name that starts with what was typed, and each
        one after that the next, by name. Shift+Tab goes back. The first word of a command can also be a command of the shell, or something in PATH.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Completion {
public:
	Completion(void);
	~Completion(void);

	static bool OnTab(void *pCompletion, char *sLine, uint uMaxSize, int *pPosition, bool bBack);	//For Keyboard::GetLine().

private:
	Completion(const Completion &);
	Completion &operator=(const Completion &);

	bool Complete(char *sLine, uint uMaxSize, int *pPosition, bool bBack);
	uint FindWord(const char *sLine, int iPosition);
	void Find(const char *sWord, uint uKind);
	void FindFiles(const char *sWord, uint uKind);
	void FindCommands(const char *sWord);
	void FindInPath(const char *sWord);
	void Add(const char *sStart, uint uLength, const char *sName);
	void Sort(void);
	void Clear(void);

	char **sFound;				//Whole words, by name.
	uint uFound;
	uint uSpace;
	uint uCurrent;				//The one that is in the line.
	int iStart;					//Where the word starts in the line.
	bool bQuotes;				//It was typed with quotes.
	bool bGlued;				//It is right behind the command: "cd\apps".
	char sLast[KEYBOARD_LINE_SIZE];	//The line after the last Tab. If it still is the same, the next name follows.
	int iLast;					//The position in it.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
