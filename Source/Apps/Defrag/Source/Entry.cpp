////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DEFRAG_ENTRY_CPP_
#define _DEFRAG_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Puts the pieces of files on a disk together: "Defrag [-t] [-a] [-u] [drive]". Without a drive, that of the current directory.
        -t only prints the result, for batch files. -a only prints how the disk is. -u only puts files together, without moving the
        free space to the end.
    Other applications can go on using the disk, but files only move while none on it are open.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/Application/API.h"

#include "DefragRun.h"
#include "DefragScreen.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Exit codes.
#define RESULT_GOOD		0
#define RESULT_STOPPED	1	//By the user.
#define RESULT_FAILED	2

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void ShowUsage(void)
{
	printf("\nPuts the pieces of files on a disk together, and the free space at its end.\n\n");
	printf("Defrag [-t] [-a] [-u] [drive]\n\n");
	printf("  -t  Only prints the result.\n");
	printf("  -a  Only prints how fragmented the disk is, and changes nothing.\n");
	printf("  -u  Only puts files together. Quicker, but the free space stays in pieces.\n\n");
	printf("Like: defrag D:\n");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Prints what happens. Only CTRL+C stops it.
class PrintGuide : public DefragGuide {
public:
	PrintGuide(void)
	{
		this->bToldWaiting = false;
	}

	bool OnChecking(bool bWaiting)
	{
		if(bWaiting && !this->bToldWaiting)
		{
			printf("Another application is writing to the disk. Defrag goes on when it is done.\n");
			this->bToldWaiting = true;
		}
		return !Keyboard::KillCommand();
	}

	bool OnStep(void)
	{
		return !Keyboard::KillCommand();
	}

	bool OnFilesOpen(void)
	{
		printf("An application has a file on the disk open. Close it first.\n");
		return false;
	}

private:
	bool bToldWaiting;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Returns false if there is nothing to do.
static bool PrintAnalysis(DiskChecker *pChecker, Optimizer *pOptimizer, uint uMethod)
{
	ANALYSIS Now;
	pOptimizer->Analyze(&Now);
	printf("Drive %c: %u of %u files and directories in pieces, %u free blocks between them\n", pChecker->Drive(),
		Now.uFragmented, Now.uItems, Now.uGaps);
	return Optimizer::IsNecessary(&Now, uMethod);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Without the screen. Returns RUN_*.
static uint RunPrinted(DiskChecker *pChecker, Optimizer *pOptimizer, uint uMethod, bool bAnalyze)
{
	PrintGuide Guide;
	DefragRun Runner(pChecker, pOptimizer, &Guide);
	printf("\n");
	uint uResult = Runner.Check(uMethod);
	if(uResult == RUN_DONE)
	{
		const bool bNecessary = PrintAnalysis(pChecker, pOptimizer, uMethod);
		if(!bNecessary)
		{
			printf("No optimization is necessary\n");
		}
		else if(!bAnalyze)
		{
			const uint uStart = GetTickCount();
			uResult = Runner.Run(uMethod);
			const uint uTime = GetTickCount() - uStart;
			printf("%u blocks moved in %u.%u seconds\n", pOptimizer->MovedBlocks(), uTime / 1000, uTime / 100 % 10);
			if(uResult == RUN_DONE)
			{
				PrintAnalysis(pChecker, pOptimizer, uMethod);
			}
		}
	}

	switch(uResult)
	{
		case RUN_STOPPED:
			printf("Stopped. All files are complete.\n");
			break;
		case RUN_PROBLEMS:
			printf("There are %u problem(s) on drive %c. Repair them with ScanDisk first.\n", pChecker->ProblemCount(), pChecker->Drive());
			break;
		case RUN_FAILED:
			printf("%s.\n", Runner.ErrorText());
			break;
	}
	return uResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	const char *sArguments = GetArguments();
	char sWord[16];
	char cDrive = GetCurrentDirectory()[0] ? GetCurrentDirectory()[0] : 'C';
	bool bPrint = false;
	bool bAnalyze = false;
	uint uMethod = METHOD_FULL;

	while(NextArgument(&sArguments, sWord, sizeof(sWord)))
	{
		if(strcmpi(sWord, "-t") == 0)
		{
			bPrint = true;
		}
		else if(strcmpi(sWord, "-a") == 0)
		{
			bPrint = true;
			bAnalyze = true;
		}
		else if(strcmpi(sWord, "-u") == 0)
		{
			uMethod = METHOD_UNFRAGMENT;
		}
		else if(isalpha(sWord[0]) && (sWord[1] == '\0' || strcmp(sWord + 1, ":") == 0 || strcmp(sWord + 1, ":\\") == 0))
		{
			cDrive = ToUpper(sWord[0]);
		}
		else{
			ShowUsage();
			return RESULT_FAILED;
		}
	}

	DiskChecker Checker;
	if(!Checker.Start(cDrive))
	{
		printf("\nDrive %c: %s.\n", cDrive, Checker.ErrorText());
		return RESULT_FAILED;
	}

	Optimizer Files;
	uint uResult;
	if(bPrint)
	{
		uResult = RunPrinted(&Checker, &Files, uMethod, bAnalyze);
		Keyboard::KillCommand(false); //Or the shell would see it too.
	}
	else{
		VIDEOSNAPSHOT *pVS = Console::TakeSnapshot();
		DefragScreen Screen(&Checker, &Files);
		uResult = Screen.Run(uMethod);
		Console::RestoreAndDeleteSnapshot(pVS);
		if(uResult == RUN_FAILED)
		{
			printf("\nDrive %c: %s.\n", cDrive, Screen.ErrorText());
		}
	}
	return (uResult == RUN_DONE) ? RESULT_GOOD : (uResult == RUN_STOPPED) ? RESULT_STOPPED : RESULT_FAILED;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
