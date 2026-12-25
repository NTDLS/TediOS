////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    CLIBTEST                   Runs all tests.
    CLIBTEST /EXIT <code>      Only ends with that code, for the test of system().
    CLIBTEST /ARGS <file> ...  Writes its arguments to the file, each with a zero behind it. For the test of spawnv().
    CLIBTEST /ENV <name>       Prints an environment variable, for the same.
    CLIBTEST /ATEXIT           Prints a line from each function that runs at the end.
    CLIBTEST /COUNT            Counts the lines and characters of its input, until the end: "dir | clibtest /count", or type and press Ctrl+Z.
    CLIBTEST /TIME             Prints the time zone, and the time now, last July and last January.
    CLIBTEST /ABORT            Calls abort().
    CLIBTEST /LOOP             Prints until CTRL+C. /LOOP HANDLER has a handler for it.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>
#include "Tests.h"

static int giTests;
static int giFailed;
static volatile sig_atomic_t gbBreak;

void Check(int bGood, const char *sWhat, const char *sFile, int iLine)
{
	giTests++;
	if(!bGood)
	{
		giFailed++;
		printf("FAILED %s:%d: %s\n", sFile, iLine, sWhat);
	}
}

void CheckText(const char *sGot, const char *sExpected, const char *sFile, int iLine)
{
	giTests++;
	if(strcmp(sGot, sExpected) != 0)
	{
		giFailed++;
		printf("FAILED %s:%d: \"%s\" should be \"%s\"\n", sFile, iLine, sGot, sExpected);
	}
}

static void Run(const char *sName, void (*Test)(void))
{
	const int iTests = giTests;
	const int iFailed = giFailed;
	printf("%-12s", sName);
	fflush(stdout);
	Test();
	printf("%4d tests, %d failed\n", giTests - iTests, giFailed - iFailed);
}

static void PrintFirst(void)
{
	puts("first registered");
}

static void PrintSecond(void)
{
	printf("second registered"); //Without a new line: exit() has to write it.
}

static void OnBreak(int iSignal)
{
	(void)iSignal;
	gbBreak = 1;
}

static int CountInput(void)
{
	char sLine[256];
	int iLines = 0;
	long iBytes = 0;
	while(fgets(sLine, sizeof(sLine), stdin))
	{
		iLines++;
		iBytes += strlen(sLine);
	}
	printf("%d lines, %ld characters, eof %d, error %d\n", iLines, iBytes, feof(stdin) != 0, ferror(stdin) != 0);
	return 0;
}

static int Loop(int bHandler)
{
	if(bHandler)
	{
		signal(SIGINT, OnBreak);
	}
	int iCount = 0;
	while(!gbBreak)
	{
		printf("%d ", iCount++);
		fflush(stdout);
		usleep(100000);
	}
	puts("\nThe handler was called.");
	return 0;
}

static void PrintTime(const char *sName, time_t iTime)
{
	char sLocal[64];
	char sUtc[64];
	strftime(sLocal, sizeof(sLocal), "%Y-%m-%d %H:%M:%S %Z %z", localtime(&iTime));
	strftime(sUtc, sizeof(sUtc), "%H:%M:%S", gmtime(&iTime));
	printf("%-8s %s, UTC %s\n", sName, sLocal, sUtc);
}

int main(int argc, char **argv)
{
	if(argc > 2 && strcasecmp(argv[1], "/EXIT") == 0)
	{
		return atoi(argv[2]);
	}
	if(argc > 2 && strcasecmp(argv[1], "/ARGS") == 0)
	{
		FILE *pFile = fopen(argv[2], "wb");
		for(int iArgument = 3; pFile && iArgument < argc; iArgument++)
		{
			fwrite(argv[iArgument], 1, strlen(argv[iArgument]) + 1, pFile);
		}
		return (pFile && fclose(pFile) == 0) ? argc - 3 : 255;
	}
	if(argc > 2 && strcasecmp(argv[1], "/ENV") == 0)
	{
		const char *sValue = getenv(argv[2]);
		printf("%s", sValue ? sValue : "(not there)");
		return 0;
	}
	if(argc > 1 && strcasecmp(argv[1], "/ATEXIT") == 0)
	{
		atexit(PrintFirst);
		atexit(PrintSecond);
		return 0;
	}
	if(argc > 1 && strcasecmp(argv[1], "/COUNT") == 0)
	{
		return CountInput();
	}
	if(argc > 1 && strcasecmp(argv[1], "/TIME") == 0)
	{
		printf("TZ=%s\n", getenv("TZ"));
		PrintTime("Now", time(NULL));
		PrintTime("July", 1783080000);		//3 July 2026, 12:00 UTC.
		PrintTime("January", 1767441600);	//3 January 2026, 12:00 UTC.
		return 0;
	}
	if(argc > 1 && strcasecmp(argv[1], "/ABORT") == 0)
	{
		abort();
	}
	if(argc > 1 && strcasecmp(argv[1], "/LOOP") == 0)
	{
		return Loop(argc > 2);
	}

	Run("Text", TestText);
	Run("Numbers", TestNumbers);
	Run("Files", TestFiles);
	Run("Directories", TestDirectories);
	Run("System", TestSystem);
	Run("Objects", TestObjects);
	Run("Threads", TestThreads);
	printf("%d tests, %d failed.\n", giTests, giFailed);
	return giFailed ? 1 : 0;
}
