////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SQLSTRESS_ENTRY_CPP_
#define _SQLSTRESS_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Stress tests of SQLite (Common/SQLite), the file system and the processes under it, with databases in AppData\SQLStress.
        SQLStress [seconds]         measures the speed, and runs the bank with workers, with a shared connection and while processes are killed,
                                        the leak test and the fuzzer, each that long (60 seconds if it is not given).
        SQLStress bank <seconds> <processes> <threads> [kill] [shared] [keep]
                                    runs the bank alone. keep uses the bank that is there, like after "verify".
        SQLStress verify            checks the bank, like after the power was turned off while "bank" ran.
        SQLStress leaks             the leak test alone.
        SQLStress speed             how many transactions a second one connection makes, with each kind of journal.
        SQLStress fuzz <seconds>    the fuzzer alone.
        SQLStress full <directory>  fills the disk of the directory with a database, see TestFull().
        SQLStress large <directory> <MB>
                                    makes a database of that size, and uses it everywhere, see TestLarge().
    The tests run themselves in other processes as:
        SQLStress worker <file> <first id> <threads> <seconds> shared|own
        SQLStress leakworker <file>
        SQLStress fuzzer <seconds> <seed>
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Stress.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define STRESS_DEFAULT_SECONDS	60

int gPassed;
int gFailed;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Counts a check, and displays it if it failed.
void Check(bool bPassed, const char *sWhat, ...)
{
	if(bPassed)
	{
		gPassed++;
		return;
	}
	gFailed++;
	char sText[1024];
	va_list Arguments;
	va_start(Arguments, sWhat);
	vsnprintf(sText, sizeof(sText), sWhat, Arguments);
	va_end(Arguments);
	printf("FAIL %s\n", sText);
}

//Runs statements that give no rows. The result of SQLite.
int Exec(sqlite3 *pDb, const char *sSql)
{
	return sqlite3_exec(pDb, sSql, NULL, NULL, NULL);
}

//The first column of the first row, as text. False if there is none, or an error.
bool QueryText(sqlite3 *pDb, const char *sSql, char *sOut, uint uMaxSize)
{
	sqlite3_stmt *pStatement = NULL;
	sOut[0] = '\0';
	bool bRead = false;
	if(sqlite3_prepare_v2(pDb, sSql, -1, &pStatement, NULL) == SQLITE_OK && sqlite3_step(pStatement) == SQLITE_ROW)
	{
		const char *sText = (const char *)sqlite3_column_text(pStatement, 0);
		snprintf(sOut, uMaxSize, "%s", sText ? sText : "");
		bRead = true;
	}
	sqlite3_finalize(pStatement);
	return bRead;
}

//The first column of the first row, as a number. -1 if there is none, or an error.
sqlite3_int64 QueryNumber(sqlite3 *pDb, const char *sSql)
{
	sqlite3_stmt *pStatement = NULL;
	sqlite3_int64 iNumber = -1;
	if(sqlite3_prepare_v2(pDb, sSql, -1, &pStatement, NULL) == SQLITE_OK && sqlite3_step(pStatement) == SQLITE_ROW)
	{
		iNumber = sqlite3_column_int64(pStatement, 0);
	}
	sqlite3_finalize(pStatement);
	return iNumber;
}

//xorshift: fast, and the same seed gives the same numbers again. *pState must not be 0.
uint Random(uint *pState)
{
	uint uValue = *pState;
	uValue ^= uValue << 13;
	uValue ^= uValue >> 17;
	uValue ^= uValue << 5;
	*pState = uValue;
	return uValue;
}

//The second file of the bank: "Bank.db" has "Bank.db-aux".
void AuxPath(const char *sPath, char *sOut)
{
	snprintf(sOut, STRESS_PATH_SIZE, "%s-aux", sPath);
}

//A database file of the tests, its journal, and the aux file of a bank with its journal.
void DeleteDatabase(const char *sPath)
{
	char sOther[STRESS_PATH_SIZE + 16];
	FileSystem::DeleteFile(sPath);
	snprintf(sOther, sizeof(sOther), "%s-journal", sPath);
	FileSystem::DeleteFile(sOther);
	snprintf(sOther, sizeof(sOther), "%s-aux", sPath);
	FileSystem::DeleteFile(sOther);
	snprintf(sOther, sizeof(sOther), "%s-aux-journal", sPath);
	FileSystem::DeleteFile(sOther);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The next argument as a directory, without a \\ at the end. False if there is none.
static bool DirectoryArgument(const char **sArguments, char *sOut, uint uMaxSize)
{
	if(!NextArgument(sArguments, sOut, uMaxSize))
	{
		return false;
	}
	const uint uLength = strlen(sOut);
	if(uLength > 0 && sOut[uLength - 1] == '\\')
	{
		sOut[uLength - 1] = '\0';
	}
	return true;
}

//The next argument as a number, or uDefault.
static uint NumberArgument(const char **sArguments, uint uDefault)
{
	char sWord[32];
	return NextArgument(sArguments, sWord, sizeof(sWord)) ? (uint)atoi(sWord) : uDefault;
}

//Whether one of the remaining arguments is sFlag.
static bool HasFlag(const char *sArguments, const char *sFlag)
{
	char sWord[32];
	while(NextArgument(&sArguments, sWord, sizeof(sWord)))
	{
		if(strcmpi(sWord, sFlag) == 0)
		{
			return true;
		}
	}
	return false;
}

//The parts of the tests that run in other processes.
static int RunPart(const char *sWord, const char *sArguments)
{
	char sPath[STRESS_PATH_SIZE];
	if(strcmpi(sWord, "worker") == 0)
	{
		if(!NextArgument(&sArguments, sPath, sizeof(sPath)))
		{
			return 1;
		}
		const uint uFirstId = NumberArgument(&sArguments, 1);
		const uint uThreads = NumberArgument(&sArguments, 1);
		const uint uSeconds = NumberArgument(&sArguments, 10);
		return RunWorkers(sPath, uFirstId, uThreads, uSeconds, HasFlag(sArguments, "shared"));
	}
	if(strcmpi(sWord, "leakworker") == 0)
	{
		return NextArgument(&sArguments, sPath, sizeof(sPath)) ? Leaks(sPath) : 1;
	}
	const uint uSeconds = NumberArgument(&sArguments, 10);
	return Fuzz(uSeconds, NumberArgument(&sArguments, 1));
}

extern "C" int ApplicationMain(void)
{
	const char *sArguments = GetArguments();
	char sWord[STRESS_PATH_SIZE] = "";
	NextArgument(&sArguments, sWord, sizeof(sWord));
	if(strcmpi(sWord, "worker") == 0 || strcmpi(sWord, "leakworker") == 0 || strcmpi(sWord, "fuzzer") == 0)
	{
		return RunPart(sWord, sArguments);
	}

	printf("\n"); //The shell leaves the cursor after the command.
	char sDirectory[STRESS_PATH_SIZE], sBank[STRESS_PATH_SIZE];
	AppSettings::GetPath("SQLStress", "", sDirectory);
	const uint uLength = strlen(sDirectory);
	if(uLength > 0 && sDirectory[uLength - 1] == '\\')
	{
		sDirectory[uLength - 1] = 0;
	}
	FileSystem::CreateDirectory(sDirectory);
	snprintf(sBank, sizeof(sBank), "%s\\Bank.db", sDirectory);

	const uint uStart = GetTickCount();
	if(strcmpi(sWord, "bank") == 0)
	{
		const uint uSeconds = NumberArgument(&sArguments, STRESS_DEFAULT_SECONDS);
		const uint uProcesses = NumberArgument(&sArguments, 3);
		const uint uThreads = NumberArgument(&sArguments, 3);
		TestBank(sDirectory, uProcesses, uThreads, uSeconds, HasFlag(sArguments, "kill"), HasFlag(sArguments, "shared"),
			HasFlag(sArguments, "keep"));
	}
	else if(strcmpi(sWord, "verify") == 0)
	{
		Verify(sBank);
	}
	else if(strcmpi(sWord, "speed") == 0)
	{
		TestSpeed(sDirectory);
	}
	else if(strcmpi(sWord, "leaks") == 0)
	{
		TestLeaks(sDirectory);
	}
	else if(strcmpi(sWord, "fuzz") == 0)
	{
		TestFuzz(NumberArgument(&sArguments, STRESS_DEFAULT_SECONDS));
	}
	else if(strcmpi(sWord, "full") == 0)
	{
		if(!DirectoryArgument(&sArguments, sWord, sizeof(sWord)))
		{
			printf("SQLStress full <directory>\n");
			return 1;
		}
		TestFull(sWord);
	}
	else if(strcmpi(sWord, "large") == 0)
	{
		if(!DirectoryArgument(&sArguments, sWord, sizeof(sWord)))
		{
			printf("SQLStress large <directory> <MB>\n");
			return 1;
		}
		TestLarge(sWord, NumberArgument(&sArguments, 5 * 1024));
	}
	else{
		const uint uSeconds = sWord[0] ? (uint)atoi(sWord) : STRESS_DEFAULT_SECONDS;
		TestSpeed(sDirectory);
		TestBank(sDirectory, 3, 3, uSeconds, false, false, false);
		TestBank(sDirectory, 2, 4, uSeconds / 2, false, true, false);
		TestBank(sDirectory, 4, 2, uSeconds, true, false, false);
		TestLeaks(sDirectory);
		TestFuzz(uSeconds);
		DeleteDatabase(sBank);
	}
	printf("%d checks passed, %d failed, in %u s.\n", gPassed, gFailed, (GetTickCount() - uStart) / 1000);
	return gFailed ? 1 : 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
