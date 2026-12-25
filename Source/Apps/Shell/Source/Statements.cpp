////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _STATEMENTS_CPP_
#define _STATEMENTS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The part of CommandShell that puts commands together: "&&", blocks, if, for, call, goto, and batch files. As in Windows, so that a batch file can run on both.
        Documentation\Guide\BatchFiles.md says what is different.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/Application/API.h"

#include "CommandShell.h"
#include "Pipeline.h"

//What /F of a for has in its quotes.
typedef struct _tag_Line_Options {
	char cComment;				//eol: a line that starts with it is left out.
	uint uSkip;					//Lines at the start.
	char sSeparators[64];		//delims
	bool bWords[32];			//tokens: which words of the line, from 1.
	bool bRest;					//"*": what follows after the last one.
	bool bBackQuotes;			//usebackq
} LINEOPTIONS;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//For Command::ChangeTexts().
typedef struct _tag_Expansion {
	const BatchFile *pBatch;
	int iErrorLevel;
} EXPANSION;

static char *ExpandText(const char *sText, void *pUserData)
{
	const EXPANSION *pExpansion = (const EXPANSION *)pUserData;
	return Variables::Expand(sText, pExpansion->pBatch, pExpansion->iErrorLevel);
}

//Replaces the variables in all of it before it runs, also in its blocks: in Windows that is so, and some batch files count on it.
bool CommandShell::Expand(Command *pCommand)
{
	EXPANSION Expansion = { this->pBatch, this->iErrorLevel };
	if(pCommand->ChangeTexts(ExpandText, &Expansion))
	{
		return true;
	}
	StartLine();
	printf("There is not enough memory for the command.");
	this->iResult = this->iErrorLevel = EXIT_FAILED;
	return false;
}

uint CommandShell::Execute(const char *sText)
{
	CommandParser Parser(sText);
	uint uFlow = FLOW_NEXT;
	Keyboard::KillCommand(false);
	this->iResult = 0;
	while(uFlow == FLOW_NEXT && !Parser.AtEnd())
	{
		Command *pCommand = Parser.Next();
		if(!pCommand)
		{
			StartLine();
			printf("%s", Parser.Error());
			this->iResult = this->iErrorLevel = 1;
			break;
		}
		uFlow = this->Expand(pCommand) ? this->RunCommand(pCommand) : FLOW_NEXT;
		delete pCommand;
	}
	if(uFlow == FLOW_STOP)
	{
		this->iResult = EXIT_FAILED;
		Keyboard::KillCommand(false);
	}
	return uFlow;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint CommandShell::RunCommand(Command *pCommand)
{
	uint uFlow;
	switch(pCommand->uType)
	{
		case COMMAND_SIMPLE:
			return this->RunSimple(pCommand);
		case COMMAND_BLOCK:
			return this->RunBlock(pCommand);
		case COMMAND_AND:
			uFlow = this->RunCommand(pCommand->pFirst);
			return (uFlow == FLOW_NEXT && !this->iResult) ? this->RunCommand(pCommand->pSecond) : uFlow;
		case COMMAND_OR:
			uFlow = this->RunCommand(pCommand->pFirst);
			return (uFlow == FLOW_NEXT && this->iResult) ? this->RunCommand(pCommand->pSecond) : uFlow;
		case COMMAND_IF:
			return this->RunIf(pCommand);
		case COMMAND_FOR:
			return this->RunFor(pCommand);
	}
	return FLOW_NEXT;
}

uint CommandShell::RunBlock(Command *pCommand)
{
	uint uFlow = FLOW_NEXT;
	for(Command *pChild = pCommand->pFirst; pChild && uFlow == FLOW_NEXT; pChild = pChild->pNext)
	{
		uFlow = this->RunCommand(pChild);
	}
	return uFlow;
}

//A command that changes something in the shell itself, and says nothing when it works. In another shell, with its text in a file, it would do nothing.
static bool ChangesShell(const char *sText)
{
	static const struct { const char *sName; bool bAlone; } Commands[] = { { "Setlocal", true }, { "Endlocal", true }, { "Exit", true }, { "Shift", true },
		{ "Goto", true }, { "Cd", false }, { "Path", false }, { "Set", false } };	//Alone, the last ones display something.
	uint uName = 0;
	while(IsLetter(sText[uName]))
	{
		uName++;
	}
	if(uName == 1 && sText[1] == ':' && sText[2] == '\0')
	{
		return true; //Another disk.
	}
	for(uint uCommand = 0; uCommand < sizeof(Commands) / sizeof(Commands[0]); uCommand++)
	{
		if(strlen(Commands[uCommand].sName) == uName && strnicmp(sText, Commands[uCommand].sName, uName) == 0)
		{
			const bool bSet = strcmp(Commands[uCommand].sName, "Set") == 0;
			return bSet ? IndexOf(sText, '=') >= 0 : (Commands[uCommand].bAlone || sText[uName]);
		}
	}
	return false;
}

uint CommandShell::RunSimple(Command *pCommand)
{
	//The values of the loops. The command itself stays as it is, for the next time.
	char *sTexts[PIPELINE_STAGES + 2] = { NULL };
	const char *const sFrom[2] = { pCommand->sInput, pCommand->sOutput };
	bool bGood = true;
	for(uint uText = 0; uText < pCommand->uTexts; uText++)
	{
		sTexts[uText] = Variables::ExpandLoops(pCommand->sTexts[uText], &this->Loops);
		bGood = bGood && sTexts[uText];
	}
	for(uint uFile = 0; uFile < 2; uFile++)
	{
		sTexts[PIPELINE_STAGES + uFile] = sFrom[uFile] ? Variables::ExpandLoops(sFrom[uFile], &this->Loops) : NULL;
		bGood = bGood && (sTexts[PIPELINE_STAGES + uFile] || !sFrom[uFile]);
	}

	uint uFlow = FLOW_NEXT;
	this->iResult = 0;
	if(!bGood)
	{
		StartLine();
		printf("There is not enough memory for the command.");
		this->iResult = this->iErrorLevel = EXIT_FAILED;
	}
	else if(pCommand->uTexts == 1 && ((!pCommand->sInput && !pCommand->sOutput) || ChangesShell(sTexts[0])))
	{
		if(Trim(sTexts[0]) != 0) //There can be nothing left of it.
		{
			uFlow = this->ExecuteCommand(sTexts[0]);
		}
	}
	else{
		Pipeline *pPipeline = new Pipeline(&this->Files); //Too large for the stack.
		this->iResult = pPipeline->Run(sTexts, pCommand->uTexts, sTexts[PIPELINE_STAGES], sTexts[PIPELINE_STAGES + 1], pCommand->bAppend);
		this->iErrorLevel = this->iResult;
		delete pPipeline;
	}
	for(uint uText = 0; uText < sizeof(sTexts) / sizeof(sTexts[0]); uText++)
	{
		free(sTexts[uText]);
	}
	if(this->pBatch && uFlow == FLOW_NEXT)
	{
		StartLine();
	}
	if(uFlow != FLOW_EXIT && Keyboard::KillCommand())
	{
		return FLOW_STOP;
	}
	return uFlow;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool IsNumber(const char *sText)
{
	sText += (*sText == '-') ? 1 : 0;
	bool bDigits = false;
	for(; *sText; sText++)
	{
		if(*sText < '0' || *sText > '9')
		{
			return false;
		}
		bDigits = true;
	}
	return bDigits;
}

//A file, a directory, or a pattern that something matches.
static bool Exists(char *sName)
{
	char sPath[APPLICATION_MAX_PATH];
	SYSFILEINFO Info;
	Variables::Unquote(sName);
	const uint uLength = strlen(sName);
	if(uLength > 4 && strcmpi(sName + uLength - 4, "\\NUL") == 0) //How DOS asks for a directory.
	{
		sName[uLength - 4] = '\0';
	}
	if(!sName[0] || !FullPath(sName, sPath))
	{
		return false;
	}
	if(FileSystem::HasPattern(sPath))
	{
		uint uCount = 0;
		free(FileSystem::ListMatches(sPath, &uCount));
		return uCount != 0;
	}
	if(FileSystem::GetFileInfo(sPath, &Info))
	{
		return true;
	}
	return uLength > 4 && strcmpi(sName + uLength - 4, ".exe") == 0 && FindApplication(sName, sPath); //An application of Windows that is here under its own name.
}

static bool Compare(uint uTest, int iDifference)
{
	switch(uTest)
	{
		case TEST_NOT_EQUAL: return iDifference != 0;
		case TEST_LESS: return iDifference < 0;
		case TEST_LESS_EQUAL: return iDifference <= 0;
		case TEST_GREATER: return iDifference > 0;
		case TEST_GREATER_EQUAL: return iDifference >= 0;
	}
	return iDifference == 0;
}

bool CommandShell::Test(Command *pCommand)
{
	char *sLeft = Variables::ExpandLoops(pCommand->sLeft, &this->Loops);
	char *sRight = Variables::ExpandLoops(pCommand->sRight ? pCommand->sRight : "", &this->Loops);
	bool bResult = false;
	if(sLeft && sRight)
	{
		if(pCommand->uTest == TEST_EXIST)
		{
			bResult = Exists(sLeft);
		}
		else if(pCommand->uTest == TEST_DEFINED)
		{
			char *sValue = Variables::Get(sLeft, this->iErrorLevel);
			bResult = sValue != NULL;
			free(sValue);
		}
		else if(pCommand->uTest == TEST_ERRORLEVEL)
		{
			bResult = this->iErrorLevel >= atoi(sLeft);
		}
		else if(pCommand->uTest != TEST_SAME && IsNumber(sLeft) && IsNumber(sRight))
		{
			const int iLeft = atoi(sLeft);
			const int iRight = atoi(sRight);
			bResult = Compare(pCommand->uTest, (iLeft > iRight) - (iLeft < iRight));
		}
		else{
			bResult = Compare(pCommand->uTest, pCommand->bIgnoreCase ? strcmpi(sLeft, sRight) : strcmp(sLeft, sRight));
		}
	}
	free(sLeft);
	free(sRight);
	return bResult != pCommand->bNot;
}

uint CommandShell::RunIf(Command *pCommand)
{
	Command *pNext = this->Test(pCommand) ? pCommand->pFirst : pCommand->pSecond;
	this->iResult = 0;
	return pNext ? this->RunCommand(pNext) : FLOW_NEXT;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint CommandShell::RunWithValue(Command *pCommand, char cVariable, const char *sValue)
{
	char **psValue = &this->Loops.sValues[(byte)cVariable & 0x7F];
	char *sOuter = *psValue;
	*psValue = DuplicateText(sValue);
	const uint uFlow = this->RunCommand(pCommand->pFirst);
	free(*psValue);
	*psValue = sOuter;
	return uFlow;
}

uint CommandShell::RunFor(Command *pCommand)
{
	char *sSet = Variables::ExpandLoops(pCommand->sSet ? pCommand->sSet : "", &this->Loops);
	if(!sSet)
	{
		return FLOW_NEXT;
	}
	this->iResult = 0;
	const uint uFlow = (pCommand->uKind == FOR_LINES) ? this->RunForLines(pCommand, sSet) : (pCommand->uKind == FOR_NUMBERS) ? this->RunForNumbers(pCommand, sSet)
		: this->RunForItems(pCommand, sSet);
	free(sSet);
	return uFlow;
}

//The next item of a set, for free(). NULL after the last.
static char *TakeItem(const char **psSet)
{
	const char *sPos = *psSet;
	while(*sPos && IndexOf(" \t,;=", *sPos) >= 0)
	{
		sPos++;
	}
	TextBuffer Item;
	bool bQuotes = false;
	while(*sPos && (bQuotes || IndexOf(" \t,;=", *sPos) < 0))
	{
		bQuotes = (*sPos == '"') ? !bQuotes : bQuotes;
		Item.Add(*sPos++);
	}
	*psSet = sPos;
	return Item.Take();
}

uint CommandShell::RunForItems(Command *pCommand, const char *sSet)
{
	uint uFlow = FLOW_NEXT;
	while(uFlow == FLOW_NEXT)
	{
		char *sItem = TakeItem(&sSet);
		if(!sItem)
		{
			break;
		}
		if(!FileSystem::HasPattern(sItem))
		{
			uFlow = this->RunWithValue(pCommand, pCommand->cVariable, sItem);
			free(sItem);
			continue;
		}

		//The files, or with /D the directories, with the path as it was written.
		char sPath[APPLICATION_MAX_PATH];
		uint uCount = 0;
		Variables::Unquote(sItem);
		SYSFILEINFO *pItems = FullPath(sItem, sPath) ? FileSystem::ListMatches(sPath, &uCount) : NULL;
		uint uStart = strlen(sItem);
		while(uStart && sItem[uStart - 1] != '\\' && sItem[uStart - 1] != '/' && sItem[uStart - 1] != ':')
		{
			uStart--;
		}
		sItem[uStart] = '\0';
		for(uint uItem = 0; uItem < uCount && uFlow == FLOW_NEXT; uItem++)
		{
			const bool bDirectory = (pItems[uItem].uAttributes & FILEATTRIB_DIRECTORY) != 0;
			if(bDirectory == (pCommand->uKind == FOR_DIRECTORIES) && strcmp(pItems[uItem].sName, ".") != 0 && strcmp(pItems[uItem].sName, "..") != 0)
			{
				snprintf(sPath, sizeof(sPath), "%s%s", sItem, pItems[uItem].sName);
				uFlow = this->RunWithValue(pCommand, pCommand->cVariable, sPath);
			}
		}
		free(pItems);
		free(sItem);
	}
	return uFlow;
}

uint CommandShell::RunForNumbers(Command *pCommand, const char *sSet)
{
	int iNumbers[3] = { 0, 0, 0 };	//start, step, end
	for(uint uNumber = 0; uNumber < 3; uNumber++)
	{
		char *sItem = TakeItem(&sSet);
		iNumbers[uNumber] = sItem ? atoi(sItem) : 0;
		free(sItem);
	}
	uint uFlow = FLOW_NEXT;
	for(int iNumber = iNumbers[0]; uFlow == FLOW_NEXT && ((iNumbers[1] >= 0) ? iNumber <= iNumbers[2] : iNumber >= iNumbers[2]); iNumber += iNumbers[1])
	{
		char sNumber[16];
		snprintf(sNumber, sizeof(sNumber), "%d", iNumber);
		uFlow = this->RunWithValue(pCommand, pCommand->cVariable, sNumber);
		if(Keyboard::KillCommand()) //With a step of 0 it never ends.
		{
			return FLOW_STOP;
		}
	}
	return uFlow;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//"tokens=1,3-4*"
static void ReadWordNumbers(const char *sText, LINEOPTIONS *pOptions)
{
	memset(pOptions->bWords, 0, sizeof(pOptions->bWords));
	while(*sText && *sText != ' ')
	{
		if(*sText == '*')
		{
			pOptions->bRest = true;
			sText++;
			continue;
		}
		if(*sText < '0' || *sText > '9')
		{
			sText++;
			continue;
		}
		uint uRange[2];
		for(uint uEnd = 0; uEnd < 2; uEnd++)
		{
			uRange[uEnd] = uEnd ? uRange[0] : 0;
			if(uEnd && *sText != '-')
			{
				break;
			}
			sText += uEnd ? 1 : 0;
			uRange[uEnd] = 0;
			while(*sText >= '0' && *sText <= '9')
			{
				uRange[uEnd] = uRange[uEnd] * 10 + (*sText++ - '0');
			}
		}
		for(uint uWord = uRange[0]; uWord <= uRange[1] && uWord < sizeof(pOptions->bWords); uWord++)
		{
			pOptions->bWords[uWord] = true;
		}
	}
}

static void ReadLineOptions(const char *sText, LINEOPTIONS *pOptions)
{
	memset(pOptions, 0, sizeof(LINEOPTIONS));
	pOptions->cComment = ';';
	pOptions->bWords[1] = true;
	strcpy(pOptions->sSeparators, " \t");
	while(sText && *sText)
	{
		if(*sText == ' ')
		{
			sText++;
			continue;
		}
		if(strnicmp(sText, "usebackq", 8) == 0)
		{
			pOptions->bBackQuotes = true;
		}
		else if(strnicmp(sText, "eol=", 4) == 0)
		{
			pOptions->cComment = sText[4];
			sText += sText[4] ? 5 : 4;
			continue;
		}
		else if(strnicmp(sText, "skip=", 5) == 0)
		{
			pOptions->uSkip = (uint)atoi(sText + 5);
		}
		else if(strnicmp(sText, "tokens=", 7) == 0)
		{
			ReadWordNumbers(sText + 7, pOptions);
		}
		else if(strnicmp(sText, "delims=", 7) == 0)
		{
			//To the next space. When it is the last option, a space at the end is one of them.
			uint uCount = 0;
			for(sText += 7; *sText && (*sText != ' ' || !sText[1]); sText++)
			{
				if(uCount + 1 < sizeof(pOptions->sSeparators))
				{
					pOptions->sSeparators[uCount++] = *sText;
				}
			}
			pOptions->sSeparators[uCount] = '\0';
			continue;
		}
		while(*sText && *sText != ' ')
		{
			sText++;
		}
	}
}

//All text of a file or of a command, for free(). NULL if there is none.
char *CommandShell::ReadForSet(const char *sName, bool bCommand)
{
	TextBuffer Text;
	char Part[4096];
	uint uGot;
	if(bCommand)
	{
		PipedProcess Process;
		TextBuffer Arguments;
		Arguments.Add(ONE_COMMAND);
		Arguments.Add(sName);
		if(Process.Start(GetApplicationPath(), Arguments.Text()) != PROCESS_EXITED)
		{
			return NULL;
		}
		while((uGot = Process.Read(Part, sizeof(Part))) != 0 && uGot != PIPE_TIMEOUT && uGot != PIPE_ERROR)
		{
			Text.Add(Part, uGot);
		}
		(void)Process.Close(&this->iErrorLevel);
		return Text.Take();
	}

	char sPath[APPLICATION_MAX_PATH];
	File Input;
	if(!FullPath(sName, sPath) || !Input.Open(sPath, FILE_READ))
	{
		StartLine();
		printf("%s: %s", FileSystem::LastErrorText(), sName);
		this->iResult = this->iErrorLevel = 1;
		return NULL;
	}
	while((uGot = Input.Read(Part, sizeof(Part))) != 0 && uGot != FILE_ERROR)
	{
		Text.Add(Part, uGot);
	}
	return Text.Take();
}

//Runs the command for each line. The words of the line are the variable of the loop, and the letters after it.
uint CommandShell::RunForText(Command *pCommand, char *sText, LINEOPTIONS *pOptions)
{
	uint uFlow = FLOW_NEXT;
	uint uLine = 0;
	while(sText && *sText && uFlow == FLOW_NEXT)
	{
		char *sLine = sText;
		while(*sText && *sText != '\n')
		{
			sText++;
		}
		const bool bMore = *sText != '\0';
		*sText = '\0';
		sText += bMore ? 1 : 0;
		const uint uLength = strlen(sLine);
		if(uLength && sLine[uLength - 1] == '\r')
		{
			sLine[uLength - 1] = '\0';
		}
		if(uLine++ < pOptions->uSkip || !sLine[0] || sLine[0] == pOptions->cComment)
		{
			continue;
		}

		//The words that were asked for. All letters get a value, so that one without a word is empty.
		char *sValues[sizeof(pOptions->bWords) + 1];
		uint uValues = 0;
		uint uLast = 0;
		for(uint uWord = 1; uWord < sizeof(pOptions->bWords); uWord++)
		{
			uLast = pOptions->bWords[uWord] ? uWord : uLast;
		}
		char *sPos = sLine;
		bool bAny = false;
		for(uint uWord = 1; uWord <= uLast + 1; uWord++)
		{
			while(*sPos && IndexOf(pOptions->sSeparators, *sPos) >= 0)
			{
				sPos++;
			}
			if(uWord > uLast)
			{
				if(pOptions->bRest)
				{
					sValues[uValues++] = DuplicateText(sPos);
				}
				break;
			}
			if(pOptions->bWords[uWord] && !uValues)
			{
				bAny = *sPos != '\0'; //A line without the first of them is left out.
			}
			char *sWord = sPos;
			while(*sPos && IndexOf(pOptions->sSeparators, *sPos) < 0)
			{
				sPos++;
			}
			const bool bEnd = *sPos == '\0';
			*sPos = '\0';
			if(pOptions->bWords[uWord])
			{
				sValues[uValues++] = DuplicateText(sWord);
			}
			sPos += bEnd ? 0 : 1;
		}
		if(!uLast) //"tokens=*"
		{
			bAny = *sPos != '\0';
		}

		char *sOuter[sizeof(sValues) / sizeof(sValues[0])];
		for(uint uValue = 0; uValue < uValues; uValue++)
		{
			char **psValue = &this->Loops.sValues[(byte)(pCommand->cVariable + uValue) & 0x7F];
			sOuter[uValue] = *psValue;
			*psValue = sValues[uValue];
		}
		if(bAny)
		{
			uFlow = this->RunCommand(pCommand->pFirst);
		}
		for(uint uValue = uValues; uValue-- > 0; )
		{
			char **psValue = &this->Loops.sValues[(byte)(pCommand->cVariable + uValue) & 0x7F];
			free(*psValue);
			*psValue = sOuter[uValue];
		}
	}
	return uFlow;
}

uint CommandShell::RunForLines(Command *pCommand, const char *sSet)
{
	LINEOPTIONS Options;
	ReadLineOptions(pCommand->sOptions, &Options);

	//One text or command between quotes, or the names of files.
	char *sAll = DuplicateText(sSet);
	if(!sAll)
	{
		return FLOW_NEXT;
	}
	const uint uLength = (uint)Trim(sAll);
	const char cQuote = (uLength > 1 && sAll[0] == sAll[uLength - 1]) ? sAll[0] : '\0';
	const bool bCommand = cQuote == (Options.bBackQuotes ? '`' : '\'');
	const bool bText = cQuote == (Options.bBackQuotes ? '\'' : '"');
	uint uFlow = FLOW_NEXT;
	if(bCommand || bText)
	{
		sAll[uLength - 1] = '\0';
		char *sText = bCommand ? this->ReadForSet(sAll + 1, true) : DuplicateText(sAll + 1);
		uFlow = this->RunForText(pCommand, sText, &Options);
		free(sText);
		free(sAll);
		return uFlow;
	}
	const char *sPos = sAll;
	while(uFlow == FLOW_NEXT)
	{
		char *sName = TakeItem(&sPos);
		if(!sName)
		{
			break;
		}
		Variables::Unquote(sName);
		char *sText = this->ReadForSet(sName, false);
		uFlow = this->RunForText(pCommand, sText, &Options);
		free(sText);
		free(sName);
	}
	free(sAll);
	return uFlow;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool CommandShell::FindBatchFile(const char *sCommand, char *sPath, const char **psArguments)
{
	char sName[APPLICATION_MAX_PATH];
	if(!NextArgument(&sCommand, sName, sizeof(sName)) || !::FindBatchFile(sName, sPath))
	{
		return false;
	}
	while(*sCommand == ' ' || *sCommand == '\t')
	{
		sCommand++;
	}
	if(psArguments)
	{
		*psArguments = sCommand;
	}
	return true;
}

//Ends all batch files.
uint CommandShell::FailBatch(const char *sText, const char *sName)
{
	StartLine();
	if(this->pBatch)
	{
		printf("%s, line %u: ", this->pBatch->Path(), this->pBatch->LineOf(this->pBatch->sPos));
	}
	printf("%s", sText);
	Console::PutS(sName);
	printf("\n");
	this->iResult = this->iErrorLevel = 1;
	return FLOW_STOP;
}

//Runs what follows from the sPos of the file.
uint CommandShell::RunLines(BatchFile *pFile)
{
	//The loops of the caller are not those of this file.
	LOOPVALUES Outer = this->Loops;
	memset(&this->Loops, 0, sizeof(this->Loops));
	this->pBatch = pFile;
	CommandParser Parser(pFile->Text());
	Parser.GoTo(pFile->sPos);
	uint uFlow = FLOW_NEXT;
	while(uFlow == FLOW_NEXT && !Parser.AtEnd())
	{
		const char *sStart = Parser.Position();
		pFile->sPos = sStart; //For errors.
		Command *pCommand = Parser.Next();
		if(!pCommand)
		{
			uFlow = this->FailBatch(Parser.Error(), "");
			break;
		}
		if(this->bEcho && *sStart != '@' && pCommand->uType != COMMAND_NOTHING)
		{
			TextBuffer Line;
			Line.Add(sStart, Parser.Position() - sStart);
			char *sLine = Variables::Expand(Line.Text(), pFile, this->iErrorLevel);
			StartLine();
			this->Files.PrintPrompt();
			Console::PutS(sLine ? sLine : "");
			printf("\n");
			free(sLine);
		}
		pFile->sPos = Parser.Position();
		if(this->Expand(pCommand))
		{
			uFlow = this->RunCommand(pCommand);
		}
		delete pCommand;
		if(uFlow == FLOW_GOTO)
		{
			Parser.GoTo(pFile->sPos);
			uFlow = FLOW_NEXT;
		}
		else if(uFlow == FLOW_STOP && this->bStartup && !pFile->pCaller)
		{
			Keyboard::KillCommand(false); //CTRL+C in an application does not keep the desktop from starting.
			uFlow = FLOW_NEXT;
		}
	}
	this->pBatch = pFile->pCaller;
	this->Loops = Outer;
	return (uFlow == FLOW_RETURN) ? FLOW_NEXT : uFlow;
}

uint CommandShell::RunBatchFile(const char *sPath, const char *sName, const char *sArguments)
{
	if(this->pBatch && this->pBatch->uCalls >= BATCH_MAX_CALLS)
	{
		return this->FailBatch("Too many batch files call each other: ", sPath);
	}
	const bool bOuterEcho = this->bEcho;
	this->bEcho = this->pBatch ? this->bEcho : true;
	BatchFile *pFile = new BatchFile(this->pBatch);
	uint uFlow = FLOW_NEXT;
	if(pFile->Load(sPath, sName, sArguments))
	{
		if(!this->bRaw)
		{
			StartLine();
		}
		uFlow = this->RunLines(pFile);
		this->iResult = this->iErrorLevel;
	}
	else{
		StartLine();
		printf("%s: %s", FileSystem::LastErrorText(), sPath);
		this->iResult = this->iErrorLevel = 1;
	}
	delete pFile;
	this->Files.RefreshDirectory(); //It can have had a setlocal.
	this->bEcho = this->pBatch ? this->bEcho : bOuterEcho;
	return uFlow;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint CommandShell::GotoCommand(const char *sLabel)
{
	if(!this->pBatch)
	{
		StartLine();
		printf("Goto is for batch files.");
		this->iResult = 1;
		return FLOW_NEXT;
	}
	const char *sPos = this->pBatch->FindLabel(sLabel);
	if(!sPos)
	{
		return this->FailBatch("There is no label ", sLabel);
	}
	this->pBatch->sPos = sPos;
	return FLOW_GOTO;
}

//Call :label, or another batch file that comes back here. Anything else just runs. The variables are replaced once more: "call echo %%NAME%%".
uint CommandShell::CallCommand(const char *sArguments)
{
	char *sText = Variables::Expand(sArguments, this->pBatch, this->iErrorLevel);
	if(!sText || Trim(sText) == 0)
	{
		free(sText);
		return FLOW_NEXT;
	}
	uint uFlow = FLOW_NEXT;
	char sPath[APPLICATION_MAX_PATH];
	const char *sRest;
	if(sText[0] == ':')
	{
		char sLabel[APPLICATION_MAX_PATH];
		const char *sPos = sText;
		(void)NextArgument(&sPos, sLabel, sizeof(sLabel));
		const char *sLine = this->pBatch ? this->pBatch->FindLabel(sLabel) : NULL;
		if(!sLine)
		{
			uFlow = this->FailBatch("There is no label ", sLabel);
		}
		else if(this->pBatch->uCalls >= BATCH_MAX_CALLS)
		{
			uFlow = this->FailBatch("Too many labels call each other: ", sLabel);
		}
		else{
			BatchFile *pFile = new BatchFile(this->pBatch);
			while(*sPos == ' ' || *sPos == '\t')
			{
				sPos++;
			}
			pFile->CallLabel(sLabel, sPos);
			pFile->sPos = sLine;
			uFlow = this->RunLines(pFile);
			this->iResult = this->iErrorLevel;
			delete pFile;
			this->Files.RefreshDirectory();
		}
	}
	else if(!IsShellCommand(sText) && !this->Files.FindInCommand(sText, sPath, &sRest) && FindBatchFile(sText, sPath, &sRest))
	{
		char sName[APPLICATION_MAX_PATH];
		const char *sPos = sText;
		(void)NextArgument(&sPos, sName, sizeof(sName));
		uFlow = this->RunBatchFile(sPath, sName, sRest);
	}
	else{
		uFlow = this->ExecuteCommand(sText);
	}
	free(sText);
	return uFlow;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
