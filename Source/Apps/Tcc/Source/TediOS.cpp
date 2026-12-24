////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What tcc needs from TediOS: where its files are, and how to run what it has made. See tcc.h and tcc.c, which call this.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Newlib/Platform.h"
#include <stdio.h>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The directory "System", with "/" as tcc writes it.
extern "C" const char *GetTccDirectory(void)
{
	static char sDirectory[APPLICATION_MAX_PATH];
	if(!FindSystemFile("System", sDirectory))
	{
		strcpy(sDirectory, "\\System");
	}
	for(char *s = sDirectory; *s; s++)
	{
		if(*s == '\\')
		{
			*s = '/';
		}
	}
	return sDirectory;
}

//The application of -run, which is deleted after it has run. Each tcc has its own one.
extern "C" const char *GetRunPath(void)
{
	static char sPath[32];
	siprintf(sPath, "/tmp/run%d" APPLICATION_EXTENSION, getpid());
	return sPath;
}

//Puts a word behind the arguments, in quotes if it has a space. False if there is no room, or if it has a quote itself.
static bool AddArgument(char *sArguments, const char *sWord)
{
	const bool bQuotes = !*sWord || strchr(sWord, ' ');
	const size_t uLength = strlen(sArguments);
	const size_t uRoom = APPLICATION_MAX_ARGUMENTS - uLength;
	const int iAdded = sniprintf(sArguments + uLength, uRoom, bQuotes ? "%s\"%s\"" : "%s%s", uLength > 0 ? " " : "", sWord);
	return !strchr(sWord, '"') && iAdded < (int)uRoom;
}

//Runs the application at sPath and deletes it. Returns its exit code. The first argument is the name of the source.
extern "C" int RunOutput(const char *sPath, int iCount, char **psArguments)
{
	char sFullPath[APPLICATION_MAX_PATH];
	char sArguments[APPLICATION_MAX_ARGUMENTS] = "";
	bool bValid = true;
	for(int iArgument = 1; iArgument < iCount; iArgument++)
	{
		bValid = bValid && AddArgument(sArguments, psArguments[iArgument]);
	}
	int iExitCode = 1;
	if(!bValid)
	{
		fprintf(stderr, "tcc: the arguments are too long, or one has a quote in it\n");
	}
	else if(Newlib::GetPath(sPath, sFullPath))
	{
		fflush(stdout);
		const uint uResult = RunApplication(sFullPath, sArguments, &iExitCode);
		if(uResult == PROCESS_CRASHED || uResult == PROCESS_KILLED)
		{
			iExitCode = 128 + ((uResult == PROCESS_CRASHED) ? SIGABRT : SIGKILL);
		}
		else if(uResult != PROCESS_EXITED)
		{
			fprintf(stderr, "tcc: the application %s\n", StartErrorText(uResult));
			iExitCode = 1;
		}
	}
	unlink(sPath);
	return iExitCode;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
