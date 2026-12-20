////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SCANDISK_ENTRY_CPP_
#define _SCANDISK_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Checks and repairs the file system of a disk: "ScanDisk [-t] [-f] [-s] [drive]". Without a drive, that of the current directory.
        -t only prints the result, for batch files and for applications that read it. The other two are for that: -f repairs everything
        that can be repaired, and -s also reads every block.
    Other applications can go on using the disk, but it is only repaired while none of its files are open.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/Application/API.h"

#include "../../../Common/DiskTools/DiskChecker.h"
#include "RepairRun.h"
#include "ScanScreen.h"
#include "SurfaceScan.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Exit codes.
#define RESULT_GOOD		0	//No problems, or all of them were repaired.
#define RESULT_PROBLEMS	1
#define RESULT_FAILED	2	//Not checked.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void ShowUsage(void)
{
	printf("\nChecks a disk for problems, and repairs them.\n\n");
	printf("ScanDisk [-t] [-f] [-s] [drive]\n\n");
	printf("  -t  Only prints the result.\n");
	printf("  -f  With -t: repairs everything. Lost blocks become files in \\Found.\n");
	printf("  -s  With -t: also reads every block of the disk, to find bad ones.\n\n");
	printf("Like: scandisk D:\n");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Repairs everything without asking, and prints it.
class PrintGuide : public RepairGuide {
public:
	PrintGuide(DiskChecker *pChecker)
	{
		this->pChecker = pChecker;
	}

	uint Ask(uint uProblem)
	{
		if(Keyboard::KillCommand())
		{
			return ANSWER_STOP;
		}
		printf("Repairing: %s\n", this->pChecker->GetProblem(uProblem)->sText);
		return ANSWER_SAVE;
	}

	void ShowError(uint uProblem, const char *sError)
	{
		(void)uProblem;
		printf("This was not repaired: %s.\n", sError);
	}

	bool Check(void)
	{
		uint uResult;
		while((uResult = this->pChecker->Step()) == CHECK_MORE || uResult == CHECK_RESTARTED)
		{
			if(Keyboard::KillCommand())
			{
				printf("\nStopped.\n");
				return false;
			}
			if(uResult == CHECK_RESTARTED)
			{
				printf("\nAnother application is writing to drive %c. The check starts again when it is done.", this->pChecker->Drive());
			}
		}
		return uResult == CHECK_DONE;
	}

private:
	DiskChecker *pChecker;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool PrintSurface(DiskChecker *pChecker)
{
	SurfaceScan Scan;
	if(!Scan.Start(pChecker))
	{
		printf("There is not enough memory for the surface scan.\n");
		return false;
	}
	while(Scan.Step())
	{
		if(Keyboard::KillCommand())
		{
			printf("\nStopped.\n");
			return false;
		}
	}
	printf("\nSurface scan: %u blocks, %u can not be read", Scan.Position(), Scan.BadCount());
	if(Scan.Failed() || !pChecker->SetBadBlocks(Scan.BadBlocks(), Scan.BadCount()))
	{
		printf("\nThere is not enough memory for the list of them.\n");
		return false;
	}
	pChecker->CheckAgain();
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Checks the disk and prints what it finds, without the screen.
static bool PrintResult(DiskChecker *pChecker, bool bFix, bool bSurface)
{
	PrintGuide Guide(pChecker);
	if(!Guide.Check() || (bSurface && pChecker->Totals()->uTotalBlocks && (!PrintSurface(pChecker) || !Guide.Check())))
	{
		return false;
	}

	uint uRepaired = 0;
	if(bFix && pChecker->ProblemCount())
	{
		printf("\n");
		RepairRun *pRun = new RepairRun(pChecker, &Guide);
		const bool bChecked = pRun->Run();
		uRepaired = pRun->Repaired();
		delete pRun;
		if(!bChecked)
		{
			return false;
		}
	}

	const CHECKTOTALS *pTotals = pChecker->Totals();
	if(pTotals->uTotalBlocks)
	{
		printf("\nDrive %c: %u files, %u directories\n", pChecker->Drive(), pTotals->uFiles, pTotals->uDirectories);
		printf("%u blocks of %u bytes: %u in use, %u free, %u bad, %u lost\n", pTotals->uTotalBlocks, pTotals->uBlockSize,
			pTotals->uUsedBlocks, pTotals->uFreeBlocks, pTotals->uBadBlocks, pTotals->uLostBlocks);
	}
	for(uint uIndex = 0; uIndex < pChecker->DescribedProblems(); uIndex++)
	{
		printf("%s\n", pChecker->GetProblem(uIndex)->sText);
	}
	if(uRepaired)
	{
		printf("%u repaired, ", uRepaired);
	}
	printf("%u problem(s)\n", pChecker->ProblemCount());
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Finds a disk that has no letter because its superblock is damaged. Returns false if there is none.
static bool FindDamagedDisk(ushort *uChannel, ushort *uDisk, char *sDescription, uint uMaxSize)
{
	ATAATTACHEDINFO All;
	ATADisks::GetADI(&All);
	bool bFound = false;
	for(ushort uC = 0; uC < All.uChannels && !bFound; uC++)
	{
		for(ushort uD = 0; uD < All.Channel[uC].uMaxDisks && !bFound; uD++)
		{
			const ATADISKINFO *pInfo = &All.Channel[uC].Disk[uD];
			if(pInfo->bPresent && FileSystem::Recover(uC, uD, false))
			{
				char sSize[32];
				*uChannel = uC;
				*uDisk = uD;
				snprintf(sDescription, uMaxSize, "the disk of %s on controller %u, disk %u,",
					FriendlySize(pInfo->uCapacity, sSize, sizeof(sSize), 1), uC, uD);
				bFound = true;
			}
		}
	}
	ATADisks::DestroyADI(&All);

	for(ushort uD = 0; uD < 8 && !bFound; uD++)
	{
		if(FileSystem::Recover(SFS_BIOS_CHANNEL, uD, false))
		{
			*uChannel = SFS_BIOS_CHANNEL;
			*uDisk = uD;
			snprintf(sDescription, uMaxSize, "disk %u of the BIOS", uD);
			bFound = true;
		}
	}
	return bFound;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Writes the superblock of the disk, after which it has a letter. Returns that, or 0 if it failed.
static char RecoverDisk(ushort uChannel, ushort uDisk)
{
	if(!FileSystem::Recover(uChannel, uDisk, true))
	{
		printf("\nThe superblock was not repaired: %s.\n", FileSystem::LastErrorText());
		return 0;
	}

	char sRoot[4] = "C:\\";
	SYSSFSDISKINFO Info;
	for(char cLetter = 'C'; cLetter <= 'Z'; cLetter++)
	{
		sRoot[0] = cLetter;
		if(FileSystem::GetDisk(sRoot, &Info) && Info.uChannel == uChannel && Info.uDisk == uDisk)
		{
			printf("\nThe superblock was repaired. The disk is now drive %c.\n", cLetter);
			return cLetter;
		}
	}
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	const char *sArguments = GetArguments();
	char sWord[16];
	char cDrive = GetCurrentDirectory()[0] ? GetCurrentDirectory()[0] : 'C';
	bool bPrint = false;
	bool bFix = false;
	bool bSurface = false;

	while(NextArgument(&sArguments, sWord, sizeof(sWord)))
	{
		if(strcmpi(sWord, "-t") == 0)
		{
			bPrint = true;
		}
		else if(strcmpi(sWord, "-f") == 0)
		{
			bFix = true;
		}
		else if(strcmpi(sWord, "-s") == 0)
		{
			bSurface = true;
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
	if(!bPrint && (bFix || bSurface))
	{
		ShowUsage();
		return RESULT_FAILED;
	}

	DiskChecker Checker;
	ScanScreen Screen(&Checker);
	VIDEOSNAPSHOT *pVS = NULL;
	bool bChecked = Checker.Start(cDrive);

	ushort uChannel;
	ushort uDisk;
	char sDisk[96];
	if(!bChecked && FindDamagedDisk(&uChannel, &uDisk, sDisk, sizeof(sDisk)))
	{
		bool bRecover = bFix;
		if(!bPrint)
		{
			pVS = Console::TakeSnapshot();
			bRecover = Screen.AskRecover(cDrive, sDisk);
			Console::RestoreAndDeleteSnapshot(pVS);
		}
		else if(!bFix)
		{
			printf("\nThere is no drive %c. But %s looks like a TediOS disk with a damaged superblock. -f repairs it.\n", cDrive, sDisk);
			return RESULT_FAILED;
		}
		if(!bRecover)
		{
			return RESULT_FAILED;
		}
		const char cRecovered = RecoverDisk(uChannel, uDisk);
		if(!cRecovered)
		{
			return RESULT_FAILED;
		}
		cDrive = cRecovered;
		bChecked = Checker.Start(cDrive);
	}

	if(bChecked && bPrint)
	{
		bChecked = PrintResult(&Checker, bFix, bSurface);
		Keyboard::KillCommand(false); //Or the shell would see it too.
	}
	else if(bChecked)
	{
		pVS = Console::TakeSnapshot();
		bChecked = Screen.Run();
		Console::RestoreAndDeleteSnapshot(pVS);
	}

	if(Checker.ErrorText()[0])
	{
		printf("\nDrive %c: was not checked. %s.\n", cDrive, Checker.ErrorText());
	}
	return (!bChecked || Checker.Area() != CHECKAREA_COUNT) ? RESULT_FAILED : Checker.ProblemCount() ? RESULT_PROBLEMS : RESULT_GOOD;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
