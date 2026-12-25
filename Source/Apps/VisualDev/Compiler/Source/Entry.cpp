////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _VDBUILD_ENTRY_CPP_
#define _VDBUILD_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    vdbuild: builds a project of Visual Dev. The IDE uses it, and batch files can.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/String.H"
#include "../../../../Common/sprintf.H"
#include "../../../../Common/Application/API.h"

#include "../../../ApplicationBuilder/Source/Files.h"
#include "ProjectBuilder.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static const char HelpText[] =
	"vdbuild: builds a project of Visual Dev.\n"
	"\n"
	"Usage: vdbuild [project" PROJECT_EXTENSION "] [/rebuild | /clean | /compile <file>]\n"
	"\n"
	"Without a project, it is the only one in the current directory. Only what has changed is compiled.\n"
	"\n"
	"  /rebuild   Compiles everything again.\n"
	"  /clean     Deletes what was built.\n"
	"  /compile   Compiles only this file of the project, and does not link.\n"
	"\n"
	"Exit codes: 0 done, 1 there were errors.\n";

static Mutex FailMutex;	//Stays locked: only the first of two that fail at the same time says why.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FailBuild(const char *sFormat, ...)
{
	FailMutex.Lock();
	char sReason[1024];
	va_list Arguments;
	va_start(Arguments, sFormat);
	vsnprintf(sReason, sizeof(sReason), sFormat, Arguments);
	va_end(Arguments);
	printf("error: %s\n\nBuild stopped - 1 error(s), 0 warning(s)\n", sReason);
	Exit(1);
	for(;;) { }
}

//The project in the current directory, when there is exactly one.
static String FindProject(void)
{
	const List<String> Paths = Files::InDirectory(Files::Full("."));
	String Found;
	for(uint uPath = 0; uPath < Paths.Count(); uPath++)
	{
		if(Files::Extension(Paths[uPath]).IsSameName(PROJECT_EXTENSION))
		{
			if(!Found.IsEmpty())
			{
				FailBuild("There is more than one project in this directory. Which one?");
			}
			Found = Paths[uPath];
		}
	}
	if(Found.IsEmpty())
	{
		FailBuild("There is no project in this directory. See vdbuild /?");
	}
	return Found;
}

extern "C" int ApplicationMain(void)
{
	const char *sArguments = GetArguments();
	char sWord[APPLICATION_MAX_PATH];
	char sFile[APPLICATION_MAX_PATH] = "";
	String Path;
	BUILDACTION eAction = BUILD_CHANGED;
	while(NextArgument(&sArguments, sWord, sizeof(sWord)))
	{
		if(strcmpi(sWord, "/rebuild") == 0)
		{
			eAction = BUILD_ALL;
		}
		else if(strcmpi(sWord, "/clean") == 0)
		{
			eAction = BUILD_CLEAN;
		}
		else if(strcmpi(sWord, "/compile") == 0 && NextArgument(&sArguments, sFile, sizeof(sFile)))
		{
			eAction = BUILD_ONE;
		}
		else if(sWord[0] != '/' && Path.IsEmpty())
		{
			Path = sWord;
		}
		else{
			printf("%s", HelpText);
			return (strcmp(sWord, "/?") == 0) ? 0 : 1;
		}
	}

	Project Current;
	String Why;
	if(!Current.Load((Path.IsEmpty() ? FindProject() : Path).Text(), &Why))
	{
		FailBuild("%s", Why.Text());
	}
	ProjectBuilder Builder(&Current);
	return Builder.Run(eAction, sFile) ? 0 : 1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
