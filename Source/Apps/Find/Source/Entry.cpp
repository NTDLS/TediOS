////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FIND_ENTRY_CPP_
#define _FIND_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Displays the lines that contain a text, of files or of what another command prints:
        find "some text" *.txt [/I] [/V] [/N] [/C]
        dir | find .txt
    /I ignores capitals, /V displays the lines without the text, /N also their numbers, /C only how many there are.
    The exit code is 0 if there was such a line, and 1 if not.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define OPTION_IGNORE		0x01
#define OPTION_WITHOUT		0x02
#define OPTION_NUMBERS		0x04
#define OPTION_COUNT		0x08

#define MAX_FILES			64		//Names on the command line, each can be a pattern.

static uint guOptions;
static char *gsText = NULL;
static uint guFound;
static bool gbFailed;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Is the text in the line? The line can contain nulls.
static bool Contains(const char *sLine, uint uLength)
{
	const uint uText = strlen(gsText);
	const bool bIgnore = (guOptions & OPTION_IGNORE) != 0;
	for(uint uStart = 0; uStart + uText <= uLength; uStart++)
	{
		uint uSame = 0;
		while(uSame < uText && (bIgnore ? ToLower(sLine[uStart + uSame]) == ToLower(gsText[uSame]) : sLine[uStart + uSame] == gsText[uSame]))
		{
			uSame++;
		}
		if(uSame == uText)
		{
			return true;
		}
	}
	return false;
}

//sPath is NULL for the input. sName goes in front of each line, NULL if there is only one file.
static void Search(const char *sPath, const char *sName)
{
	TextInput Input;
	if(!Input.Open(sPath))
	{
		gbFailed = true;
		printf("%s: %s\n", FileSystem::LastErrorText(), sPath);
		return;
	}
	const char *sLine;
	uint uLength;
	uint uLine = 0;
	uint uCount = 0;
	while((sLine = Input.ReadLine(&uLength)) != NULL)
	{
		uLine++;
		if(Contains(sLine, uLength) == ((guOptions & OPTION_WITHOUT) != 0))
		{
			continue;
		}
		uCount++;
		if(guOptions & OPTION_COUNT)
		{
			continue;
		}
		if(sName)
		{
			Console::PutS(sName);
			Console::PutS(":");
		}
		if(guOptions & OPTION_NUMBERS)
		{
			printf("%u:", uLine);
		}
		Console::PutS(sLine);
		Console::PutS("\n");
	}
	if(Input.Failed())
	{
		gbFailed = true;
		printf("%s: %s\n", sPath ? FileSystem::LastErrorText() : "There is not enough memory", sPath ? sPath : "");
	}
	if(guOptions & OPTION_COUNT)
	{
		printf("%s%s%u\n", sName ? sName : "", sName ? ":" : "", uCount);
	}
	guFound += uCount;
}

//A name or a pattern. bNames: display the names of the files, also if there is one.
static void SearchFiles(const char *sWord, bool bNames)
{
	char sPath[APPLICATION_MAX_PATH];
	if(!FullPath(sWord, sPath))
	{
		gbFailed = true;
		printf("The path is too long.\n");
		return;
	}
	if(!FileSystem::HasPattern(sPath))
	{
		Search(sPath, bNames ? sWord : NULL);
		return;
	}
	uint uCount;
	uint uFiles = 0;
	SYSFILEINFO *pItems = FileSystem::ListMatches(sPath, &uCount);
	const uint uName = LastIndexOf(sPath, '\\') + 1;
	if(!pItems)
	{
		gbFailed = true;
		printf("%s: %s\n", FileSystem::LastErrorText(), sPath);
		return;
	}
	for(uint uItem = 0; uItem < uCount && !Keyboard::KillCommand(); uItem++)
	{
		if(!(pItems[uItem].uAttributes & FILEATTRIB_DIRECTORY) && uName + strlen(pItems[uItem].sName) < sizeof(sPath))
		{
			uFiles++;
			strcpy(sPath + uName, pItems[uItem].sName);
			Search(sPath, pItems[uItem].sName);
		}
	}
	free(pItems);
	if(!uFiles)
	{
		gbFailed = true;
		printf("No file matches %s\n", sWord);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Sets the option of a word like "/I". False if it is not one.
static bool ReadOption(const char *sWord)
{
	static const char sLetters[] = "IVNC";
	const int iLetter = (sWord[0] == '/' && sWord[1] && !sWord[2]) ? IndexOf(sLetters, ToUpper(sWord[1])) : -1;
	if(iLetter >= 0)
	{
		guOptions |= 1u << iLetter;
	}
	return iLetter >= 0;
}

extern "C" int ApplicationMain(void)
{
	char *sFiles[MAX_FILES];
	uint uFiles = 0;
	const char *sArguments = GetArguments();
	if(!IsOutputPiped())
	{
		printf("\n");
	}
	for(;;)
	{
		while(*sArguments == ' ' || *sArguments == '\t')
		{
			sArguments++;
		}
		const bool bQuoted = *sArguments == '"';	//Find "/I" looks for that.
		if(!*sArguments)
		{
			break;
		}
		char *sWord = TakeArgument(&sArguments);
		if(!sWord)
		{
			printf("There is not enough memory.\n");
			return 2;
		}
		if(!bQuoted && ReadOption(sWord))
		{
			free(sWord);
		}
		else if(!gsText)
		{
			gsText = sWord;
		}
		else if(uFiles < MAX_FILES)
		{
			sFiles[uFiles++] = sWord;
		}
		else
		{
			printf("At most %u names of files can be given.\n", MAX_FILES);
			return 2;
		}
	}
	if(!gsText || (!uFiles && !HasPipeInput()))
	{
		printf("Usage: find \"text\" <files> [/I] [/V] [/N] [/C], or: command | find \"text\"\n"
			"/I ignores capitals, /V displays the lines without the text, /N also their numbers,\n/C only how many there are.\n");
		return 2;
	}
	if(!uFiles)
	{
		Search(NULL, NULL);
	}
	for(uint uFile = 0; uFile < uFiles && !Keyboard::KillCommand(); uFile++)
	{
		SearchFiles(sFiles[uFile], uFiles > 1);
	}
	return gbFailed ? 2 : guFound ? 0 : 1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
