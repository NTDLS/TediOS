////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SQLSTRESS_TESTS_CPP_
#define _SQLSTRESS_TESTS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The tests of SQLStress, see Entry.cpp. Several run parts of themselves in other processes: a crash there must not end
        the test, and killing them is part of it.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Stress.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define BANK_MAX_PROCESSES	8
#define BANK_CHECK_EVERY	500		//Milliseconds between the checks of TestBank().
#define BANK_KILL_EVERY		2500	//On average, with bKill.
#define BANK_ID_STEP		10		//Worker ids of a process: first, first + 1, ...
#define BANK_EXIT_TIME		60000	//That the workers get to finish after their time.
#define LEAK_ROUNDS			100
#define LEAK_WARMUP			20
#define LEAK_PROCESS_SLACK	(512 * 1024)	//Bytes that the heap of a process may grow after the warm-up.
#define LEAK_SYSTEM_SLACK	(1024 * 1024)	//Bytes of the kernel, for each run of the leak process.
#define LEAK_RUNS			3
#define FUZZ_STEPS			100000	//Of the SQLite VM, then a statement is stopped.
#define FUZZ_MAX_LENGTH		1000000	//Of a value.
#define FUZZ_ROWS			200
#define FUZZ_CHECK_EVERY	500		//Rounds, then PRAGMA integrity_check.
#define FUZZ_CORRUPT_EVERY	3000	//Milliseconds between damaged files.
#define FULL_FILLER			(4 * 1024 * 1024)	//Bytes that are freed when the disk is full.
#define FULL_ROW			60000
#define LARGE_ROW			60000	//Bytes of a row of TestLarge(): overflow pages.
#define LARGE_BATCH			100		//Rows in a transaction.
#define LARGE_READS			400
#define LARGE_CHANGES		100
#define SPEED_TIME			3000	//Milliseconds of each measurement.
#define SPEED_BULK			(16 * 1024 * 1024)

//A statement that is built in pieces.
struct SQLTEXT {
	char s[4096];
	uint uLength;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool Exists(const char *sPath)
{
	SYSFILEINFO Info;
	return FileSystem::GetFileInfo(sPath, &Info);
}

static ui64 SizeOf(const char *sPath)
{
	SYSFILEINFO Info;
	return FileSystem::GetFileInfo(sPath, &Info) ? Info.uSize : 0;
}

//The bytes of the heap and stack of this process, from the kernel.
static ui64 ProcessMemory(void)
{
	static PROCESSINFO Processes[64];
	const uint uId = GetProcessId();
	const uint uCount = ListProcesses(Processes, 64);
	for(uint u = 0; u < uCount && u < 64; u++)
	{
		if(Processes[u].uId == uId)
		{
			return Processes[u].uMemory;
		}
	}
	return 0;
}

//"PRAGMA x.integrity_check" must say ok.
static void CheckIntegrity(sqlite3 *pDb, const char *sSchema)
{
	char sSql[64], sResult[256];
	snprintf(sSql, sizeof(sSql), "PRAGMA %s.integrity_check", sSchema);
	const bool bRead = QueryText(pDb, sSql, sResult, sizeof(sResult));
	Check(bRead && strcmp(sResult, "ok") == 0, "%s: %s", sSql, bRead ? sResult : sqlite3_errmsg(pDb));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

struct WORKERPROCESS {
	uint uId;				//Of the process, 0 when it ended.
	uint uThreads;
	bool bKilled;
};

//Starts "sqlstress worker" for the ids from uFirstId on. False if it did not start.
static bool StartWorker(WORKERPROCESS *pWorker, const char *sPath, uint uFirstId, uint uThreads, uint uSeconds, bool bShared)
{
	char sArguments[STRESS_PATH_SIZE + 64];
	snprintf(sArguments, sizeof(sArguments), "worker \"%s\" %u %u %u %s", sPath, uFirstId, uThreads, uSeconds, bShared ? "shared" : "own");
	memset(pWorker, 0, sizeof(WORKERPROCESS));
	const uint uResult = StartApplication(GetApplicationPath(), sArguments, &pWorker->uId);
	Check(uResult == PROCESS_EXITED, "Starting a worker: %s", StartErrorText(uResult));
	pWorker->uThreads = uThreads;
	return uResult == PROCESS_EXITED;
}

//Displays the first rows of the table errors.
static void ShowErrors(sqlite3 *pDb)
{
	sqlite3_stmt *pStatement = NULL;
	if(sqlite3_prepare_v2(pDb, "SELECT worker, what FROM errors LIMIT 10", -1, &pStatement, NULL) == SQLITE_OK)
	{
		while(sqlite3_step(pStatement) == SQLITE_ROW)
		{
			printf("    worker %d: %s\n", sqlite3_column_int(pStatement, 0), sqlite3_column_text(pStatement, 1));
		}
	}
	sqlite3_finalize(pStatement);
}

//Processes with threads that change the bank at the same time, while this one checks it. With bKill, it kills a worker
//	process every few seconds and starts another one: the next connection has to roll back what the killed one left.
void TestBank(const char *sDirectory, uint uProcesses, uint uThreads, uint uSeconds, bool bKill, bool bShared, bool bKeep)
{
	char sPath[STRESS_PATH_SIZE], sAux[STRESS_PATH_SIZE], sJournal[STRESS_PATH_SIZE + 8], sAuxJournal[STRESS_PATH_SIZE + 8];
	snprintf(sPath, sizeof(sPath), "%s\\Bank.db", sDirectory);
	AuxPath(sPath, sAux);
	snprintf(sJournal, sizeof(sJournal), "%s-journal", sPath);
	snprintf(sAuxJournal, sizeof(sAuxJournal), "%s-journal", sAux);
	uProcesses = (uProcesses > BANK_MAX_PROCESSES) ? BANK_MAX_PROCESSES : (uProcesses ? uProcesses : 1);
	printf("The bank: %u processes with %u threads, %u seconds%s%s\n", uProcesses, uThreads, uSeconds,
		bKill ? ", killing processes" : "", bShared ? ", two threads share a connection" : "");
	if(!(bKeep && Exists(sPath)))
	{
		if(!CreateBank(sPath))
		{
			Check(false, "Making the bank");
			return;
		}
	}
	sqlite3 *pDb = OpenBank(sPath);
	if(!pDb)
	{
		Check(false, "Opening the bank");
		return;
	}
	const sqlite3_int64 iStatsBefore = QueryNumber(pDb, "SELECT count(*) FROM stats");
	const sqlite3_int64 iErrorsBefore = QueryNumber(pDb, "SELECT count(*) FROM errors");

	WORKERPROCESS Workers[BANK_MAX_PROCESSES];
	uint uNextId = 1 + (uint)QueryNumber(pDb, "SELECT coalesce(max(id), 0) FROM worker");
	for(uint u = 0; u < uProcesses; u++)
	{
		StartWorker(&Workers[u], sPath, uNextId, uThreads, uSeconds, bShared);
		uNextId += BANK_ID_STEP;
	}

	const uint uStart = GetTickCount();
	const uint uEnd = uStart + uSeconds * 1000;
	uint uRandom = uStart | 1;
	uint uNextKill = uStart + BANK_KILL_EVERY / 2 + Random(&uRandom) % BANK_KILL_EVERY;
	uint uChecks = 0, uBusy = 0, uWrong = 0, uKills = 0, uStartedThreads = 0, uKilledThreads = 0;
	for(uint u = 0; u < uProcesses; u++)
	{
		uStartedThreads += Workers[u].uId ? Workers[u].uThreads : 0;
	}
	while((int)(GetTickCount() - uEnd) < 0 && !Keyboard::KillCommand())
	{
		Sleep(BANK_CHECK_EVERY);
		char sProblem[160];
		const int iBank = CheckBank(pDb, sProblem, sizeof(sProblem));
		uChecks++;
		if(iBank == BANK_BUSY)
		{
			uBusy++;
		}
		else if(iBank != BANK_OK)
		{
			uWrong++;
			Check(false, "The bank while the workers run: %s", sProblem);
		}
		//Not near the end: a worker may be writing what it did then, which the test expects of all that were not killed.
		if(bKill && (int)(GetTickCount() - uNextKill) >= 0 && (int)(uEnd - GetTickCount()) > 3000)
		{
			uNextKill = GetTickCount() + BANK_KILL_EVERY / 2 + Random(&uRandom) % BANK_KILL_EVERY;
			WORKERPROCESS *pVictim = &Workers[Random(&uRandom) % uProcesses];
			if(pVictim->uId && KillProcess(pVictim->uId))
			{
				uKills++;
				uKilledThreads += pVictim->uThreads;
				const uint uLeft = (uEnd - GetTickCount()) / 1000;
				if(uLeft >= 2)
				{
					StartWorker(pVictim, sPath, uNextId, uThreads, uLeft, bShared);
					uNextId += BANK_ID_STEP;
					uStartedThreads += pVictim->uId ? uThreads : 0;
				}
				else{
					pVictim->uId = 0;
				}
			}
		}
	}

	for(uint u = 0; u < uProcesses; u++)
	{
		if(Workers[u].uId)
		{
			int iExitCode = -1;
			const uint uResult = WaitProcess(Workers[u].uId, BANK_EXIT_TIME, &iExitCode);
			//A process that exited is gone, and its exit code with it: the table stats tells what it did.
			Check(uResult == PROCESS_NOT_FOUND || (uResult == PROCESS_EXITED && iExitCode == 0), "A worker process: %s, exit code %d",
				(uResult == PROCESS_RUNNING) ? "still running" : StartErrorText(uResult), iExitCode);
			if(uResult == PROCESS_RUNNING)
			{
				KillProcess(Workers[u].uId);
			}
		}
	}
	const uint uTime = GetTickCount() - uStart;

	char sProblem[160];
	const int iBank = CheckBank(pDb, sProblem, sizeof(sProblem));
	Check(iBank == BANK_OK, "The bank at the end: %s", sProblem);
	CheckIntegrity(pDb, "main");
	CheckIntegrity(pDb, "aux");
	const sqlite3_int64 iErrors = QueryNumber(pDb, "SELECT count(*) FROM errors") - iErrorsBefore;
	Check(iErrors == 0, "The workers had %lld errors", iErrors);
	if(iErrors)
	{
		ShowErrors(pDb);
	}
	const sqlite3_int64 iStats = QueryNumber(pDb, "SELECT count(*) FROM stats") - iStatsBefore;
	Check(iStats == (sqlite3_int64)(uStartedThreads - uKilledThreads), "%lld workers ended, not %u", iStats, uStartedThreads - uKilledThreads);

	char sSql[400];
	snprintf(sSql, sizeof(sSql), "SELECT sum(transactions) || ' transactions, ' || sum(busy) || ' busy, ' || sum(deadlocks) || ' deadlocks, '"
		" || sum(rollbacks) || ' rollbacks, longest ' || max(maxtime) || ' ms' FROM (SELECT * FROM stats LIMIT -1 OFFSET %lld)", iStatsBefore);
	char sTotals[160] = "";
	QueryText(pDb, sSql, sTotals, sizeof(sTotals));
	snprintf(sSql, sizeof(sSql), "SELECT sum(transactions) FROM (SELECT * FROM stats LIMIT -1 OFFSET %lld)", iStatsBefore);
	const sqlite3_int64 iTransactions = QueryNumber(pDb, sSql);
	printf("  %s, %lld per second of the workers that ended.\n", sTotals, uTime ? iTransactions * 1000 / uTime : 0);
	printf("  %u checks while they ran, %u busy, %u wrong. %u processes killed. History has %lld rows, the file %llu KB.\n",
		uChecks, uBusy, uWrong, uKills, QueryNumber(pDb, "SELECT count(*) FROM history"), SizeOf(sPath) / 1024);
	sqlite3_close(pDb);
	Check(!Exists(sJournal) && !Exists(sAuxJournal), "A journal is left after all connections closed");
}

//Transactions per second of one connection that changes one row, with each kind of journal, and of reads. For seeing what
//	makes commits slow.
void TestSpeed(const char *sDirectory)
{
	char sPath[STRESS_PATH_SIZE];
	snprintf(sPath, sizeof(sPath), "%s\\Speed.db", sDirectory);
	static const char *sModes[] = { "PRAGMA journal_mode = DELETE", "PRAGMA journal_mode = TRUNCATE", "PRAGMA journal_mode = PERSIST",
		"PRAGMA journal_mode = MEMORY", "PRAGMA journal_mode = OFF" };
	printf("Speed: one row changed in a transaction, for %u ms each\n", SPEED_TIME);
	for(uint uMode = 0; uMode < sizeof(sModes) / sizeof(sModes[0]); uMode++)
	{
		DeleteDatabase(sPath);
		sqlite3 *pDb = NULL;
		sqlite3_open(sPath, &pDb);
		Exec(pDb, sModes[uMode]);
		Exec(pDb, "CREATE TABLE c(n INTEGER); INSERT INTO c VALUES (0)");
		uint uCount = 0;
		const uint uStart = GetTickCount();
		while(GetTickCount() - uStart < SPEED_TIME && Exec(pDb, "UPDATE c SET n = n + 1") == SQLITE_OK)
		{
			uCount++;
		}
		const uint uTime = GetTickCount() - uStart;
		Check(QueryNumber(pDb, "SELECT n FROM c") == uCount, "%s: the count is wrong", sModes[uMode]);
		printf("  %s: %u per second\n", sModes[uMode] + 7, uTime ? uCount * 1000 / uTime : 0);
		if(uMode == 0)
		{
			uCount = 0;
			const uint uReadStart = GetTickCount();
			while(GetTickCount() - uReadStart < SPEED_TIME && QueryNumber(pDb, "SELECT n FROM c") >= 0)
			{
				uCount++;
			}
			printf("  Reads, each a transaction: %u per second\n", uCount * 1000 / (GetTickCount() - uReadStart));
		}
		sqlite3_close(pDb);
	}

	//The file system alone: SPEED_BULK bytes in pieces of a page, and in large pieces, to a new file and over it again.
	static const uint Pieces[] = { 4096, 1024 * 1024 };
	static byte Piece[1024 * 1024];
	for(uint u = 0; u < sizeof(Pieces) / sizeof(Pieces[0]); u++)
	{
		for(uint uOver = 0; uOver < 2; uOver++)
		{
			File Bulk(sPath, uOver ? FILE_WRITE : (FILE_WRITE | FILE_CREATE | FILE_TRUNCATE));
			const uint uStart = GetTickCount();
			uint uWritten = 0;
			while(Bulk.IsOpen() && uWritten < SPEED_BULK && Bulk.Write(Piece, Pieces[u]) == Pieces[u])
			{
				uWritten += Pieces[u];
			}
			const uint uTime = GetTickCount() - uStart;
			Check(uWritten == SPEED_BULK, "Writing %s", sPath);
			printf("  A file, %u MB in pieces of %u KB, %s: %u KB/s\n", SPEED_BULK >> 20, Pieces[u] / 1024, uOver ? "over it" : "new",
				uTime ? (uint)(((ui64)uWritten / 1024) * 1000 / uTime) : 0);
		}
		FileSystem::DeleteFile(sPath);
	}

	//Much at once: a transaction of SPEED_BULK bytes, with small pages and with the largest ones.
	static const uint PageSizes[] = { 4096, 65536 };
	for(uint u = 0; u < sizeof(PageSizes) / sizeof(PageSizes[0]); u++)
	{
		DeleteDatabase(sPath);
		sqlite3 *pDb = NULL;
		sqlite3_open(sPath, &pDb);
		char sSql[200];
		snprintf(sSql, sizeof(sSql), "PRAGMA page_size = %u; CREATE TABLE b(data BLOB)", PageSizes[u]);
		Exec(pDb, sSql);
		snprintf(sSql, sizeof(sSql), "WITH RECURSIVE n(i) AS (SELECT 1 UNION ALL SELECT i + 1 FROM n WHERE i < %u)"
			" INSERT INTO b SELECT randomblob(%u) FROM n", SPEED_BULK / 60000, 60000);
		const uint uStart = GetTickCount();
		const int iResult = Exec(pDb, sSql);
		const uint uTime = GetTickCount() - uStart;
		Check(iResult == SQLITE_OK, "Writing %u MB: %s", SPEED_BULK >> 20, sqlite3_errmsg(pDb));
		printf("  %u MB in one transaction, pages of %u bytes: %u ms, %u KB/s\n", SPEED_BULK >> 20, PageSizes[u], uTime,
			uTime ? (uint)(((ui64)SPEED_BULK / 1024) * 1000 / uTime) : 0);
		sqlite3_close(pDb);
	}
	DeleteDatabase(sPath);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//"sqlstress verify": after a power cut, the bank must be whole, and the sums must agree.
int Verify(const char *sPath)
{
	//A journal that is left means that the power went out in the middle of a transaction, which opening undoes.
	char sJournal[STRESS_PATH_SIZE + 16], sAux[STRESS_PATH_SIZE];
	AuxPath(sPath, sAux);
	snprintf(sJournal, sizeof(sJournal), "%s-journal", sPath);
	const bool bJournal = Exists(sJournal);
	snprintf(sJournal, sizeof(sJournal), "%s-journal", sAux);
	const bool bAuxJournal = Exists(sJournal);
	sqlite3 *pDb = OpenBank(sPath);
	if(!pDb)
	{
		Check(false, "Opening the bank");
		return 1;
	}
	char sProblem[160];
	const int iBank = CheckBank(pDb, sProblem, sizeof(sProblem));
	Check(iBank == BANK_OK, "The bank: %s", sProblem);
	CheckIntegrity(pDb, "main");
	CheckIntegrity(pDb, "aux");
	printf("History has %lld rows. A journal was left of %s.\n", QueryNumber(pDb, "SELECT count(*) FROM history"),
		(bJournal && bAuxJournal) ? "both files" : bJournal ? "the bank" : bAuxJournal ? "aux" : "neither file");
	sqlite3_close(pDb);
	return gFailed ? 1 : 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//One round of things that allocate: a connection, statements, errors, a busy lock, blob I/O and a backup.
static bool LeakRound(const char *sPath)
{
	sqlite3 *pDb = OpenBank(sPath);
	sqlite3 *pOther = OpenBank(sPath);
	sqlite3 *pMemory = NULL;
	if(!pDb || !pOther || sqlite3_open(":memory:", &pMemory) != SQLITE_OK)
	{
		sqlite3_close(pDb);
		sqlite3_close(pOther);
		sqlite3_close(pMemory);
		return false;
	}
	bool bWorked = Exec(pDb, "BEGIN IMMEDIATE; UPDATE account SET balance = balance - 1 WHERE id = 1;"
		"UPDATE account SET balance = balance + 1 WHERE id = 2; COMMIT") == SQLITE_OK;
	bWorked &= Exec(pDb, "SELECT nothing FROM nowhere") == SQLITE_ERROR;
	bWorked &= Exec(pDb, "INSERT INTO account VALUES (1, 0)") == SQLITE_CONSTRAINT;
	bWorked &= Exec(pDb, "CREATE TEMP TABLE x AS SELECT * FROM account ORDER BY balance DESC; DROP TABLE x") == SQLITE_OK;

	//The other connection can not write now.
	sqlite3_busy_timeout(pOther, 0);
	bWorked &= Exec(pDb, "BEGIN IMMEDIATE") == SQLITE_OK;
	bWorked &= Exec(pOther, "BEGIN IMMEDIATE") == SQLITE_BUSY;
	bWorked &= Exec(pDb, "COMMIT") == SQLITE_OK;

	sqlite3_blob *pBlob = NULL;
	Exec(pDb, "INSERT INTO scratch(id, worker, data) VALUES (1, 0, zeroblob(5000)) ON CONFLICT DO NOTHING");
	if(sqlite3_blob_open(pDb, "main", "scratch", "data", 1, 1, &pBlob) == SQLITE_OK)
	{
		char Bytes[100];
		memset(Bytes, 'x', sizeof(Bytes));
		bWorked &= sqlite3_blob_write(pBlob, Bytes, sizeof(Bytes), 1000) == SQLITE_OK;
		bWorked &= sqlite3_blob_read(pBlob, Bytes, sizeof(Bytes), 2000) == SQLITE_OK;
	}
	else{
		bWorked = false;
	}
	sqlite3_blob_close(pBlob);

	sqlite3_backup *pBackup = sqlite3_backup_init(pMemory, "main", pDb, "main");
	bWorked &= pBackup && sqlite3_backup_step(pBackup, -1) == SQLITE_DONE;
	sqlite3_backup_finish(pBackup);
	bWorked &= QueryNumber(pMemory, "SELECT count(*) FROM account") == BANK_ACCOUNTS;

	sqlite3_stmt *pStatement = NULL;
	for(int i = 0; i < 20; i++)
	{
		sqlite3_prepare_v2(pDb, "SELECT * FROM account WHERE id > ? ORDER BY balance", -1, &pStatement, NULL);
		sqlite3_bind_int(pStatement, 1, i);
		sqlite3_step(pStatement); //Left in the middle: finalize must free it.
		sqlite3_finalize(pStatement);
	}
	bWorked &= sqlite3_close(pDb) == SQLITE_OK;
	bWorked &= sqlite3_close(pOther) == SQLITE_OK;
	bWorked &= sqlite3_close(pMemory) == SQLITE_OK;
	return bWorked;
}

//"sqlstress leaks": rounds of LeakRound(). After a warm-up, SQLite must have as much memory as before, and the heap may
//	hardly grow. SQLITE_CONFIG_MEMSTATUS has to be set before SQLite starts: this runs in a process of its own.
int Leaks(const char *sPath)
{
	//The library may have started SQLite already.
	sqlite3_shutdown();
	if(sqlite3_config(SQLITE_CONFIG_MEMSTATUS, 1) != SQLITE_OK || sqlite3_initialize() != SQLITE_OK)
	{
		printf("SQLite does not count its memory.\n");
		return 1;
	}
	for(uint u = 0; u < LEAK_WARMUP; u++)
	{
		if(!LeakRound(sPath))
		{
			printf("A round of the leak test failed.\n");
			return 1;
		}
	}
	const sqlite3_int64 iSQLite = sqlite3_memory_used();
	const ui64 uProcess = ProcessMemory();
	uint uFailedRounds = 0;
	for(uint u = 0; u < LEAK_ROUNDS; u++)
	{
		uFailedRounds += !LeakRound(sPath);
	}
	const sqlite3_int64 iSQLiteAfter = sqlite3_memory_used();
	const ui64 uProcessAfter = ProcessMemory();
	//With every connection closed, SQLite has nothing left: the most it had shows that it counts.
	const sqlite3_int64 iMost = sqlite3_memory_highwater(0);
	printf("  SQLite: %lld bytes before, %lld after, at most %lld KB. The process: %llu KB before, %llu KB after. %u rounds failed.\n",
		iSQLite, iSQLiteAfter, iMost / 1024, uProcess / 1024, uProcessAfter / 1024, uFailedRounds);
	return (iMost > 0 && iSQLiteAfter == iSQLite && uProcessAfter <= uProcess + LEAK_PROCESS_SLACK && uFailedRounds == 0) ? 0 : 1;
}

//Runs Leaks() in processes. After the first, the memory that the kernel uses must hardly grow: open files and locks of
//	connections that are closed must be gone.
void TestLeaks(const char *sDirectory)
{
	char sPath[STRESS_PATH_SIZE], sArguments[STRESS_PATH_SIZE + 16];
	snprintf(sPath, sizeof(sPath), "%s\\Leaks.db", sDirectory);
	snprintf(sArguments, sizeof(sArguments), "leakworker \"%s\"", sPath);
	printf("Leaks: %u runs of %u rounds\n", LEAK_RUNS + 1, LEAK_ROUNDS);
	if(!CreateBank(sPath))
	{
		Check(false, "Making the database of the leak test");
		return;
	}
	SYSMEMORYINFO Before, After;
	for(uint u = 0; u <= LEAK_RUNS; u++)
	{
		if(u == 1)
		{
			GetMemoryInfo(&Before);
		}
		int iExitCode = -1;
		const uint uResult = RunApplication(GetApplicationPath(), sArguments, &iExitCode);
		Check(uResult == PROCESS_EXITED && iExitCode == 0, "The leak process: %s, exit code %d",
			(uResult == PROCESS_EXITED) ? "exited" : StartErrorText(uResult), iExitCode);
	}
	GetMemoryInfo(&After);
	const sqlite3_int64 iGrowth = (sqlite3_int64)After.Status.uBytesUsed - (sqlite3_int64)Before.Status.uBytesUsed;
	printf("  The system used %llu KB before, %llu KB after.\n", Before.Status.uBytesUsed / 1024, After.Status.uBytesUsed / 1024);
	Check(iGrowth <= (sqlite3_int64)LEAK_SYSTEM_SLACK * LEAK_RUNS, "The system has %lld KB more after the leak processes", iGrowth / 1024);
	DeleteDatabase(sPath);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void Add(SQLTEXT *pText, const char *sFormat, ...) __attribute__((format(printf, 2, 3)));

//Adds to the statement, cut off when it is full.
static void Add(SQLTEXT *pText, const char *sFormat, ...)
{
	if(pText->uLength >= sizeof(pText->s) - 1)
	{
		return;
	}
	va_list Arguments;
	va_start(Arguments, sFormat);
	const int iLength = vsnprintf(pText->s + pText->uLength, sizeof(pText->s) - pText->uLength, sFormat, Arguments);
	va_end(Arguments);
	if(iLength > 0)
	{
		pText->uLength += (uint)iLength;
		pText->uLength = (pText->uLength > sizeof(pText->s) - 1) ? sizeof(pText->s) - 1 : pText->uLength;
	}
}

static const char *Pick(const char **pList, uint uCount, uint *pRandom)
{
	return pList[Random(pRandom) % uCount];
}

#define PICK(List) Pick(List, sizeof(List) / sizeof(List[0]), pRandom)

static const char *sLiterals[] = {
	"0", "1", "-1", "2", "NULL", "9223372036854775807", "-9223372036854775808", "9223372036854775808", "1e308", "-1e308", "1e309",
	"4.9e-324", "0.1", "1.5", "-0.0", "3.14159265358979", "'abc'", "''", "'10'", "' 12 '", "'1e3'", "'0x10'", "X'00FF'", "X''",
	"'%'", "'_'", "'2026-12-20 13:45:00'", "'2000-02-29'", "'2000-02-30'", "'{\"a\":[1,2,{\"b\":null}]}'", "'[1,2'", "'\xC3\xA9t\xC3\xA9'",
	"'a''b'", "char(0)", "zeroblob(3)", "123456789012", "-2147483648", "4294967296", "1.0e-10", "'NaN'", "'inf'"
};
static const char *sColumns[] = { "a", "b", "c", "d", "e", "rowid" };
static const char *sBinary[] = {
	"+", "-", "*", "/", "%", "||", "=", "==", "<>", "!=", "<", "<=", ">", ">=", "AND", "OR", "IS", "IS NOT", "LIKE", "GLOB", "<<", ">>",
	"&", "|", "->>", "COLLATE NOCASE ="
};
static const char *sUnary[] = { "-", "+", "NOT ", "~" };
static const char *sFunctions1[] = {
	"abs", "length", "lower", "upper", "typeof", "hex", "quote", "unicode", "char", "trim", "ltrim", "round", "sqrt", "ceil", "floor",
	"log", "exp", "sin", "date", "time", "julianday", "unixepoch", "json_valid", "json_type", "json_quote", "soundex", "likely",
	"zeroblob", "sign", "octet_length", "unhex", "total_changes() + ", "-"
};
static const char *sFunctions2[] = {
	"substr", "round", "coalesce", "ifnull", "nullif", "instr", "pow", "mod", "atan2", "max", "min", "printf('%d|%s|%.3f|%x|%q|%e', ",
	"strftime('%Y-%m-%d %H:%M:%f %j %w %s', ", "json_extract", "glob", "like", "trim", "format('%5.2f %-8s', ", "datetime"
};
static const char *sCasts[] = { "INTEGER", "REAL", "TEXT", "BLOB", "NUMERIC" };

//A random expression over the columns of t.
static void Expression(SQLTEXT *pText, uint *pRandom, uint uDepth)
{
	const uint uKind = (uDepth == 0) ? Random(pRandom) % 2 : Random(pRandom) % 13;
	switch(uKind)
	{
		case 0: Add(pText, "%s", PICK(sLiterals)); return;
		case 1: Add(pText, "%s", PICK(sColumns)); return;
		case 2: case 3:
			Add(pText, "(");
			Expression(pText, pRandom, uDepth - 1);
			Add(pText, " %s ", PICK(sBinary));
			Expression(pText, pRandom, uDepth - 1);
			Add(pText, ")");
			return;
		case 4:
			Add(pText, "(%s", PICK(sUnary));
			Expression(pText, pRandom, uDepth - 1);
			Add(pText, ")");
			return;
		case 5:
		{
			const char *sFunction = PICK(sFunctions1);
			const bool bOpen = sFunction[strlen(sFunction) - 1] == ' ' || sFunction[0] == '-';
			Add(pText, bOpen ? "(%s(" : "%s(", sFunction);
			Expression(pText, pRandom, uDepth - 1);
			Add(pText, bOpen ? "))" : ")");
			return;
		}
		case 6:
		{
			const char *sFunction = PICK(sFunctions2);
			const bool bOpen = sFunction[strlen(sFunction) - 1] == ' ';
			Add(pText, bOpen ? "%s" : "%s(", sFunction);
			Expression(pText, pRandom, uDepth - 1);
			Add(pText, ", ");
			Expression(pText, pRandom, uDepth - 1);
			if(Random(pRandom) & 1)
			{
				Add(pText, ", ");
				Expression(pText, pRandom, uDepth - 1);
			}
			Add(pText, ")");
			return;
		}
		case 7:
			Add(pText, "CAST(");
			Expression(pText, pRandom, uDepth - 1);
			Add(pText, " AS %s)", PICK(sCasts));
			return;
		case 8:
			Add(pText, "CASE WHEN ");
			Expression(pText, pRandom, uDepth - 1);
			Add(pText, " THEN ");
			Expression(pText, pRandom, uDepth - 1);
			Add(pText, " ELSE ");
			Expression(pText, pRandom, uDepth - 1);
			Add(pText, " END");
			return;
		case 9:
			Add(pText, "(");
			Expression(pText, pRandom, uDepth - 1);
			Add(pText, (Random(pRandom) & 1) ? " BETWEEN " : " NOT BETWEEN ");
			Expression(pText, pRandom, uDepth - 1);
			Add(pText, " AND ");
			Expression(pText, pRandom, uDepth - 1);
			Add(pText, ")");
			return;
		case 10:
			Add(pText, "(");
			Expression(pText, pRandom, uDepth - 1);
			Add(pText, " IN (");
			Expression(pText, pRandom, uDepth - 1);
			Add(pText, ", ");
			Expression(pText, pRandom, uDepth - 1);
			Add(pText, "))");
			return;
		case 11:
			Add(pText, "(SELECT %s(%s) FROM t AS s WHERE ", (Random(pRandom) & 1) ? "max" : "count", PICK(sColumns));
			Expression(pText, pRandom, uDepth - 1);
			Add(pText, ")");
			return;
		default:
			Add(pText, "(%s (SELECT 1 FROM t AS s WHERE s.a = t.%s))", (Random(pRandom) & 1) ? "EXISTS" : "NOT EXISTS", PICK(sColumns));
			return;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

struct FUZZSTATE {
	uint uSteps;		//Calls of the progress handler for this statement.
	uint uStatements;
	uint uErrors;		//Statements that SQLite refused, which is fine.
	uint uStopped;		//That took too long.
	uint uTLP;			//Expressions checked with TLP.
};

//Stops a statement that runs too long, like an endless recursion.
static int Progress(void *pArgument)
{
	FUZZSTATE *pState = (FUZZSTATE *)pArgument;
	return (++pState->uSteps > FUZZ_STEPS / 100) ? 1 : 0;
}

//Runs a statement of the fuzzer, and counts how it went.
static int FuzzExec(sqlite3 *pDb, FUZZSTATE *pState, const char *sSql)
{
	pState->uSteps = 0;
	pState->uStatements++;
	const int iResult = Exec(pDb, sSql);
	pState->uErrors += (iResult != SQLITE_OK);
	pState->uStopped += (iResult == SQLITE_INTERRUPT);
	return iResult;
}

//Like QueryNumber(), but -1 on an error, for counting.
static sqlite3_int64 FuzzCount(sqlite3 *pDb, FUZZSTATE *pState, const char *sSql)
{
	pState->uSteps = 0;
	pState->uStatements++;
	sqlite3_stmt *pStatement = NULL;
	sqlite3_int64 iCount = -1;
	if(sqlite3_prepare_v2(pDb, sSql, -1, &pStatement, NULL) == SQLITE_OK && sqlite3_step(pStatement) == SQLITE_ROW)
	{
		iCount = sqlite3_column_int64(pStatement, 0);
	}
	sqlite3_finalize(pStatement);
	pState->uErrors += (iCount == -1);
	return iCount;
}

//The rows of t, with all kinds of values.
static void FuzzRows(sqlite3 *pDb, FUZZSTATE *pState, uint *pRandom, uint uCount)
{
	SQLTEXT Text;
	for(uint u = 0; u < uCount; u++)
	{
		Text.uLength = 0;
		Add(&Text, "INSERT INTO t(a, b, c, d, e) VALUES (");
		for(uint uColumn = 0; uColumn < 5; uColumn++)
		{
			Expression(&Text, pRandom, Random(pRandom) % 2);
			Add(&Text, uColumn < 4 ? ", " : ")");
		}
		FuzzExec(pDb, pState, Text.s);
	}
}

//Ternary logic partitioning: each row is where E is true, where NOT E is true, or where E is NULL. If the three counts do
//	not add up to all rows, SQLite or the C runtime under it computed something wrong.
static void FuzzTLP(sqlite3 *pDb, FUZZSTATE *pState, uint *pRandom)
{
	SQLTEXT Condition, Sql;
	Condition.uLength = 0;
	Expression(&Condition, pRandom, 1 + Random(pRandom) % 4);
	if(Condition.uLength > 1500)
	{
		return;
	}
	const sqlite3_int64 iAll = FuzzCount(pDb, pState, "SELECT count(*) FROM t");
	sqlite3_int64 Parts[3];
	static const char *sParts[3] = { "(%s)", "NOT (%s)", "(%s) IS NULL" };
	for(uint u = 0; u < 3; u++)
	{
		Sql.uLength = 0;
		Add(&Sql, "SELECT count(*) FROM t WHERE ");
		Add(&Sql, sParts[u], Condition.s);
		Parts[u] = FuzzCount(pDb, pState, Sql.s);
		if(Parts[u] < 0)
		{
			return;
		}
	}
	pState->uTLP++;
	Check(Parts[0] + Parts[1] + Parts[2] == iAll, "TLP: %lld + %lld + %lld rows, not %lld, for %s", Parts[0], Parts[1], Parts[2], iAll, Condition.s);
}

static const char *sTokens[] = {
	"SELECT", "FROM", "WHERE", "t", "a", "b", "(", ")", ",", "*", "1", "'x'", "NULL", "ORDER", "BY", "GROUP", "HAVING", "LIMIT", "JOIN",
	"ON", "UNION", "ALL", "WITH", "RECURSIVE", "AS", "INSERT", "INTO", "VALUES", "UPDATE", "SET", "=", "DELETE", "CREATE", "TABLE",
	"INDEX", "VIEW", "TRIGGER", "BEGIN", "END", "CASE", "WHEN", "THEN", "OVER", "PARTITION", "WINDOW", "ROWS", "RANGE", "PRECEDING",
	"FOLLOWING", "DISTINCT", "EXISTS", "IN", "NOT", "AND", "OR", "x", "?", "?1", ":v", "@v", "$v", "-", "+", "||", "->", "->>",
	"COLLATE", "NOCASE", "RETURNING", "UPSERT", "DO", "NOTHING", "CONFLICT", "PRAGMA", "f", "MATCH", "r", "ANALYZE", "REINDEX",
	"EXPLAIN", "QUERY", "PLAN", "SAVEPOINT", "RELEASE", "ROLLBACK", "COMMIT", "DROP", "ALTER", "RENAME", "COLUMN", "ADD", ";", "9e999",
	"X'", "'", "\"", "[", "]", "`", "/*", "--", "0x", "0xFFFFFFFFFFFFFFFFF", "1_000", "nth_value", "row_number()", "json_each", "iif"
};

//Statements of random words: the parser has to refuse them without crashing.
static void FuzzWords(sqlite3 *pDb, FUZZSTATE *pState, uint *pRandom)
{
	SQLTEXT Sql;
	Sql.uLength = 0;
	const uint uCount = 2 + Random(pRandom) % 14;
	for(uint u = 0; u < uCount; u++)
	{
		Add(&Sql, "%s ", PICK(sTokens));
	}
	FuzzExec(pDb, pState, Sql.s);
}

//A random statement that uses expressions: queries, changes, windows, recursion, full text search and r-trees.
static void FuzzStatement(sqlite3 *pDb, FUZZSTATE *pState, uint *pRandom)
{
	SQLTEXT Sql;
	Sql.uLength = 0;
	switch(Random(pRandom) % 9)
	{
		case 0:
			Add(&Sql, "SELECT ");
			Expression(&Sql, pRandom, 3);
			Add(&Sql, ", ");
			Expression(&Sql, pRandom, 2);
			Add(&Sql, " FROM t ORDER BY %u, %s LIMIT %u", 1 + Random(pRandom) % 2, PICK(sColumns), Random(pRandom) % 50);
			break;
		case 1:
			Add(&Sql, "UPDATE t SET %s = ", sColumns[1 + Random(pRandom) % 4]);
			Expression(&Sql, pRandom, 2);
			Add(&Sql, " WHERE ");
			Expression(&Sql, pRandom, 2);
			break;
		case 2:
			Add(&Sql, "DELETE FROM t WHERE rowid %% %u = 0 AND ", 3 + Random(pRandom) % 10);
			Expression(&Sql, pRandom, 2);
			break;
		case 3:
			Add(&Sql, "SELECT %s, sum(%s) OVER (PARTITION BY %s ORDER BY %s ROWS BETWEEN %u PRECEDING AND CURRENT ROW),"
				" row_number() OVER w, lag(", PICK(sColumns), PICK(sColumns), PICK(sColumns), PICK(sColumns), Random(pRandom) % 5);
			Expression(&Sql, pRandom, 2);
			Add(&Sql, ") OVER w FROM t WINDOW w AS (ORDER BY %s) LIMIT 30", PICK(sColumns));
			break;
		case 4:
			Add(&Sql, "WITH RECURSIVE n(i, v) AS (SELECT 1, ");
			Expression(&Sql, pRandom, 2);
			Add(&Sql, " UNION ALL SELECT i + 1, ");
			Expression(&Sql, pRandom, 1);
			Add(&Sql, " FROM n WHERE i < %u) SELECT count(*), max(v), group_concat(v) FROM n", Random(pRandom) % 300);
			break;
		case 5:
			Add(&Sql, "SELECT %s, count(*), avg(%s), total(%s), group_concat(DISTINCT %s) FROM t GROUP BY 1 HAVING ",
				PICK(sColumns), PICK(sColumns), PICK(sColumns), PICK(sColumns));
			Expression(&Sql, pRandom, 2);
			break;
		case 6:
			Add(&Sql, "SELECT rowid, snippet(f, 0, '[', ']', '...', 5), bm25(f) FROM f WHERE f MATCH '%s%s %s' ORDER BY rank",
				(Random(pRandom) & 1) ? "NEAR(" : "", PICK(sTokens), PICK(sTokens));
			break;
		case 7:
			Add(&Sql, "SELECT count(*) FROM r WHERE x0 >= %d AND x1 <= %d AND y0 >= %d", (int)(Random(pRandom) % 200) - 100,
				(int)(Random(pRandom) % 200), (int)(Random(pRandom) % 200) - 100);
			break;
		default:
			Add(&Sql, "INSERT INTO t(a, b, c, d, e) SELECT ");
			Expression(&Sql, pRandom, 2);
			Add(&Sql, ", b, c, ");
			Expression(&Sql, pRandom, 1);
			Add(&Sql, ", e FROM t WHERE ");
			Expression(&Sql, pRandom, 1);
			Add(&Sql, " LIMIT 5");
			break;
	}
	FuzzExec(pDb, pState, Sql.s);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Makes a database file with tables and indexes, damages it, and uses it: SQLite has to report the damage, not crash.
static void FuzzDamage(const char *sPath, FUZZSTATE *pState, uint *pRandom)
{
	DeleteDatabase(sPath);
	sqlite3 *pDb = NULL;
	if(sqlite3_open(sPath, &pDb) != SQLITE_OK)
	{
		Check(false, "Opening %s", sPath);
		sqlite3_close(pDb);
		return;
	}
	Exec(pDb, "BEGIN; CREATE TABLE t(a INTEGER PRIMARY KEY, b TEXT, c BLOB); CREATE INDEX tb ON t(b);"
		"CREATE TABLE u(x, y); CREATE INDEX ux ON u(x, y);"
		"WITH RECURSIVE n(i) AS (SELECT 1 UNION ALL SELECT i + 1 FROM n WHERE i < 400)"
		" INSERT INTO t SELECT i, printf('row %d', i), randomblob(i * 7 % 3000) FROM n;"
		"INSERT INTO u SELECT b, a FROM t; COMMIT");
	sqlite3_close(pDb);

	File Damaged;
	if(!Damaged.Open(sPath, FILE_READ | FILE_WRITE))
	{
		Check(false, "Opening %s to damage it", sPath);
		return;
	}
	const ui64 uSize = Damaged.Size();
	byte Bytes[512];
	switch(Random(pRandom) % 4)
	{
		case 0: //Single bytes.
			for(uint u = 1 + Random(pRandom) % 20; u > 0; u--)
			{
				Bytes[0] = (byte)Random(pRandom);
				Damaged.Seek(Random(pRandom) % uSize);
				Damaged.Write(Bytes, 1);
			}
			break;
		case 1: //Random bytes.
			for(uint u = 0; u < sizeof(Bytes); u++)
			{
				Bytes[u] = (byte)Random(pRandom);
			}
			Damaged.Seek(Random(pRandom) % uSize);
			Damaged.Write(Bytes, sizeof(Bytes));
			break;
		case 2: //Shorter.
			Damaged.SetSize(Random(pRandom) % uSize);
			break;
		default: //A page of zeros, but not the first one: SQLite does not even open that.
			memset(Bytes, 0, sizeof(Bytes));
			Damaged.Seek((uSize > 8192) ? (1 + Random(pRandom) % (uint)(uSize / 4096 - 1)) * 4096 : uSize / 2);
			Damaged.Write(Bytes, sizeof(Bytes));
			Damaged.Write(Bytes, sizeof(Bytes));
			break;
	}
	Damaged.Close();

	if(sqlite3_open(sPath, &pDb) == SQLITE_OK)
	{
		sqlite3_progress_handler(pDb, 100, Progress, pState);
		FuzzExec(pDb, pState, "PRAGMA integrity_check");
		FuzzExec(pDb, pState, "SELECT sum(length(c)), count(*), max(b) FROM t");
		FuzzExec(pDb, pState, "SELECT * FROM t WHERE b > 'row 2' ORDER BY b");
		FuzzExec(pDb, pState, "SELECT * FROM u, t WHERE u.y = t.a AND u.x LIKE 'row 1%'");
		FuzzExec(pDb, pState, "UPDATE t SET c = zeroblob(4000) WHERE a % 7 = 0");
		FuzzExec(pDb, pState, "DELETE FROM t WHERE a % 5 = 0");
		FuzzExec(pDb, pState, "INSERT INTO u SELECT x || 'x', y FROM u");
		FuzzExec(pDb, pState, "REINDEX");
	}
	sqlite3_close(pDb);
	DeleteDatabase(sPath);
}

//"sqlstress fuzzer": random statements and damaged files until the time is up. A crash ends the process, which the
//	test sees. The same seed does the same again.
int Fuzz(uint uSeconds, uint uSeed)
{
	char sPath[STRESS_PATH_SIZE];
	AppSettings::GetPath("SQLStress", "Fuzz.db", sPath);
	uint uRandom = uSeed | 1;
	uint *pRandom = &uRandom;
	FUZZSTATE State;
	memset(&State, 0, sizeof(State));

	sqlite3 *pDb = NULL;
	if(sqlite3_open(":memory:", &pDb) != SQLITE_OK)
	{
		return 1;
	}
	sqlite3_limit(pDb, SQLITE_LIMIT_LENGTH, FUZZ_MAX_LENGTH);
	sqlite3_progress_handler(pDb, 100, Progress, &State);
	Exec(pDb, "CREATE TABLE t(a INTEGER, b REAL, c TEXT, d BLOB, e); CREATE INDEX ta ON t(a, c); CREATE INDEX te ON t(e DESC);"
		"CREATE VIEW v AS SELECT a, c FROM t WHERE a > 0;"
		"CREATE VIRTUAL TABLE f USING fts5(x);"
		"CREATE VIRTUAL TABLE r USING rtree(id, x0, x1, y0, y1);"
		"INSERT INTO f(x) VALUES ('the quick brown fox'), ('SELECT FROM WHERE'), ('t a b x 1'), ('jumps over the lazy dog');"
		"WITH RECURSIVE n(i) AS (SELECT 1 UNION ALL SELECT i + 1 FROM n WHERE i < 300)"
		" INSERT INTO r SELECT i, i % 97 - 50, i % 97 - 40, i % 89 - 45, i % 89 - 30 FROM n;");
	FuzzRows(pDb, &State, pRandom, FUZZ_ROWS);

	const uint uEnd = GetTickCount() + uSeconds * 1000;
	uint uNextDamage = GetTickCount() + FUZZ_CORRUPT_EVERY;
	uint uDamaged = 0, uRounds = 0;
	while((int)(GetTickCount() - uEnd) < 0 && !Keyboard::KillCommand())
	{
		const uint uKind = Random(pRandom) % 10;
		if(uKind < 4)
		{
			FuzzTLP(pDb, &State, pRandom);
		}
		else if(uKind < 8)
		{
			FuzzStatement(pDb, &State, pRandom);
		}
		else{
			FuzzWords(pDb, &State, pRandom);
		}
		if(!sqlite3_get_autocommit(pDb))
		{
			Exec(pDb, "ROLLBACK");
		}
		if(QueryNumber(pDb, "SELECT count(*) FROM t") < FUZZ_ROWS / 2)
		{
			FuzzRows(pDb, &State, pRandom, FUZZ_ROWS / 2);
		}
		if(++uRounds % FUZZ_CHECK_EVERY == 0)
		{
			char sResult[256];
			State.uSteps = 0;
			sqlite3_progress_handler(pDb, 0, NULL, NULL);
			const bool bRead = QueryText(pDb, "PRAGMA integrity_check", sResult, sizeof(sResult));
			sqlite3_progress_handler(pDb, 100, Progress, &State);
			if(!bRead || strcmp(sResult, "ok") != 0)
			{
				Check(false, "Fuzzing, integrity_check: %s", bRead ? sResult : sqlite3_errmsg(pDb));
				break;
			}
		}
		if((int)(GetTickCount() - uNextDamage) >= 0)
		{
			FuzzDamage(sPath, &State, pRandom);
			uDamaged++;
			uNextDamage = GetTickCount() + FUZZ_CORRUPT_EVERY;
		}
	}
	printf("  Seed %u: %u statements, %u refused, %u stopped, %u TLP checks, %u damaged files.\n", uSeed, State.uStatements,
		State.uErrors, State.uStopped, State.uTLP, uDamaged);
	sqlite3_close(pDb);
	return gFailed ? 1 : 0;
}

//Runs Fuzz() in a process, which must not crash.
void TestFuzz(uint uSeconds)
{
	const uint uSeed = GetTickCount() * 2654435761u;
	char sArguments[48];
	snprintf(sArguments, sizeof(sArguments), "fuzzer %u %u", uSeconds, uSeed);
	printf("Fuzzing: %u seconds, seed %u\n", uSeconds, uSeed);
	int iExitCode = -1;
	const uint uResult = RunApplication(GetApplicationPath(), sArguments, &iExitCode);
	Check(uResult == PROCESS_EXITED && iExitCode == 0, "The fuzzer with seed %u: %s, exit code %d", uSeed,
		(uResult == PROCESS_EXITED) ? "exited" : StartErrorText(uResult), iExitCode);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Writes uBytes to a new file. False if the disk did not have room.
static bool WriteFiller(const char *sPath, uint uBytes)
{
	File Filler(sPath, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE);
	static byte Chunk[65536];
	uint uWritten = 0;
	while(Filler.IsOpen() && uWritten < uBytes && Filler.Write(Chunk, sizeof(Chunk)) == sizeof(Chunk))
	{
		uWritten += sizeof(Chunk);
	}
	return uWritten >= uBytes;
}

//"sqlstress full <directory>": fills the disk with a database. SQLite must say SQLITE_FULL, keep what was committed, and
//	go on once there is room again. The database is left on the disk, for scandisk.
int TestFull(const char *sDirectory)
{
	char sPath[STRESS_PATH_SIZE], sFiller[STRESS_PATH_SIZE], sJournal[STRESS_PATH_SIZE + 8];
	snprintf(sPath, sizeof(sPath), "%s\\Full.db", sDirectory);
	snprintf(sJournal, sizeof(sJournal), "%s-journal", sPath);
	snprintf(sFiller, sizeof(sFiller), "%s\\Filler.bin", sDirectory);
	DeleteDatabase(sPath);
	FileSystem::DeleteFile(sFiller);
	ui64 uFree = 0;
	FileSystem::GetFreeSpace(sPath, &uFree);
	printf("Filling %s, %llu KB free\n", sDirectory, uFree / 1024);
	if(!WriteFiller(sFiller, FULL_FILLER))
	{
		Check(false, "Writing %s", sFiller);
		return 1;
	}

	sqlite3 *pDb = NULL;
	if(sqlite3_open(sPath, &pDb) != SQLITE_OK || Exec(pDb, "CREATE TABLE b(id INTEGER PRIMARY KEY, n INTEGER, data BLOB);"
		"CREATE INDEX b_n ON b(n)") != SQLITE_OK)
	{
		Check(false, "Making %s: %s", sPath, sqlite3_errmsg(pDb));
		sqlite3_close(pDb);
		return 1;
	}
	sqlite3_int64 iCommitted = 0;
	int iResult = SQLITE_OK;
	char sSql[200];
	const uint uStart = GetTickCount();
	while(iResult == SQLITE_OK)
	{
		snprintf(sSql, sizeof(sSql), "BEGIN; INSERT INTO b(n, data) VALUES (1, randomblob(%d)), (2, randomblob(%d)), (3, randomblob(%d)),"
			" (4, randomblob(%d)); COMMIT", FULL_ROW, FULL_ROW, FULL_ROW, FULL_ROW);
		iResult = Exec(pDb, sSql);
		iCommitted += (iResult == SQLITE_OK) ? 4 : 0;
	}
	printf("  %lld rows, then: %s, after %u ms\n", iCommitted, sqlite3_errmsg(pDb), GetTickCount() - uStart);
	Check(iResult == SQLITE_FULL, "A full disk gave %d, not SQLITE_FULL: %s", iResult, sqlite3_errmsg(pDb));
	if(!sqlite3_get_autocommit(pDb))
	{
		Exec(pDb, "ROLLBACK");
	}

	//More that does not fit, of all sizes. A small one can fit, in pages that are free.
	for(uint u = 0; u < 20; u++)
	{
		snprintf(sSql, sizeof(sSql), "INSERT INTO b(n, data) VALUES (%u, randomblob(%u))", u, 1 + u * u * 300);
		iResult = Exec(pDb, sSql);
		iCommitted += (iResult == SQLITE_OK);
		Check(iResult == SQLITE_OK || iResult == SQLITE_FULL, "Another row on the full disk: %s", sqlite3_errmsg(pDb));
	}
	Check(QueryNumber(pDb, "SELECT count(*) FROM b") == iCommitted, "The full database has %lld rows, not %lld",
		QueryNumber(pDb, "SELECT count(*) FROM b"), iCommitted);
	CheckIntegrity(pDb, "main");
	Check(!Exists(sJournal), "The journal is left after SQLITE_FULL");

	//Room again.
	Check(FileSystem::DeleteFile(sFiller), "Deleting %s", sFiller);
	iResult = Exec(pDb, "DELETE FROM b WHERE id % 2 = 0");
	Check(iResult == SQLITE_OK, "Deleting rows after the disk had room again: %s", sqlite3_errmsg(pDb));
	iCommitted -= (iResult == SQLITE_OK) ? sqlite3_changes(pDb) : 0;
	snprintf(sSql, sizeof(sSql), "INSERT INTO b(n, data) VALUES (5, randomblob(%d)), (6, randomblob(%d))", FULL_ROW, FULL_ROW);
	iResult = Exec(pDb, sSql);
	Check(iResult == SQLITE_OK, "Adding rows in the space of the deleted ones: %s", sqlite3_errmsg(pDb));
	iCommitted += (iResult == SQLITE_OK) ? 2 : 0;
	sqlite3_close(pDb);

	if(sqlite3_open(sPath, &pDb) == SQLITE_OK)
	{
		Check(QueryNumber(pDb, "SELECT count(*) FROM b") == iCommitted, "Opened again, it has %lld rows, not %lld",
			QueryNumber(pDb, "SELECT count(*) FROM b"), iCommitted);
		CheckIntegrity(pDb, "main");
	}
	sqlite3_close(pDb);
	printf("  %s has %lld rows, %llu KB.\n", sPath, iCommitted, SizeOf(sPath) / 1024);
	return gFailed ? 1 : 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The bytes of a row of TestLarge(): from its id and version, so that they can be checked.
static void FillRow(uint *pRow, uint uId, uint uVersion)
{
	uint uState = (uId * 2654435761u) ^ (uVersion * 40503u) ^ 0x6A09E667u;
	for(uint u = 0; u < LARGE_ROW / 4; u++)
	{
		pRow[u] = Random(&uState);
	}
	pRow[0] = uId;
	pRow[1] = uVersion;
}

//Reads row uId: it must have the bytes of uVersion.
static bool CheckRow(sqlite3_stmt *pRead, uint *pRow, uint uId, uint uVersion)
{
	sqlite3_bind_int(pRead, 1, (int)uId);
	bool bRight = false;
	if(sqlite3_step(pRead) == SQLITE_ROW && sqlite3_column_bytes(pRead, 0) == LARGE_ROW)
	{
		FillRow(pRow, uId, uVersion);
		bRight = memcmp((void *)sqlite3_column_blob(pRead, 0), pRow, LARGE_ROW) == 0;
	}
	sqlite3_reset(pRead);
	return bRight;
}

//"sqlstress large <directory> <MB>": a database of that size, then reads, changes and deletes everywhere in it, also past 4 GB.
int TestLarge(const char *sDirectory, uint uMegabytes)
{
	char sPath[STRESS_PATH_SIZE];
	snprintf(sPath, sizeof(sPath), "%s\\Large.db", sDirectory);
	DeleteDatabase(sPath);
	const uint uRows = (uint)(((ui64)uMegabytes * 1024 * 1024) / LARGE_ROW);
	printf("A database of %u MB in %s: %u rows of %u bytes\n", uMegabytes, sDirectory, uRows, LARGE_ROW);
	uint *pRow = (uint *)malloc(LARGE_ROW);
	byte *pVersions = (byte *)calloc(uRows + 1, 1);
	sqlite3 *pDb = NULL;
	if(!pRow || !pVersions || sqlite3_open(sPath, &pDb) != SQLITE_OK
		|| Exec(pDb, "CREATE TABLE big(id INTEGER PRIMARY KEY, k INTEGER, data BLOB); CREATE INDEX big_k ON big(k)") != SQLITE_OK)
	{
		Check(false, "Making %s: %s", sPath, pDb ? sqlite3_errmsg(pDb) : "no memory");
		sqlite3_close(pDb);
		free(pRow);
		free(pVersions);
		return 1;
	}

	sqlite3_stmt *pInsert = NULL;
	sqlite3_prepare_v2(pDb, "INSERT INTO big(id, k, data) VALUES (?1, ?1 * 7919 % 1000003, ?2)", -1, &pInsert, NULL);
	const uint uStart = GetTickCount();
	uint uLastReport = uStart;
	int iResult = SQLITE_OK;
	for(uint uId = 1; uId <= uRows && iResult == SQLITE_OK && !Keyboard::KillCommand(); uId++)
	{
		if(uId % LARGE_BATCH == 1)
		{
			iResult = Exec(pDb, "BEGIN");
		}
		FillRow(pRow, uId, 0);
		sqlite3_bind_int(pInsert, 1, (int)uId);
		sqlite3_bind_blob(pInsert, 2, pRow, LARGE_ROW, SQLITE_STATIC);
		if(sqlite3_step(pInsert) != SQLITE_DONE)
		{
			iResult = sqlite3_errcode(pDb);
		}
		sqlite3_reset(pInsert);
		if(iResult == SQLITE_OK && (uId % LARGE_BATCH == 0 || uId == uRows))
		{
			iResult = Exec(pDb, "COMMIT");
		}
		if(GetTickCount() - uLastReport > 30000)
		{
			uLastReport = GetTickCount();
			const uint uSeconds = (uLastReport - uStart) / 1000;
			printf("  %u MB, %u MB/s\n", (uint)(((ui64)uId * LARGE_ROW) >> 20), uSeconds ? (uint)((((ui64)uId * LARGE_ROW) >> 20) / uSeconds) : 0);
		}
	}
	sqlite3_finalize(pInsert);
	const uint uWriteTime = GetTickCount() - uStart;
	Check(iResult == SQLITE_OK, "Writing the large database: %s", sqlite3_errmsg(pDb));
	sqlite3_close(pDb);
	const ui64 uSize = SizeOf(sPath);
	printf("  Written in %u s: %llu MB.\n", uWriteTime / 1000, uSize >> 20);
	if(iResult != SQLITE_OK)
	{
		free(pRow);
		free(pVersions);
		return 1;
	}

	//Opened again: nothing comes from the cache.
	sqlite3_open(sPath, &pDb);
	uint uRandom = uStart | 1;
	Check(QueryNumber(pDb, "SELECT count(*) FROM big") == uRows, "The large database has %lld rows, not %u",
		QueryNumber(pDb, "SELECT count(*) FROM big"), uRows);
	Check(QueryNumber(pDb, "SELECT max(id) FROM big") == uRows, "The last row of the large database");
	sqlite3_stmt *pRead = NULL, *pByKey = NULL, *pUpdate = NULL;
	sqlite3_prepare_v2(pDb, "SELECT data FROM big WHERE id = ?1", -1, &pRead, NULL);
	sqlite3_prepare_v2(pDb, "SELECT id FROM big WHERE k = ?1 * 7919 % 1000003", -1, &pByKey, NULL);
	sqlite3_prepare_v2(pDb, "UPDATE big SET data = ?2 WHERE id = ?1", -1, &pUpdate, NULL);

	uint uWrong = 0, uWrongKeys = 0;
	const uint uReadStart = GetTickCount();
	for(uint u = 0; u < LARGE_READS; u++)
	{
		//Half of them in the last tenth, which is past 4 GB in a large one.
		const uint uId = (u & 1) ? uRows - Random(&uRandom) % (uRows / 10 + 1) : 1 + Random(&uRandom) % uRows;
		uWrong += !CheckRow(pRead, pRow, uId, 0);
		sqlite3_bind_int(pByKey, 1, (int)uId);
		uWrongKeys += !(sqlite3_step(pByKey) == SQLITE_ROW && sqlite3_column_int(pByKey, 0) == (int)uId);
		sqlite3_reset(pByKey);
	}
	printf("  %u rows read at random in %u ms.\n", LARGE_READS, GetTickCount() - uReadStart);
	Check(uWrong == 0 && uWrongKeys == 0, "Reading the large database at random: %u rows wrong, %u not found by the index", uWrong, uWrongKeys);

	//Changes, everywhere.
	Exec(pDb, "BEGIN");
	for(uint u = 0; u < LARGE_CHANGES; u++)
	{
		const uint uId = 1 + Random(&uRandom) % uRows;
		pVersions[uId]++;
		FillRow(pRow, uId, pVersions[uId]);
		sqlite3_bind_int(pUpdate, 1, (int)uId);
		sqlite3_bind_blob(pUpdate, 2, pRow, LARGE_ROW, SQLITE_STATIC);
		Check(sqlite3_step(pUpdate) == SQLITE_DONE, "Changing row %u: %s", uId, sqlite3_errmsg(pDb));
		sqlite3_reset(pUpdate);
	}
	Check(Exec(pDb, "COMMIT") == SQLITE_OK, "Committing the changes: %s", sqlite3_errmsg(pDb));
	char sSql[120];
	snprintf(sSql, sizeof(sSql), "DELETE FROM big WHERE id > %u AND id %% 97 = 0", uRows - uRows / 20);
	Check(Exec(pDb, sSql) == SQLITE_OK, "Deleting rows at the end: %s", sqlite3_errmsg(pDb));
	const sqlite3_int64 iDeleted = sqlite3_changes(pDb);
	sqlite3_finalize(pRead);
	sqlite3_finalize(pByKey);
	sqlite3_finalize(pUpdate);
	sqlite3_close(pDb);

	sqlite3_open(sPath, &pDb);
	sqlite3_prepare_v2(pDb, "SELECT data FROM big WHERE id = ?1", -1, &pRead, NULL);
	uWrong = 0;
	for(uint uId = 1; uId <= uRows; uId++)
	{
		if(pVersions[uId] && !(uId > uRows - uRows / 20 && uId % 97 == 0))
		{
			uWrong += !CheckRow(pRead, pRow, uId, pVersions[uId]);
		}
	}
	sqlite3_finalize(pRead);
	Check(uWrong == 0, "%u changed rows are wrong", uWrong);
	Check(QueryNumber(pDb, "SELECT count(*) FROM big") == uRows - iDeleted, "After deleting, the large database has %lld rows",
		QueryNumber(pDb, "SELECT count(*) FROM big"));

	const uint uCheckStart = GetTickCount();
	char sResult[256];
	const bool bRead = QueryText(pDb, "PRAGMA integrity_check", sResult, sizeof(sResult));
	Check(bRead && strcmp(sResult, "ok") == 0, "integrity_check of the large database: %s", bRead ? sResult : sqlite3_errmsg(pDb));
	printf("  integrity_check took %u s.\n", (GetTickCount() - uCheckStart) / 1000);
	sqlite3_close(pDb);
	free(pRow);
	free(pVersions);
	DeleteDatabase(sPath);
	return gFailed ? 1 : 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
