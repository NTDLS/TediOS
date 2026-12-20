////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _UNZIP_ENTRY_CPP_
#define _UNZIP_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Extracts a zip file: "Unzip [-l] [-t] [-y] <zip file> [directory]", into the current directory if there is none. -l only lists what is
        in it, -t only tests it, -y replaces existing files without asking.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/Program/API.h"
#include "../../../Common/Zip/ZipReader.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void ShowUsage(void)
{
	printf("\nExtracts the files in a zip file.\n\n");
	printf("Unzip [-l] [-t] [-y] <zip file> [directory]\n\n");
	printf("  -l  Only lists the files.\n");
	printf("  -t  Only tests if the files can be read.\n");
	printf("  -y  Replaces files that exist without asking.\n\n");
	printf("Without a directory, the files go to the current directory.\n");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static int List(ZipReader *pZip)
{
	static ZIPENTRY Entry;
	uint uFiles = 0;
	ui64 uTotal = 0;

	const Preferences Prefs;
	const uint uTimeWidth = (Prefs.FileTimeWidth() < 8) ? 8 : Prefs.FileTimeWidth();
	char sTime[PREFERENCES_TEXT_SIZE] = "Modified";
	PadRight(sTime, ' ', uTimeWidth);
	printf("      Size      Packed  %s  Name\n", sTime);
	for(uint uIndex = 0; uIndex < pZip->Count() && !Keyboard::KillCommand(); uIndex++)
	{
		pZip->GetEntry(uIndex, &Entry);
		Prefs.FormatFileTime(&Entry.Modified, sTime, sizeof(sTime));
		PadRight(sTime, ' ', uTimeWidth);
		if(Entry.bFolder)
		{
			printf("  <Directory>         ");
		}
		else{
			printf("%10u  %10u", Entry.uSize, Entry.uPackedSize);
			uFiles++;
			uTotal += Entry.uSize;
		}
		printf("  %s  %s%s\n", sTime, Entry.sName, Entry.bPassword ? " (password)" : "");
	}
	const bool bLarge = (uTotal > 0xFFFFFFFFu);
	printf("%u files, %u %s\n", uFiles, (uint)(bLarge ? (uTotal >> 20) : uTotal), bLarge ? "MB" : "bytes");
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool CheckCancel(void *pUser, const char *sName, uint uDone, uint uTotal)
{
	(void)pUser;
	(void)sName;
	(void)uDone;
	(void)uTotal;
	return !Keyboard::KillCommand();
}

//sFolder is NULL to only test the files.
static int Extract(ZipReader *pZip, const char *sFolder, bool bReplace)
{
	static ZIPENTRY Entry;
	static char sTarget[PROGRAM_MAX_PATH];
	SYSFILEINFO Info;
	uint uFiles = 0;
	uint uFailed = 0;
	bool bCancelled = false;

	for(uint uIndex = 0; uIndex < pZip->Count() && !bCancelled; uIndex++)
	{
		pZip->GetEntry(uIndex, &Entry);
		if(sFolder && !Entry.bFolder && !bReplace && pZip->GetTarget(&Entry, sFolder, sTarget)
			&& FileSystem::GetFileInfo(sTarget, &Info) && !(Info.uAttributes & FILEATTRIB_FOLDER))
		{
			printf("Replace %s? (Y)es, (N)o, (A)ll, (Q)uit ", sTarget);
			const char cAnswer = Keyboard::GetAnswer("YNAQ");
			if(cAnswer == 'Q' || !cAnswer)
			{
				bCancelled = true;
				break;
			}
			if(cAnswer == 'N')
			{
				continue;
			}
			bReplace = (cAnswer == 'A');
		}

		const uint uError = pZip->Extract(uIndex, sFolder, CheckCancel);
		if(uError == ZIP_CANCELLED)
		{
			bCancelled = true;
		}
		else if(uError != ZIP_OK)
		{
			printf("Failed: %s: %s\n", Entry.sName, pZip->ErrorText());
			uFailed++;
		}
		else if(!Entry.bFolder)
		{
			printf("%s\n", Entry.sName);
			uFiles++;
		}
	}

	if(bCancelled)
	{
		printf("Cancelled.\n");
	}
	printf(sFolder ? "Extracted %u files" : "%u files are good", uFiles);
	if(uFailed)
	{
		printf(", %u failed", uFailed);
	}
	printf("\n");
	return (uFailed || bCancelled) ? 1 : 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ProgramMain(void)
{
	static char sArgument[PROGRAM_MAX_PATH];
	static char sZip[PROGRAM_MAX_PATH];
	static char sFolder[PROGRAM_MAX_PATH];
	const char *sArguments = GetArguments();
	bool bList = false;
	bool bTest = false;
	bool bReplace = false;
	uint uNames = 0;

	FullPath(".", sFolder);
	while(NextArgument(&sArguments, sArgument, sizeof(sArgument)))
	{
		if(strcmpi(sArgument, "-l") == 0)
		{
			bList = true;
		}
		else if(strcmpi(sArgument, "-t") == 0)
		{
			bTest = true;
		}
		else if(strcmpi(sArgument, "-y") == 0)
		{
			bReplace = true;
		}
		else if(sArgument[0] == '-' || uNames == 2)
		{
			printf("\nThis is not clear: %s\n", sArgument);
			ShowUsage();
			return 1;
		}
		else if(!FullPath(sArgument, uNames++ ? sFolder : sZip))
		{
			printf("\nThe path is too long: %s\n", sArgument);
			return 1;
		}
	}
	if(uNames == 0)
	{
		ShowUsage();
		return 1;
	}

	printf("\n");
	ZipReader Zip;
	if(Zip.Open(sZip) != ZIP_OK)
	{
		printf("%s could not be opened: %s\n", sZip, Zip.ErrorText());
		return 1;
	}
	const int iResult = bList ? List(&Zip) : Extract(&Zip, bTest ? NULL : sFolder, bReplace);
	Keyboard::KillCommand(false); //Or the shell would see it too.
	return iResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
