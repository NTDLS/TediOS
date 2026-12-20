////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _ZIP_ENTRY_CPP_
#define _ZIP_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Makes a zip file: "Zip [-y] <zip file> <file or directory> [more files and directories]". A directory is added with everything in it.
        -y replaces an existing zip file without asking. The zip file is only put in place when it is complete.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/Application/API.h"
#include "../../../Common/Zip/ZipWriter.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void ShowUsage(void)
{
	printf("\nMakes a zip file.\n\n");
	printf("Zip [-y] <zip file> <file or directory> [more files and directories]\n\n");
	printf("  -y  Replaces a zip file that exists without asking.\n\n");
	printf("Like: zip backup.zip C:\\Docs \"My notes.txt\"\n");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//pUser is where to remember the name, for when it fails.
static bool ShowProgress(void *pUser, const char *sName, uint uDone, uint uTotal)
{
	(void)uTotal;
	if(uDone == 0)
	{
		printf("%s\n", sName);
	}
	*(const char **)pUser = sName;
	return !Keyboard::KillCommand();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//sSources is the rest of the arguments.
static int MakeZip(ZipWriter *pZip, const char *sZip, const char *sSources)
{
	static char sName[APPLICATION_MAX_PATH];
	static char sSource[APPLICATION_MAX_PATH];

	const char *sFailed = sZip;
	uint uError = pZip->Create(sZip);
	while(uError == ZIP_OK && NextArgument(&sSources, sName, sizeof(sName)))
	{
		if(!FullPath(sName, sSource))
		{
			printf("The path is too long: %s\n", sName);
			return 1;
		}
		sFailed = sSource;
		uError = pZip->Add(sSource, ShowProgress, &sFailed);
	}
	if(uError == ZIP_OK)
	{
		sFailed = sZip;
		uError = pZip->Finish();
	}

	if(uError == ZIP_CANCELLED)
	{
		printf("Cancelled, %s was not made.\n", sZip);
	}
	else if(uError != ZIP_OK)
	{
		printf("Failed: %s: %s\n", sFailed, pZip->ErrorText());
	}
	else{
		printf("%s has %u files, %u bytes\n", sZip, pZip->Count(), pZip->Size());
	}
	return (uError == ZIP_OK) ? 0 : 1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	static char sName[APPLICATION_MAX_PATH];
	static char sZip[APPLICATION_MAX_PATH];
	const char *sArguments = GetArguments();
	bool bReplace = false;

	bool bMore = NextArgument(&sArguments, sName, sizeof(sName));
	while(bMore && sName[0] == '-')
	{
		if(strcmpi(sName, "-y") != 0)
		{
			printf("\nUnknown option: %s\n", sName);
			ShowUsage();
			return 1;
		}
		bReplace = true;
		bMore = NextArgument(&sArguments, sName, sizeof(sName));
	}

	char sFirst[2];
	const char *sPos = sArguments;
	if(!bMore || !NextArgument(&sPos, sFirst, sizeof(sFirst)))
	{
		ShowUsage();
		return 1;
	}
	if(LastIndexOf(sName, '.') <= LastIndexOf(sName, '\\') && strlen(sName) + 4 < sizeof(sName))
	{
		strcat(sName, ".zip");
	}
	if(!FullPath(sName, sZip))
	{
		printf("\nThe path is too long: %s\n", sName);
		return 1;
	}

	printf("\n");
	SYSFILEINFO Info;
	if(!bReplace && FileSystem::GetFileInfo(sZip, &Info) && !(Info.uAttributes & FILEATTRIB_DIRECTORY))
	{
		printf("Replace %s? (Y/N) ", sZip);
		if(Keyboard::GetAnswer("YN") != 'Y')
		{
			Keyboard::KillCommand(false);
			return 1;
		}
	}

	ZipWriter Zip;
	const int iResult = MakeZip(&Zip, sZip, sArguments);
	Keyboard::KillCommand(false); //Or the shell would see it too.
	return iResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
