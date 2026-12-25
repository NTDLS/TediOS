////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What tcc needs from TediOS: where its files are, and how to run what it has made. See tcc.h and tcc.c, which call this.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Newlib/Platform.h"
#include <stdio.h>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The disk with the directory "Development", like "C:". Without a drive letter, tcc uses the current one.
extern "C" const char *GetTccDirectory(void)
{
	static char sDirectory[APPLICATION_MAX_PATH];
	if(!FindSystemFile("Development", sDirectory))
	{
		sDirectory[0] = '\0';
	}
	else{
		sDirectory[2] = '\0';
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

//Runs the application at sPath and deletes it. Returns its exit code. The first argument is the name of the source.
extern "C" int RunOutput(const char *sPath, int iCount, char **psArguments)
{
	char sFullPath[APPLICATION_MAX_PATH];
	char *sArguments = JoinArguments(iCount > 1 ? iCount - 1 : 0, psArguments + 1);
	int iExitCode = 1;
	if(!sArguments)
	{
		fprintf(stderr, "tcc: there is not enough memory\n");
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
