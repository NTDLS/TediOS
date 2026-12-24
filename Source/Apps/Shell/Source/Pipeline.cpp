////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PIPELINE_CPP_
#define _PIPELINE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See Pipeline.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/Application/API.h"

#include "Pipeline.h"
#include "CommandShell.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PART_SIZE		4096
#define POLL_TIME		250		//Milliseconds. How long CTRL+C can take, at most.

//What a thread carries, from a process or a file.
typedef struct _tag_Carrier {
	STAGE *pFrom;				//NULL for the file.
	File *pFile;
	ProcessInput *pTo;
	uint uThreadId;
} CARRIER;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Pipeline::Pipeline(FileCommands *pFiles)
{
	this->pFiles = pFiles;
	this->uStages = 0;
	this->sInput[0] = '\0';
	this->sOutput[0] = '\0';
	this->bAppend = false;
	this->bDiscard = false;
	for(uint uStage = 0; uStage < PIPELINE_STAGES; uStage++)
	{
		this->Stages[uStage].sCommand = NULL;
	}
}

Pipeline::~Pipeline(void)
{
	for(uint uStage = 0; uStage < PIPELINE_STAGES; uStage++)
	{
		free(this->Stages[uStage].sCommand);
	}
}

static bool FailMemory(void)
{
	printf("\nThere is not enough memory for the command.");
	return false;
}

bool Pipeline::IsNeeded(const char *sLine)
{
	bool bQuotes = false;
	for(; *sLine; sLine++)
	{
		bQuotes = (*sLine == '"') ? !bQuotes : bQuotes;
		if(!bQuotes && (*sLine == '|' || *sLine == '<' || *sLine == '>'))
		{
			return true;
		}
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Replaces the variables in the command, and finds what runs it. Does nothing yet, so that an error in one stage stops all of them.
bool Pipeline::AddStage(const char *sText)
{
	if(this->uStages == PIPELINE_STAGES)
	{
		printf("\nAt most %u commands can be connected.", PIPELINE_STAGES);
		return false;
	}
	STAGE *pStage = &this->Stages[this->uStages];
	pStage->sCommand = CommandShell::ExpandVariables(sText);
	if(!pStage->sCommand)
	{
		return FailMemory();
	}
	if(Trim(pStage->sCommand) == 0)
	{
		printf("\nThere is no command %s.", this->uStages ? "after the |" : "for that");
		return false;
	}
	this->uStages++;
	return this->Prepare(pStage);
}

bool Pipeline::Prepare(STAGE *pStage)
{
	pStage->uResult = PROCESS_EXITED;
	pStage->iExitCode = 0;
	pStage->bShell = CommandShell::IsShellCommand(pStage->sCommand);
	if(pStage->bShell)
	{
		const uint uSize = strlen(RAW_COMMAND) + strlen(pStage->sCommand) + 1;
		char *sRaw = (char *)malloc(uSize);
		if(!sRaw)
		{
			return FailMemory();
		}
		snprintf(sRaw, uSize, "%s%s", RAW_COMMAND, pStage->sCommand);
		free(pStage->sCommand);
		pStage->sCommand = sRaw;
		pStage->sArguments = sRaw;
		strcpy(pStage->sPath, GetApplicationPath());
		return true;
	}
	if(!this->pFiles->FindInCommand(pStage->sCommand, pStage->sPath, &pStage->sArguments))
	{
		printf(" - [%s] is an unknown command.", pStage->sCommand);
		return false;
	}
	return true;
}

//The name after "<" or ">", which can be between quotes.
bool Pipeline::ReadFileName(const char **ppPos, char *sOut)
{
	const char *sPos = *ppPos;
	char *sWord = (char *)malloc(strlen(sPos) + 1);
	if(!sWord)
	{
		return FailMemory();
	}
	bool bQuotes = false;
	uint uLength = 0;
	while(*sPos == ' ' || *sPos == '\t')
	{
		sPos++;
	}
	while(*sPos && (bQuotes || !(*sPos == ' ' || *sPos == '\t' || *sPos == '|' || *sPos == '<' || *sPos == '>')))
	{
		if(*sPos == '"')
		{
			bQuotes = !bQuotes;
		}
		else{
			sWord[uLength++] = *sPos;
		}
		sPos++;
	}
	sWord[uLength] = '\0';
	*ppPos = sPos;
	char *sName = CommandShell::ExpandVariables(sWord);
	free(sWord);
	if(!sName)
	{
		return FailMemory();
	}
	const bool bName = sName[0] != '\0';
	const bool bGood = bName && FullPath(sName, sOut);
	free(sName);
	if(!bGood)
	{
		printf(bName ? "\nThe path is too long." : "\nThe name of a file is missing.");
	}
	return bGood;
}

//Splits the line before the variables are replaced, so that their values can not add a "|" or a ">".
bool Pipeline::Parse(const char *sLine)
{
	char *sText = (char *)malloc(strlen(sLine) + 1);
	if(!sText)
	{
		return FailMemory();
	}
	const bool bGood = this->ParseText(sLine, sText);
	free(sText);
	return bGood;
}

//sText has room for the whole line, one stage after the other is put together in it.
bool Pipeline::ParseText(const char *sLine, char *sText)
{
	uint uLength = 0;
	bool bQuotes = false;
	for(;;)
	{
		const char cChar = *sLine;
		if(!cChar || (cChar == '|' && !bQuotes))
		{
			sText[uLength] = '\0';
			if(!this->AddStage(sText))
			{
				return false;
			}
			if(!cChar)
			{
				return true;
			}
			if(this->sOutput[0] || this->bDiscard)
			{
				printf("\nOnly the last command can have a >.");
				return false;
			}
			uLength = 0;
			sLine++;
		}
		else if(cChar == '<' && !bQuotes)
		{
			sLine++;
			if(this->uStages || this->sInput[0])
			{
				printf("\nOnly the first command can have a <, and only one.");
				return false;
			}
			if(!this->ReadFileName(&sLine, this->sInput))
			{
				return false;
			}
		}
		else if(cChar == '>' && !bQuotes)
		{
			sLine++;
			if(this->sOutput[0] || this->bDiscard)
			{
				printf("\nThe text can only go to one file.");
				return false;
			}
			this->bAppend = *sLine == '>';
			sLine += this->bAppend ? 1 : 0;
			if(!this->ReadFileName(&sLine, this->sOutput))
			{
				return false;
			}
			if(strcmpi(this->sOutput + LastIndexOf(this->sOutput, '\\') + 1, NO_FILE) == 0)
			{
				this->bDiscard = true;
				this->sOutput[0] = '\0';
			}
		}
		else{
			bQuotes = (cChar == '"') ? !bQuotes : bQuotes;
			sText[uLength++] = cChar;
			sLine++;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Can the file be written? It keeps what is in it until there is something new, see SaveOutput().
bool Pipeline::CheckOutput(void)
{
	File Output;
	if(!this->sOutput[0] || strcmpi(this->sInput, this->sOutput) == 0)
	{
		return true;
	}
	if(!Output.Open(this->sOutput, FILE_WRITE | FILE_CREATE))
	{
		printf("\n%s: %s", FileSystem::LastErrorText(), this->sOutput);
		return false;
	}
	return true;
}

/*
	The next text of a stage. 0 at the end, or when CTRL+C came or the process is gone.
	A command of the shell begins with the end of the line that it was typed on, or with a space, and leaves the end of its last line to the
		prompt. In a file or for another application, neither belongs there.
*/
static uint ReadStage(STAGE *pStage, char *pOut, char *pLast)
{
	for(;;)
	{
		const uint uGot = pStage->Process.Read(pOut, PART_SIZE, POLL_TIME);
		if(uGot == PIPE_TIMEOUT)
		{
			if(!Keyboard::KillCommand())
			{
				continue;
			}
			return 0;
		}
		if(uGot == 0 && pStage->bShell && *pLast && *pLast != '\n')
		{
			*pLast = pOut[0] = '\n';
			return 1;
		}
		if(uGot == 0 || uGot == PIPE_ERROR)
		{
			return 0;
		}
		if(pStage->bShell && !*pLast && (pOut[0] == '\n' || pOut[0] == ' '))
		{
			*pLast = '\n';
			memmove(pOut, pOut + 1, uGot - 1);
			if(uGot == 1)
			{
				continue;
			}
			*pLast = pOut[uGot - 2];
			return uGot - 1;
		}
		*pLast = pOut[uGot - 1];
		return uGot;
	}
}

//The thread between two stages. When the next stage has ended, the one before it is ended too: nobody reads its text any more.
static int Carry(void *pArgument)
{
	CARRIER *pCarrier = (CARRIER *)pArgument;
	char Part[PART_SIZE];
	char cLast = '\0';
	uint uGot;
	while((uGot = pCarrier->pFrom ? ReadStage(pCarrier->pFrom, Part, &cLast) : pCarrier->pFile->Read(Part, sizeof(Part))) != 0)
	{
		if(uGot == FILE_ERROR || !pCarrier->pTo->Write(Part, uGot))
		{
			break;
		}
	}
	if(!pCarrier->pFrom)
	{
		pCarrier->pFile->Close(); //Before the end gets there: "sort < a.txt > a.txt" writes the file after that.
	}
	pCarrier->pTo->End();
	if(pCarrier->pFrom)
	{
		pCarrier->pFrom->uResult = pCarrier->pFrom->Process.Close(&pCarrier->pFrom->iExitCode);
	}
	return 0;
}

//Writes the text of the last stage. The file is only opened when there is some: then "sort a.txt > a.txt" has read it.
void Pipeline::SaveOutput(STAGE *pStage)
{
	const uint uMode = FILE_WRITE | FILE_CREATE | (this->bAppend ? FILE_APPEND : FILE_TRUNCATE);
	char Part[PART_SIZE];
	char cLast = '\0';
	File Output;
	uint uGot;
	bool bGood = true;
	while(bGood && (uGot = ReadStage(pStage, Part, &cLast)) != 0)
	{
		bGood = this->bDiscard || ((Output.IsOpen() || Output.Open(this->sOutput, uMode)) && Output.Write(Part, uGot) == uGot);
	}
	if(bGood && !this->bDiscard && !Output.IsOpen())
	{
		bGood = Output.Open(this->sOutput, uMode); //There was no text, and that is what it contains now.
	}
	if(!bGood)
	{
		printf("\n%s: %s", FileSystem::LastErrorText(), this->sOutput);
	}
	pStage->uResult = pStage->Process.Close(&pStage->iExitCode);
	if(!bGood)
	{
		pStage->uResult = PROCESS_KILLED;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int Pipeline::RunStages(void)
{
	const bool bSave = this->sOutput[0] || this->bDiscard;
	STAGE *pLast = &this->Stages[this->uStages - 1];
	CARRIER Carriers[PIPELINE_STAGES];
	uint uCarriers = 0;
	bool bGood = true;

	for(uint uStage = 0; uStage < this->uStages && bGood; uStage++)
	{
		STAGE *pStage = &this->Stages[uStage];
		if(uStage || this->sInput[0])
		{
			bGood = pStage->Input.Create();
			CARRIER *pCarrier = &Carriers[uCarriers++];
			pCarrier->pFrom = uStage ? &this->Stages[uStage - 1] : NULL;
			pCarrier->pFile = &this->InputFile;
			pCarrier->pTo = &pStage->Input;
			pCarrier->uThreadId = 0;
			if(!bGood)
			{
				pStage->uResult = PROCESS_NO_MEMORY;
				break;
			}
		}
		if(pStage != pLast || bSave)
		{
			pStage->uResult = pStage->Process.StartWithInput(pStage->sPath, pStage->sArguments, (uStage || this->sInput[0]) ? pStage->Input.Id() : INPUT_OWN);
			bGood = pStage->uResult == PROCESS_EXITED;
		}
	}
	for(uint uCarrier = 0; uCarrier < uCarriers && bGood; uCarrier++)
	{
		bGood = CreateThread(Carry, &Carriers[uCarrier], &Carriers[uCarrier].uThreadId);
		if(!bGood)
		{
			pLast->uResult = PROCESS_NO_MEMORY;
		}
	}

	if(bGood && bSave)
	{
		this->SaveOutput(pLast);
	}
	else if(bGood)
	{
		pLast->uResult = RunApplication(pLast->sPath, pLast->sArguments, &pLast->iExitCode, pLast->Input.Id() ? pLast->Input.Id() : INPUT_OWN);
	}

	//If the last one did not start, nobody has its input. Otherwise the stages before it can still have something to do.
	if(!bGood || (pLast->uResult != PROCESS_EXITED && pLast->uResult != PROCESS_CRASHED && pLast->uResult != PROCESS_KILLED))
	{
		for(uint uStage = 0; uStage < this->uStages; uStage++)
		{
			(void)this->Stages[uStage].Process.Close();
			this->Stages[uStage].Input.End();
		}
	}
	for(uint uCarrier = 0; uCarrier < uCarriers; uCarrier++)
	{
		int iExitCode;
		while(Carriers[uCarrier].uThreadId && WaitThread(Carriers[uCarrier].uThreadId, POLL_TIME, &iExitCode) == PROCESS_RUNNING);
	}
	this->PrintResults();
	return (pLast->uResult == PROCESS_EXITED) ? pLast->iExitCode : EXIT_FAILED;
}

//What went wrong and is not on the screen: the kernel only displays there why an application crashed if its text goes there.
void Pipeline::PrintResults(void)
{
	const bool bSave = this->sOutput[0] || this->bDiscard;
	for(uint uStage = 0; uStage < this->uStages; uStage++)
	{
		const STAGE *pStage = &this->Stages[uStage];
		const bool bHidden = bSave || uStage + 1 < this->uStages;
		if(bHidden && pStage->uResult == PROCESS_CRASHED)
		{
			printf("\n%s has crashed.", pStage->sPath);
		}
		else if(bSave && uStage + 1 == this->uStages && pStage->bShell && pStage->uResult == PROCESS_EXITED && pStage->iExitCode)
		{
			printf("\nThat did not work%s%s.", this->sOutput[0] ? ", the reason is in " : "", this->sOutput);
		}
		//When the next stage did not read all of it, or after CTRL+C, it was still running.
		else if(pStage->uResult != PROCESS_RUNNING && pStage->uResult != PROCESS_NOT_FOUND)
		{
			this->pFiles->PrintStartError(pStage->sPath, pStage->uResult);
		}
	}
}

int Pipeline::Run(const char *sLine)
{
	if(!this->Parse(sLine))
	{
		return EXIT_UNKNOWN;
	}
	if(this->sInput[0] && !this->InputFile.Open(this->sInput, FILE_READ))
	{
		printf("\n%s: %s", FileSystem::LastErrorText(), this->sInput);
		return EXIT_FAILED;
	}
	if(!this->CheckOutput())
	{
		return EXIT_FAILED;
	}
	Keyboard::KillCommand(false);
	return this->RunStages();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
