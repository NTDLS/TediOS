////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMAT_ENTRY_CPP_
#define _FORMAT_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Formats a hard disk: "Format [/Y] [disk]". The disk is a drive letter, like D:, or its number in the list that "Format" displays,
        which is also how a disk that has no letter yet is named. Everything on the disk is erased, so it must be confirmed by typing
        YES, unless /Y is there. The disk that TediOS runs from is not formatted.
    The work is that of the DiskTools library (PhysicalDisks.h), which other applications can use too.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/Application/API.h"

#include "../../../Common/DiskTools/PhysicalDisks.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PROGRESS_STEP	5		//Percent for each dot.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Displays a disk for each line, with its number.
static void ListDisks(void)
{
	PHYSICALDISK Disks[PHYSICALDISK_MAX];
	const uint uCount = PhysicalDisks::List(Disks, PHYSICALDISK_MAX);
	if(uCount == 0)
	{
		printf("There are no hard disks.\n");
		return;
	}
	printf("Hard disks (-- is not formatted):\n\n");
	for(uint uIndex = 0; uIndex < uCount; uIndex++)
	{
		char sText[96];
		PhysicalDisks::Describe(&Disks[uIndex], sText, sizeof(sText));
		printf("  %u) %s%s\n", uIndex + 1, sText, Disks[uIndex].bSystem ? "  (TediOS runs from it)" : "");
	}
	printf("\nFormat <drive or number> formats one, and erases everything on it. Like: format 2\n");
}

//Prints a dot for each PROGRESS_STEP percent. pUserData counts the dots.
static void OnProgress(float fPercent, void *pUserData)
{
	int *piDots = (int *)pUserData;
	while((float)(*piDots * PROGRESS_STEP) <= fPercent && *piDots * PROGRESS_STEP < 100)
	{
		printf(".");
		(*piDots)++;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	printf("\n"); //The shell leaves the cursor after the command.

	char sName[APPLICATION_MAX_PATH] = "";
	bool bYes = false;
	const char *sArguments = GetArguments();
	char sWord[APPLICATION_MAX_PATH];
	while(NextArgument(&sArguments, sWord, sizeof(sWord)))
	{
		if((sWord[0] == '/' || sWord[0] == '-') && (sWord[1] == 'y' || sWord[1] == 'Y') && sWord[2] == '\0')
		{
			bYes = true;
		}
		else if(*sName == '\0')
		{
			strcpy(sName, sWord);
		}
		else{
			printf("Use: format [/Y] [drive or number]\n");
			return 1;
		}
	}

	if(*sName == '\0')
	{
		ListDisks();
		return 0;
	}

	PHYSICALDISK Disk;
	if(!PhysicalDisks::Find(sName, &Disk))
	{
		printf("There is no disk %s. Type format to see the disks.\n", sName);
		return 1;
	}
	char sText[96];
	PhysicalDisks::Describe(&Disk, sText, sizeof(sText));

	if(Disk.bSystem)
	{
		printf("%s\nTediOS runs from this disk, it can not be formatted. Start TediOS from the CD or from another disk.\n", sText);
		return 1;
	}
	if(!bYes)
	{
		char sAnswer[16];
		int iLength = 0;
		printf("Formatting erases everything on:\n  %s\nType YES to continue: ", sText);
		if(!Keyboard::GetText(sAnswer, sizeof(sAnswer) - 1, &iLength) || strcmp(sAnswer, "YES") != 0)
		{
			printf("\nNothing was changed.\n");
			return 1;
		}
	}

	printf("\nFormatting ");
	int iDots = 0;
	char sError[128];
	if(!PhysicalDisks::Format(&Disk, OnProgress, &iDots, sError, sizeof(sError)))
	{
		printf("\nFormatting failed: %s\n", sError);
		return 1;
	}
	printf("\nThe disk is formatted, and is now %c:.\n", Disk.cLetter ? Disk.cLetter : '?');
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
