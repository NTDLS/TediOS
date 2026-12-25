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
#include "BatchFile.h"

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
	StartLine();
	printf("There is not enough memory for the command.");
	return false;
}

//Finds what runs the command. Does nothing yet, so that an error in one stage stops all of them.
bool Pipeline::AddStage(const char *sText)
{
	STAGE *pStage = &this->Stages[this->uStages];
	pStage->sCommand = DuplicateText(sText);
	if(!pStage->sCommand)
	{
		return FailMemory();
	}
	if(Trim(pStage->sCommand) == 0)
	{
		StartLine();
		printf("There is no command %s.", this->uStages ? "after the |" : "for that");
		return false;
	}
	this->uStages++;
	return this->Prepare(pStage);
}

bool Pipeline::Prepare(STAGE *pStage)
{
	pStage->uResult = PROCESS_EXITED;
	pStage->iExitCode = 0;
	const bool bApplication = !CommandShell::IsShellCommand(pStage->sCommand) && this->pFiles->FindInCommand(pStage->sCommand, pStage->sPath, &pStage->sArguments);
	char sBatch[APPLICATION_MAX_PATH];
	pStage->bShell = !bApplication && (CommandShell::IsShellCommand(pStage->sCommand) || CommandShell::FindBatchFile(pStage->sCommand, sBatch, NULL));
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
	if(!bApplication)
	{
		StartResult(" - ");
		printf("[%s] is an unknown command.", pStage->sCommand);
		return false;
	}
	return true;
}

//The name after "<" or ">". Nothing if there is none.
bool Pipeline::SetFileName(const char *sName, char *sOut)
{
	sOut[0] = '\0';
	if(!sName)
	{
		return true;
	}
	char *sPlain = DuplicateText(sName);
	if(!sPlain)
	{
		return FailMemory();
	}
	Variables::Unquote(sPlain);
	const bool bName = sPlain[0] != '\0';
	const bool bGood = bName && FullPath(sPlain, sOut);
	free(sPlain);
	if(!bGood)
	{
		StartLine();
		printf(bName ? "The path is too long." : "The name of a file is missing.");
	}
	return bGood;
}

bool Pipeline::Set(char *const *psTexts, uint uTexts, const char *sInputName, const char *sOutputName, bool bAppend)
{
	if(!this->SetFileName(sInputName, this->sInput) || !this->SetFileName(sOutputName, this->sOutput))
	{
		return false;
	}
	this->bAppend = bAppend;
	if(strcmpi(this->sOutput + LastIndexOf(this->sOutput, '\\') + 1, NO_FILE) == 0)
	{
		this->bDiscard = true;
		this->sOutput[0] = '\0';
	}
	for(uint uText = 0; uText < uTexts; uText++)
	{
		if(!this->AddStage(psTexts[uText]))
		{
			return false;
		}
	}
	return true;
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
		StartLine();
		printf("%s: %s", FileSystem::LastErrorText(), this->sOutput);
		return false;
	}
	return true;
}

//The next text of a stage. 0 at the end, or when CTRL+C came or the process is gone.
static uint ReadStage(STAGE *pStage, char *pOut)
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
		return (uGot == PIPE_ERROR) ? 0 : uGot;
	}
}

//The thread between two stages. When the next stage has ended, the one before it is ended too: nobody reads its text any more.
static int Carry(void *pArgument)
{
	CARRIER *pCarrier = (CARRIER *)pArgument;
	char Part[PART_SIZE];
	uint uGot;
	while((uGot = pCarrier->pFrom ? ReadStage(pCarrier->pFrom, Part) : pCarrier->pFile->Read(Part, sizeof(Part))) != 0)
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
	File Output;
	uint uGot;
	bool bGood = true;
	while(bGood && (uGot = ReadStage(pStage, Part)) != 0)
	{
		bGood = this->bDiscard || ((Output.IsOpen() || Output.Open(this->sOutput, uMode)) && Output.Write(Part, uGot) == uGot);
	}
	if(bGood && !this->bDiscard && !Output.IsOpen())
	{
		bGood = Output.Open(this->sOutput, uMode); //There was no text, and that is what it contains now.
	}
	if(!bGood)
	{
		StartLine();
		printf("%s: %s", FileSystem::LastErrorText(), this->sOutput);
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
			this->Stages[uStage].Input.Close();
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
			StartLine();
			printf("%s has crashed.", pStage->sPath);
		}
		else if(this->sOutput[0] && uStage + 1 == this->uStages && pStage->bShell && pStage->uResult == PROCESS_EXITED && pStage->iExitCode)
		{
			StartLine();
			printf("That did not work, the reason is in %s.", this->sOutput);
		}
		//When the next stage did not read all of it, or after CTRL+C, it was still running.
		else if(pStage->uResult != PROCESS_RUNNING && pStage->uResult != PROCESS_NOT_FOUND)
		{
			this->pFiles->PrintStartError(pStage->sPath, pStage->uResult);
		}
	}
}

int Pipeline::Run(char *const *psTexts, uint uTexts, const char *sInputName, const char *sOutputName, bool bAppend)
{
	if(!this->Set(psTexts, uTexts, sInputName, sOutputName, bAppend))
	{
		return EXIT_UNKNOWN;
	}
	if(this->sInput[0] && !this->InputFile.Open(this->sInput, FILE_READ))
	{
		StartLine();
		printf("%s: %s", FileSystem::LastErrorText(), this->sInput);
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
