////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _ENTRY_CPP_
#define _ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Builds the kernel, applications and libraries of TediOS in TediOS, for Source\Common\BuildApplication.bat and for Build.bat in the root. See Builder.h
        for how.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"

#include "Builder.h"
#include "Files.h"

#define WAIT_FOR_OTHER	500	//Milliseconds.

static const char HelpText[] =
	"ApplicationBuilder: compiles the kernel, applications and libraries of TediOS.\n"
	"\n"
	"Usage: ApplicationBuilder <directory of TediOS> <list> [--all] [--clean]\n"
	"\n"
	"The list is a text file with a line for each application: \"directory\" NAME [directories in Common that it also uses].\n"
	"KERNEL is the kernel. The list is deleted.\n"
	"Every directory in Common with sources is a library, all of them are always built.\n"
	"\n"
	"  --all      The list has every application. Others in FileSystem do not exist anymore, and are deleted.\n"
	"  --clean    Compiles everything again.\n"
	"\n"
	"The compilers come from the variables that Source\\Common\\Toolchain.bat sets.\n"
	"\n"
	"Exit codes: 0 done, 1 failed.\n";

static char sListPath[APPLICATION_MAX_PATH];	//Deleted at the end. Empty until the arguments are known to be right.
static Mutex FailMutex;							//Stays locked: only the first of two that fail at the same time says why.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FailBuild(const char *sFormat, ...)
{
	FailMutex.Lock();
	char sReason[1024];
	va_list Arguments;
	va_start(Arguments, sFormat);
	vsnprintf(sReason, sizeof(sReason), sFormat, Arguments);
	va_end(Arguments);
	printf("\n*** BUILD FAILED *** %s\n", sReason);
	if(sListPath[0])
	{
		(void)FileSystem::DeleteFile(sListPath);
	}
	Exit(1);
	for(;;) { }
}

//Two builds at the same time would delete each other's files. The file stays open until the application ends, and nothing else can open it.
static void WaitForOtherBuild(const String &Root, File *pLock)
{
	const String Path = Root + "\\Obj\\Build.lock";
	Files::MakeDirectory(Files::Directory(Path));
	bool bSaid = false;
	while(!pLock->Open(Path.Text(), FILE_WRITE | FILE_CREATE))
	{
		if(FileSystem::LastError() != SFSERROR_IN_USE)
		{
			FailBuild("%s: %s", FileSystem::LastErrorText(), Path.Text());
		}
		if(!bSaid)
		{
			printf("Waiting for another build...\n");
			bSaid = true;
		}
		if(!Sleep(WAIT_FOR_OTHER))
		{
			FailBuild("Canceled.");
		}
	}
}

extern "C" int ApplicationMain(void)
{
	const char *sArguments = GetArguments();
	char sRoot[APPLICATION_MAX_PATH];
	char sList[APPLICATION_MAX_PATH];
	char sOption[16];
	bool bValid = NextArgument(&sArguments, sRoot, sizeof(sRoot)) && NextArgument(&sArguments, sList, sizeof(sList));
	bool bAll = false;
	bool bClean = false;
	while(bValid && NextArgument(&sArguments, sOption, sizeof(sOption)))
	{
		if(strcmp(sOption, "--all") == 0)
		{
			bAll = true;
		}
		else if(strcmp(sOption, "--clean") == 0)
		{
			bClean = true;
		}
		else{
			bValid = false;
		}
	}
	if(!bValid)
	{
		printf("%s", HelpText);
		return 1;
	}

	const String Root = Files::Full(sRoot);
	strcpy(sListPath, Files::Full(sList).Text());
	File Lock;
	WaitForOtherBuild(Root, &Lock);
	const List<String> Lines = Files::ReadLines(sListPath);
	List<BuildTarget *> Targets;
	for(uint uLine = 0; uLine < Lines.Count(); uLine++)
	{
		Targets.Add(new BuildTarget(Lines[uLine]));
	}
	if(!Targets.Count())
	{
		FailBuild("There is nothing in the list %s", sListPath);
	}
	Builder *pBuilder = new Builder(Root);
	pBuilder->Build(Targets, bAll, bClean);
	(void)FileSystem::DeleteFile(sListPath);
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
