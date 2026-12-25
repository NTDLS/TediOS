////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _COMPLETION_CPP_
#define _COMPLETION_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See Completion.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"

#include "CommandShell.h"
#include "Completion.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define QUOTED_CHARACTERS	" \t&|<>()^"	//A name with one of these needs quotes.

enum WORDKIND {
	WORD_NOTHING = 0,		//Not a name.
	WORD_COMMAND,			//What starts: a command, an application or a batch file.
	WORD_DIRECTORY,
	WORD_FILE				//Or a directory.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Completion::Completion(void)
{
	this->sFound = NULL;
	this->uFound = 0;
	this->uSpace = 0;
	this->uCurrent = 0;
	this->iStart = 0;
	this->bQuotes = false;
	this->bGlued = false;
	this->sLast[0] = '\0';
	this->iLast = 0;
}

Completion::~Completion(void)
{
	this->Clear();
	free(this->sFound);
}

void Completion::Clear(void)
{
	while(this->uFound)
	{
		free(this->sFound[--this->uFound]);
	}
}

bool Completion::OnTab(void *pCompletion, char *sLine, uint uMaxSize, int *pPosition, bool bBack)
{
	return ((Completion *)pCompletion)->Complete(sLine, uMaxSize, pPosition, bBack);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool IsOneOf(const char *sWord, const char *const *sNames, uint uNames)
{
	for(uint uName = 0; uName < uNames; uName++)
	{
		if(strcmpi(sWord, sNames[uName]) == 0)
		{
			return true;
		}
	}
	return false;
}

//Looks what the word before the cursor is for, a WORDKIND. Sets iStart, bQuotes and bGlued.
uint Completion::FindWord(const char *sLine, int iPosition)
{
	static const char *const sBefore[] = { "Start", "Call", "Where", "Do", "Else" };	//A command follows these.
	static const char *const sOfDirectories[] = { "Cd", "Md", "Rd", "Tree" };
	char sCommand[16] = "";			//The first word of the command. Longer ones are none of these.
	uint uWord = 0;					//Which word of the command this is.
	bool bFile = false;				//It is behind a < or >.
	bool bOpen = false;				//Between quotes.
	int iWord = -1;					//Where the word starts, -1 between two words.
	for(int iChar = 0; iChar < iPosition; iChar++)
	{
		const char cChar = sLine[iChar];
		const bool bSpace = cChar == ' ' || cChar == '\t';
		if(bOpen || (!bSpace && IndexOf("&|<>()", cChar) < 0))
		{
			iWord = (iWord < 0) ? iChar : iWord;
			bOpen = (cChar == '"') ? !bOpen : bOpen;
			iChar += (cChar == '^' && !bOpen && iChar + 1 < iPosition) ? 1 : 0;	//The next one is only a character.
			continue;
		}
		if(iWord >= 0 && !bFile && uWord++ == 0)
		{
			const uint uLength = iChar - iWord;
			memcpy(sCommand, sLine + iWord, (uLength < sizeof(sCommand)) ? uLength : 0);
			sCommand[(uLength < sizeof(sCommand)) ? uLength : 0] = '\0';
			uWord = IsOneOf(sCommand, sBefore, sizeof(sBefore) / sizeof(sBefore[0])) ? 0 : uWord;
		}
		bFile = bFile && iWord < 0;
		iWord = -1;
		if(cChar == '<' || cChar == '>')
		{
			bFile = true;
		}
		else if(!bSpace)
		{
			uWord = 0;
			bFile = false;
		}
	}

	this->iStart = (iWord >= 0) ? iWord : iPosition;
	this->bGlued = false;
	const char *sWord = sLine + this->iStart;
	uint uKind = WORD_FILE;
	if(!bFile && uWord == 0)
	{
		this->bGlued = iPosition - this->iStart > 2 && strnicmp(sWord, "Cd", 2) == 0 && IndexOf("\\/.", sWord[2]) >= 0;
		this->iStart += this->bGlued ? 2 : 0;
		uKind = this->bGlued ? WORD_DIRECTORY : WORD_COMMAND;
	}
	else if(!bFile && IsOneOf(sCommand, sOfDirectories, sizeof(sOfDirectories) / sizeof(sOfDirectories[0])))
	{
		uKind = WORD_DIRECTORY;
	}
	this->bQuotes = this->iStart < iPosition && sLine[this->iStart] == '"';
	return (!this->bGlued && this->iStart < iPosition && sLine[this->iStart] == '/') ? (uint)WORD_NOTHING : uKind;	//An option.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Completion::Complete(char *sLine, uint uMaxSize, int *pPosition, bool bBack)
{
	const int iPosition = *pPosition;
	if(this->uFound && iPosition == this->iLast && strcmp(sLine, this->sLast) == 0)
	{
		this->uCurrent = (this->uCurrent + (bBack ? this->uFound - 1 : 1)) % this->uFound;
	}
	else{
		this->Clear();
		const uint uKind = this->FindWord(sLine, iPosition);
		char sWord[APPLICATION_MAX_PATH];
		uint uLength = 0;
		for(int iChar = this->iStart; iChar < iPosition; iChar++)
		{
			if(sLine[iChar] != '"')
			{
				if(uLength + 2 > sizeof(sWord))
				{
					return false;
				}
				sWord[uLength++] = sLine[iChar];
			}
		}
		sWord[uLength] = '\0';
		this->Find(sWord, uKind);
		this->uCurrent = (bBack && this->uFound) ? this->uFound - 1 : 0;
	}
	if(!this->uFound)
	{
		return false;
	}

	const char *sName = this->sFound[this->uCurrent];
	bool bQuote = this->bQuotes;
	for(const char *sChar = sName; *sChar && !bQuote; sChar++)
	{
		bQuote = IndexOf(QUOTED_CHARACTERS, *sChar) >= 0;
	}
	const char *sAfter = sLine + iPosition;
	sAfter += (bQuote && *sAfter == '"') ? 1 : 0;	//The one that was at the end.

	//A name between quotes can not be right behind the command.
	char sNew[KEYBOARD_LINE_SIZE];
	const uint uNew = this->iStart + strlen(sName) + (bQuote ? (this->bGlued ? 3 : 2) : 0);
	if(uNew + strlen(sAfter) >= sizeof(sNew) || uNew + strlen(sAfter) >= uMaxSize)
	{
		return false;
	}
	memcpy(sNew, sLine, this->iStart);
	snprintf(sNew + this->iStart, sizeof(sNew) - this->iStart, "%s%s%s%s", bQuote ? (this->bGlued ? " \"" : "\"") : "", sName, bQuote ? "\"" : "", sAfter);
	if(bQuote && this->bGlued)
	{
		this->iStart++;
		this->bGlued = false;
	}
	strcpy(sLine, sNew);
	strcpy(this->sLast, sNew);
	*pPosition = uNew;
	this->iLast = uNew;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Completion::Find(const char *sWord, uint uKind)
{
	if(uKind == WORD_NOTHING)
	{
		return;
	}
	if(uKind == WORD_COMMAND && sWord[0] && IndexOf(sWord, '\\') < 0 && IndexOf(sWord, '/') < 0 && IndexOf(sWord, ':') < 0)
	{
		this->FindCommands(sWord);
		this->FindInPath(sWord);
	}
	this->FindFiles(sWord, uKind);
	this->Sort();
}

//Does the file start as a command? Its extension is what follows the last dot.
static bool IsStarted(const char *sName)
{
	const int iDot = LastIndexOf(sName, '.');
	return iDot >= 0 && (strcmpi(sName + iDot, APPLICATION_EXTENSION) == 0 || strcmpi(sName + iDot, BATCH_EXTENSION) == 0);
}

//What is in the directory of the word, which can also be a pattern. The directory stays as it was typed.
void Completion::FindFiles(const char *sWord, uint uKind)
{
	uint uDirectory = 0;
	for(uint uChar = 0; sWord[uChar]; uChar++)
	{
		uDirectory = (IndexOf("\\/:", sWord[uChar]) >= 0) ? uChar + 1 : uDirectory;
	}
	char sPattern[APPLICATION_MAX_PATH + 1];
	char sPath[APPLICATION_MAX_PATH];
	snprintf(sPattern, sizeof(sPattern), "%s*", sWord);
	uint uCount;
	SYSFILEINFO *pFiles = FullPath(sPattern, sPath) ? FileSystem::ListMatches(sPath, &uCount) : NULL;
	for(uint uFile = 0; pFiles && uFile < uCount; uFile++)
	{
		const char *sName = pFiles[uFile].sName;
		const bool bDirectory = (pFiles[uFile].uAttributes & FILEATTRIB_DIRECTORY) != 0;
		if(strcmp(sName, ".") != 0 && strcmp(sName, "..") != 0 && (bDirectory || uKind == WORD_FILE || (uKind == WORD_COMMAND && IsStarted(sName))))
		{
			this->Add(sWord, uDirectory, sName);
		}
	}
	free(pFiles);
}

void Completion::FindCommands(const char *sWord)
{
	const uint uLength = strlen(sWord);
	const char *sName;
	for(uint uIndex = 0; (sName = CommandShell::CommandName(uIndex)) != NULL; uIndex++)
	{
		if(strnicmp(sName, sWord, uLength) == 0)
		{
			this->Add("", 0, sName);
		}
	}
}

//The applications and batch files in the directories of PATH. The extension is only there if it was typed.
void Completion::FindInPath(const char *sWord)
{
	char *sDirectories = GetEnv("PATH");
	for(char *sDirectory = sDirectories; sDirectory && *sDirectory; )
	{
		const int iEnd = IndexOf(sDirectory, ';');
		char *sNext = sDirectory + ((iEnd >= 0) ? iEnd + 1 : (int)strlen(sDirectory));
		if(iEnd >= 0)
		{
			sDirectory[iEnd] = '\0';
		}
		Trim(sDirectory);
		char sPattern[APPLICATION_MAX_PATH * 2];
		char sPath[APPLICATION_MAX_PATH];
		snprintf(sPattern, sizeof(sPattern), "%s\\%s*", sDirectory, sWord);
		uint uCount;
		SYSFILEINFO *pFiles = (sDirectory[0] && sDirectory[1] == ':' && FullPath(sPattern, sPath)) ? FileSystem::ListMatches(sPath, &uCount) : NULL;
		for(uint uFile = 0; pFiles && uFile < uCount; uFile++)
		{
			char *sName = pFiles[uFile].sName;
			if((pFiles[uFile].uAttributes & FILEATTRIB_DIRECTORY) || !IsStarted(sName))
			{
				continue;
			}
			const int iDot = LastIndexOf(sName, '.');
			if((int)strlen(sWord) <= iDot)
			{
				sName[iDot] = '\0';
			}
			this->Add("", 0, sName);
		}
		free(pFiles);
		sDirectory = sNext;
	}
	free(sDirectories);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Adds the start of a word, followed by the name. Without memory, it is not among what was found.
void Completion::Add(const char *sStart, uint uLength, const char *sName)
{
	if(this->uFound == this->uSpace)
	{
		const uint uMore = this->uSpace ? this->uSpace * 2 : 64;
		char **sMore = (char **)realloc(this->sFound, uMore * sizeof(char *));
		if(!sMore)
		{
			return;
		}
		this->sFound = sMore;
		this->uSpace = uMore;
	}
	char *sWord = (char *)malloc(uLength + strlen(sName) + 1);
	if(sWord)
	{
		memcpy(sWord, sStart, uLength);
		strcpy(sWord + uLength, sName);
		this->sFound[this->uFound++] = sWord;
	}
}

//By name, and each only once: an application can be in more than one directory.
void Completion::Sort(void)
{
	uint uGap = 1;
	while(uGap < this->uFound / 3)
	{
		uGap = uGap * 3 + 1;
	}
	for(; uGap; uGap /= 3)
	{
		for(uint uWord = uGap; uWord < this->uFound; uWord++)
		{
			char *sWord = this->sFound[uWord];
			uint uAt = uWord;
			for(; uAt >= uGap && strcmpi(this->sFound[uAt - uGap], sWord) > 0; uAt -= uGap)
			{
				this->sFound[uAt] = this->sFound[uAt - uGap];
			}
			this->sFound[uAt] = sWord;
		}
	}
	uint uKept = 0;
	for(uint uWord = 0; uWord < this->uFound; uWord++)
	{
		if(uKept && strcmpi(this->sFound[uKept - 1], this->sFound[uWord]) == 0)
		{
			free(this->sFound[uWord]);
			continue;
		}
		this->sFound[uKept++] = this->sFound[uWord];
	}
	this->uFound = uKept;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
