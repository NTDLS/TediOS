////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _COMMAND_CPP_
#define _COMMAND_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See Command.h. From weak to strong: "&" and the end of a line, "||", "&&", "|". What follows an if or a for on its line all belongs to it.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/Application/API.h"

#include "Command.h"

#define MAX_DEPTH	100		//Blocks in blocks. Each needs some of the stack.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Command::Command(uint uType)
{
	this->uType = uType;
	this->pFirst = NULL;
	this->pSecond = NULL;
	this->pNext = NULL;
	this->uTexts = 0;
	memset(this->sTexts, 0, sizeof(this->sTexts));
	this->sInput = NULL;
	this->sOutput = NULL;
	this->bAppend = false;
	this->uTest = TEST_SAME;
	this->bNot = false;
	this->bIgnoreCase = false;
	this->sLeft = NULL;
	this->sRight = NULL;
	this->uKind = FOR_ITEMS;
	this->cVariable = '\0';
	this->sOptions = NULL;
	this->sSet = NULL;
}

Command::~Command(void)
{
	//The commands of a block one after the other: there can be many.
	Command *pChild = this->pFirst;
	while(pChild)
	{
		Command *pFollowing = pChild->pNext;
		pChild->pNext = NULL;
		delete pChild;
		pChild = pFollowing;
	}
	delete this->pSecond;
	for(uint uText = 0; uText < this->uTexts; uText++)
	{
		free(this->sTexts[uText]);
	}
	free(this->sInput);
	free(this->sOutput);
	free(this->sLeft);
	free(this->sRight);
	free(this->sOptions);
	free(this->sSet);
}

static bool ChangeText(char **psText, char *(*Change)(const char *sText, void *pUserData), void *pUserData)
{
	if(!*psText)
	{
		return true;
	}
	char *sNew = Change(*psText, pUserData);
	if(!sNew)
	{
		return false;
	}
	free(*psText);
	*psText = sNew;
	return true;
}

bool Command::ChangeTexts(char *(*Change)(const char *sText, void *pUserData), void *pUserData)
{
	for(uint uText = 0; uText < this->uTexts; uText++)
	{
		if(!ChangeText(&this->sTexts[uText], Change, pUserData))
		{
			return false;
		}
	}
	if(!ChangeText(&this->sInput, Change, pUserData) || !ChangeText(&this->sOutput, Change, pUserData) || !ChangeText(&this->sLeft, Change, pUserData)
		|| !ChangeText(&this->sRight, Change, pUserData) || !ChangeText(&this->sOptions, Change, pUserData) || !ChangeText(&this->sSet, Change, pUserData))
	{
		return false;
	}
	for(Command *pChild = this->pFirst; pChild; pChild = pChild->pNext)
	{
		if(!pChild->ChangeTexts(Change, pUserData))
		{
			return false;
		}
	}
	return !this->pSecond || this->pSecond->ChangeTexts(Change, pUserData);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

CommandParser::CommandParser(const char *sText)
{
	this->sPos = sText;
	this->sError = NULL;
	this->uDepth = 0;
}

static bool IsBlank(char cChar)
{
	return cChar == ' ' || cChar == '\t';
}

static bool IsLineEnd(char cChar)
{
	return cChar == '\0' || cChar == '\n' || cChar == '\r';
}

//Does the text start with this word, and is that all of the word?
static bool StartsWithWord(const char *sText, const char *sWord)
{
	const uint uLength = strlen(sWord);
	const char cNext = strnicmp(sText, sWord, uLength) == 0 ? sText[uLength] : 'x';
	return IsBlank(cNext) || IsLineEnd(cNext) || cNext == '(' || cNext == '"' || cNext == '/' || cNext == ')' || cNext == '%';
}

bool CommandParser::IsComment(const char *sText)
{
	return sText[0] == ':' || StartsWithWord(sText, "REM");
}

Command *CommandParser::Fail(const char *sText)
{
	this->sError = this->sError ? this->sError : sText;
	return NULL;
}

void CommandParser::SkipSpaces(void)
{
	while(IsBlank(*this->sPos))
	{
		this->sPos++;
	}
}

void CommandParser::SkipLine(void)
{
	while(!this->AtLineEnd())
	{
		this->sPos++;
	}
}

bool CommandParser::AtLineEnd(void) const
{
	return IsLineEnd(*this->sPos);
}

bool CommandParser::AtEnd(void)
{
	while(IsBlank(*this->sPos) || *this->sPos == '\n' || *this->sPos == '\r')
	{
		this->sPos++;
	}
	return *this->sPos == '\0';
}

//Goes past the word if it is next.
bool CommandParser::TakeWord(const char *sWord)
{
	this->SkipSpaces();
	if(!StartsWithWord(this->sPos, sWord))
	{
		return false;
	}
	this->sPos += strlen(sWord);
	return true;
}

bool CommandParser::Is(const char *sOperator) const
{
	return strncmp(this->sPos, sOperator, strlen(sOperator)) == 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Command *CommandParser::Next(void)
{
	this->sError = NULL;
	this->uDepth = 0;
	if(this->AtEnd())
	{
		return NULL;
	}
	if(*this->sPos == ':')
	{
		this->SkipLine(); //A label.
		return new Command(COMMAND_NOTHING);
	}
	Command *pCommand = this->ParseList();
	if(pCommand && !this->AtLineEnd())
	{
		delete pCommand;
		return this->Fail((*this->sPos == ')') ? "There is a ) without a (." : "Something follows that does not belong there.");
	}
	return pCommand;
}

//Adds a command to the end of a block, *pppLink is where the next one goes.
static void AddToBlock(Command ***pppLink, Command *pCommand)
{
	**pppLink = pCommand;
	*pppLink = &pCommand->pNext;
}

//What is between "&", to the end of the line or the ")".
Command *CommandParser::ParseList(void)
{
	Command *pCommand = this->ParseOr();
	this->SkipSpaces();
	if(!pCommand || *this->sPos != '&')
	{
		return pCommand;
	}
	Command *pBlock = new Command(COMMAND_BLOCK);
	Command **ppLink = &pBlock->pFirst;
	AddToBlock(&ppLink, pCommand);
	while(*this->sPos == '&')
	{
		this->sPos++;
		this->SkipSpaces();
		if(this->AtLineEnd() || (*this->sPos == ')' && this->uDepth))
		{
			break;
		}
		pCommand = this->ParseOr();
		if(!pCommand)
		{
			delete pBlock;
			return NULL;
		}
		AddToBlock(&ppLink, pCommand);
		this->SkipSpaces();
	}
	return pBlock;
}

static Command *Combine(uint uType, Command *pFirst, Command *pSecond)
{
	if(!pSecond)
	{
		delete pFirst;
		return NULL;
	}
	Command *pBoth = new Command(uType);
	pBoth->pFirst = pFirst;
	pBoth->pSecond = pSecond;
	return pBoth;
}

Command *CommandParser::ParseOr(void)
{
	Command *pCommand = this->ParseAnd();
	for(this->SkipSpaces(); pCommand && this->Is("||"); this->SkipSpaces())
	{
		this->sPos += 2;
		pCommand = Combine(COMMAND_OR, pCommand, this->ParseAnd());
	}
	return pCommand;
}

Command *CommandParser::ParseAnd(void)
{
	Command *pCommand = this->ParseOne();
	for(this->SkipSpaces(); pCommand && this->Is("&&"); this->SkipSpaces())
	{
		this->sPos += 2;
		pCommand = Combine(COMMAND_AND, pCommand, this->ParseOne());
	}
	return pCommand;
}

Command *CommandParser::ParseOne(void)
{
	this->SkipSpaces();
	while(*this->sPos == '@') //CommandShell looks at the one at the start of a line. The others mean nothing.
	{
		this->sPos++;
		this->SkipSpaces();
	}
	if(*this->sPos == '(')
	{
		this->sPos++;
		Command *pBlock = this->ParseBlock();
		this->SkipSpaces();
		if(pBlock && (*this->sPos == '>' || *this->sPos == '<' || (*this->sPos == '|' && this->sPos[1] != '|')))
		{
			delete pBlock;
			return this->Fail("A block can not have a |, < or >, only the commands in it.");
		}
		return pBlock;
	}
	if(IsComment(this->sPos))
	{
		this->SkipLine();
		return new Command(COMMAND_NOTHING);
	}
	if(this->TakeWord("IF"))
	{
		return this->ParseIf();
	}
	if(this->TakeWord("FOR"))
	{
		return this->ParseFor();
	}
	return this->ParseSimple();
}

//After the "(": the lines to the ")".
Command *CommandParser::ParseBlock(void)
{
	if(this->uDepth == MAX_DEPTH)
	{
		return this->Fail("There are too many blocks in each other.");
	}
	this->uDepth++;
	Command *pBlock = new Command(COMMAND_BLOCK);
	Command **ppLink = &pBlock->pFirst;
	for(;;)
	{
		if(this->AtEnd())
		{
			delete pBlock;
			return this->Fail("A ) is missing.");
		}
		if(*this->sPos == ')')
		{
			this->sPos++;
			this->uDepth--;
			return pBlock;
		}
		Command *pCommand = this->ParseList();
		if(!pCommand)
		{
			delete pBlock;
			return NULL;
		}
		AddToBlock(&ppLink, pCommand);
		if(!this->AtLineEnd() && *this->sPos != ')')
		{
			delete pBlock;
			return this->Fail("Something follows that does not belong there.");
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A word of an if, which can have quotes. The left one also ends at "==".
char *CommandParser::TakeOperand(bool bLeft)
{
	TextBuffer Word;
	bool bQuotes = false;
	this->SkipSpaces();
	while(!this->AtLineEnd() && (bQuotes || !(IsBlank(*this->sPos) || (bLeft && this->Is("==")))))
	{
		bQuotes = (*this->sPos == '"') ? !bQuotes : bQuotes;
		Word.Add(*this->sPos++);
	}
	if(!Word.Length())
	{
		(void)this->Fail("The if is not complete.");
	}
	return Word.Take();
}

Command *CommandParser::ParseIf(void)
{
	static const struct { const char *sName; uint uTest; } Tests[] = { { "EQU", TEST_EQUAL }, { "NEQ", TEST_NOT_EQUAL }, { "LSS", TEST_LESS }, { "LEQ", TEST_LESS_EQUAL },
		{ "GTR", TEST_GREATER }, { "GEQ", TEST_GREATER_EQUAL } };
	Command *pIf = new Command(COMMAND_IF);
	for(;;)
	{
		if(this->TakeWord("/I"))
		{
			pIf->bIgnoreCase = true;
		}
		else if(this->TakeWord("NOT"))
		{
			pIf->bNot = !pIf->bNot;
		}
		else{
			break;
		}
	}

	bool bOne = true;
	if(this->TakeWord("EXIST"))
	{
		pIf->uTest = TEST_EXIST;
	}
	else if(this->TakeWord("DEFINED"))
	{
		pIf->uTest = TEST_DEFINED;
	}
	else if(this->TakeWord("ERRORLEVEL"))
	{
		pIf->uTest = TEST_ERRORLEVEL;
	}
	else{
		bOne = false;
	}
	pIf->sLeft = this->TakeOperand(!bOne);
	if(pIf->sLeft && !bOne)
	{
		this->SkipSpaces();
		bool bFound = this->Is("==");
		if(bFound)
		{
			this->sPos += 2;
		}
		for(uint uTest = 0; !bFound && uTest < sizeof(Tests) / sizeof(Tests[0]); uTest++)
		{
			bFound = this->TakeWord(Tests[uTest].sName);
			pIf->uTest = bFound ? Tests[uTest].uTest : pIf->uTest;
		}
		if(!bFound)
		{
			(void)this->Fail("The if has no comparison, like == or EQU.");
		}
		else{
			pIf->sRight = this->TakeOperand(false);
		}
	}

	pIf->pFirst = this->sError ? NULL : this->ParseList();
	if(!pIf->pFirst)
	{
		delete pIf;
		return NULL;
	}
	if(pIf->pFirst->uType == COMMAND_BLOCK && this->TakeWord("ELSE"))
	{
		pIf->pSecond = this->ParseList();
		if(!pIf->pSecond)
		{
			delete pIf;
			return NULL;
		}
	}
	return pIf;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Command *CommandParser::ParseFor(void)
{
	Command *pFor = new Command(COMMAND_FOR);
	if(this->TakeWord("/D"))
	{
		pFor->uKind = FOR_DIRECTORIES;
	}
	else if(this->TakeWord("/L"))
	{
		pFor->uKind = FOR_NUMBERS;
	}
	else if(this->TakeWord("/F"))
	{
		pFor->uKind = FOR_LINES;
		this->SkipSpaces();
		if(*this->sPos == '"')
		{
			TextBuffer Options;
			for(this->sPos++; !this->AtLineEnd() && *this->sPos != '"'; this->sPos++)
			{
				Options.Add(*this->sPos);
			}
			this->sPos += (*this->sPos == '"') ? 1 : 0;
			pFor->sOptions = Options.Take();
		}
	}

	this->SkipSpaces();
	const uint uSigns = this->Is("%%") ? 2 : this->Is("%") ? 1 : 0;
	const char cVariable = uSigns ? this->sPos[uSigns] : '\0';
	if(IsLetter(cVariable) && IsBlank(this->sPos[uSigns + 1]))
	{
		pFor->cVariable = cVariable;
		this->sPos += uSigns + 1;
	}
	if(!pFor->cVariable || !this->TakeWord("IN"))
	{
		delete pFor;
		return this->Fail("A for needs a variable of one letter and what it goes through: for %%A in (*.txt) do ...");
	}
	this->SkipSpaces();
	if(*this->sPos != '(')
	{
		delete pFor;
		return this->Fail("After the in of a for comes a (.");
	}

	TextBuffer Set;
	char cQuote = '\0';
	for(this->sPos++; *this->sPos && (cQuote || *this->sPos != ')'); this->sPos++)
	{
		const char cChar = *this->sPos;
		const bool bQuote = cChar == '"' || (pFor->uKind == FOR_LINES && (cChar == '\'' || cChar == '`'));
		cQuote = (cQuote == cChar) ? '\0' : (bQuote && !cQuote) ? cChar : cQuote;
		Set.Add((cChar == '\n' || cChar == '\r') ? ' ' : cChar);
	}
	if(*this->sPos != ')')
	{
		delete pFor;
		return this->Fail("A ) is missing.");
	}
	this->sPos++;
	pFor->sSet = Set.Take();
	if(!this->TakeWord("DO"))
	{
		delete pFor;
		return this->Fail("The for has no do.");
	}
	pFor->pFirst = this->ParseList();
	if(!pFor->pFirst)
	{
		delete pFor;
		return NULL;
	}
	return pFor;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Takes what was read so far as the next command between "|".
static bool AddText(Command *pCommand, TextBuffer *pText)
{
	char *sText = pText->Take();
	if(!sText || Trim(sText) == 0)
	{
		free(sText);
		return false;
	}
	pCommand->sTexts[pCommand->uTexts++] = sText;
	return true;
}

Command *CommandParser::ParseSimple(void)
{
	Command *pCommand = new Command(COMMAND_SIMPLE);
	TextBuffer Text;
	bool bQuotes = false;
	while(!this->AtLineEnd())
	{
		const char cChar = *this->sPos;
		if(cChar == '^' && !bQuotes)
		{
			//The next character is only a character. At the end of a line, the next line belongs to this one.
			this->sPos++;
			if(this->AtLineEnd())
			{
				this->sPos += this->Is("\r\n") ? 2 : *this->sPos ? 1 : 0;
				continue;
			}
			Text.Add(*this->sPos++);
			continue;
		}
		if(!bQuotes && (cChar == '&' || (cChar == ')' && this->uDepth) || this->Is("||")))
		{
			break;
		}
		if(!bQuotes && cChar == '|')
		{
			this->sPos++;
			if(pCommand->sOutput || pCommand->uTexts + 1 == PIPELINE_STAGES || !AddText(pCommand, &Text))
			{
				const char *sWhy = pCommand->sOutput ? "Only the last command can have a >." : pCommand->uTexts + 1 == PIPELINE_STAGES
					? "Too many commands are connected with |, 8 is the most." : "There is no command before the |.";
				delete pCommand;
				return this->Fail(sWhy);
			}
			continue;
		}
		if(!bQuotes && (cChar == '<' || cChar == '>'))
		{
			if(!this->ParseRedirection(pCommand, &Text))
			{
				delete pCommand;
				return NULL;
			}
			continue;
		}
		bQuotes = (cChar == '"') ? !bQuotes : bQuotes;
		Text.Add(cChar);
		this->sPos++;
	}
	if(!AddText(pCommand, &Text))
	{
		const char *sWhy = pCommand->uTexts ? "There is no command after the |." : "A command is missing.";
		delete pCommand;
		return this->Fail(sWhy);
	}
	return pCommand;
}

/*
	"<", ">" or ">>" with the name of the file. 1 or 2 before it is the text or the errors in Windows, if it is a word of its own. In TediOS both are the same text: "1>" is
		">", and "2>nul" and "2>&1" do nothing.
*/
bool CommandParser::ParseRedirection(Command *pCommand, TextBuffer *pText)
{
	const uint uLength = pText->Length();
	const char cLast = uLength ? pText->Text()[uLength - 1] : '\0';
	const bool bNumber = (cLast == '1' || cLast == '2') && (uLength == 1 || IsBlank(pText->Text()[uLength - 2]));
	if(bNumber)
	{
		pText->Cut(uLength - 1);
	}
	const bool bErrors = bNumber && cLast == '2';
	const bool bInput = *this->sPos++ == '<';
	const bool bAppend = !bInput && *this->sPos == '>';
	this->sPos += bAppend ? 1 : 0;
	if(bErrors && this->Is("&1"))
	{
		this->sPos += 2;
		return true;
	}
	this->SkipSpaces();

	TextBuffer Name;
	bool bQuotes = false;
	while(!this->AtLineEnd() && (bQuotes || !(IsBlank(*this->sPos) || *this->sPos == '|' || *this->sPos == '<' || *this->sPos == '>' || *this->sPos == '&'
		|| (*this->sPos == ')' && this->uDepth))))
	{
		bQuotes = (*this->sPos == '"') ? !bQuotes : bQuotes;
		Name.Add(*this->sPos++);
	}
	if(!Name.Length())
	{
		(void)this->Fail("The name of a file is missing.");
		return false;
	}
	if(bErrors)
	{
		if(strcmpi(Name.Text(), "NUL") == 0)
		{
			return true;
		}
		(void)this->Fail("Errors can not go to a file of their own, they are part of the text.");
		return false;
	}
	if(bInput)
	{
		if(pCommand->uTexts || pCommand->sInput)
		{
			(void)this->Fail("Only the first command can have a <, and only one.");
			return false;
		}
		pCommand->sInput = Name.Take();
		return true;
	}
	if(pCommand->sOutput)
	{
		(void)this->Fail("The text can only go to one file.");
		return false;
	}
	pCommand->sOutput = Name.Take();
	pCommand->bAppend = bAppend;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
