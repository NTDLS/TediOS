////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SQLTEST_ENTRY_CPP_
#define _SQLTEST_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Tests SQLite (Common/SQLite) and the C runtime under it, with databases in memory and in AppData\SQLTest.
        SQLTest                 runs the tests, and displays the ones that fail and how long the slow ones took.
        SQLTest crash <file>    changes the database a lot in a transaction, and exits without committing. The tests run this,
                                    and then check that the database is as it was before.
        SQLTest add <file> <n>  adds 1 to the number in a database n times, each in a transaction. The tests run several at once.
        SQLTest power <file>    commits transactions until it is stopped, for turning off the power in the middle of one. Each
                                    adds rows and changes a total, so that they must agree afterwards:
                                    SQL <file> "PRAGMA integrity_check; SELECT count(*) = (SELECT total FROM s) FROM r;"
                                    gives ok and 1.
        SQLTest stack <KB>      uses that much of the stack, which grows when it is used. The tests run it with 4 MB, and with
                                    more than the stack can have, which must crash with "Stack Overflow".
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


#include "../../../Common/STDLib.H"
#include "../../../Common/Application/API.h"
#include "../../../Common/SQLite/sqlite3.h"
#include "../../../Common/SQLite/SQLite.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


#define TEST_ROWS			10000
#define TEST_BLOBS			40
#define TEST_BLOB_SIZE		(128 * 1024)
#define TEST_DEPTH			900		//Of an expression. SQLite allows 1000.
#define TEST_PROCESSES		3		//That add to one number at the same time as this one.
#define TEST_ADDS			100		//Transactions of each.
#define TEST_THREADS		4
#define TEST_THREAD_ADDS	25		//Transactions of each thread: each is two commits, which the disk makes slow.
#define TEST_THREAD_STACK	(256 * 1024)	//SQLite needs more than THREAD_STACK_SIZE.
#define TEST_RANDOM_SIZE	(24 * 1024 * 1024)	//The file for reads out of order, see TestRandom().
#define TEST_RANDOM_READS	4000
#define TEST_CHUNK			(1024 * 1024)		//Written at once.
#define TEST_LARGE_EXTRA	(3 * 65536 + 5)		//Past 4 GB, for "sqltest large".

struct THREADTEST {
	sqlite3 *pDb;			//Shared by the threads, or NULL: each opens sPath.
	const char *sPath;
	volatile uint uFailed;
};

static int gPassed;
static int gFailed;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


static void Report(bool bPassed, const char *sWhat, const char *sGot, const char *sExpected)
{
	if(bPassed)
	{
		gPassed++;
		return;
	}
	gFailed++;
	printf("FAIL %s: [%s], not [%s]\n", sWhat, sGot ? sGot : "(none)", sExpected ? sExpected : "(none)");
}

//Runs statements that give no rows.
static void Run(sqlite3 *pDb, const char *sSql)
{
	char *sError = NULL;
	const int iResult = sqlite3_exec(pDb, sSql, NULL, NULL, &sError);
	Report(iResult == SQLITE_OK, sSql, sError ? sError : sqlite3_errstr(iResult), "OK");
	sqlite3_free(sError);
}

//The first column of the first row that sSql gives must be sExpected, as text. NULL: the value is NULL or there is no row.
static void Check(sqlite3 *pDb, const char *sSql, const char *sExpected)
{
	sqlite3_stmt *pStatement = NULL;
	if(sqlite3_prepare_v2(pDb, sSql, -1, &pStatement, NULL) != SQLITE_OK)
	{
		Report(false, sSql, sqlite3_errmsg(pDb), sExpected);
		return;
	}
	const char *sGot = NULL;
	if(sqlite3_step(pStatement) == SQLITE_ROW)
	{
		sGot = (const char *)sqlite3_column_text(pStatement, 0);
	}
	else if(sqlite3_errcode(pDb) != SQLITE_DONE && sqlite3_errcode(pDb) != SQLITE_OK)
	{
		sGot = sqlite3_errmsg(pDb);
	}
	Report((!sGot && !sExpected) || (sGot && sExpected && strcmp(sGot, sExpected) == 0), sSql, sGot, sExpected);
	sqlite3_finalize(pStatement);
}

//sSql must fail with SQLITE_BUSY: another connection has the lock that it needs.
static void Busy(sqlite3 *pDb, const char *sSql)
{
	const int iResult = sqlite3_exec(pDb, sSql, NULL, NULL, NULL);
	Report(iResult == SQLITE_BUSY, sSql, sqlite3_errstr(iResult), sqlite3_errstr(SQLITE_BUSY));
}

static void Expect(bool bPassed, const char *sWhat)
{
	Report(bPassed, sWhat, FileSystem::LastErrorText(), "it works");
}

static bool Exists(const char *sPath)
{
	SYSFILEINFO Info;
	return FileSystem::GetFileInfo(sPath, &Info);
}

static uint SizeOf(const char *sPath)
{
	SYSFILEINFO Info;
	return !FileSystem::GetFileInfo(sPath, &Info) ? 0 : (Info.uSize > 0xFFFFFFFFull) ? 0xFFFFFFFFu : (uint)Info.uSize;
}

static sqlite3 *OpenFile(const char *sPath)
{
	sqlite3 *pDb = NULL;
	const int iResult = sqlite3_open(sPath, &pDb);
	Report(iResult == SQLITE_OK, sPath, sqlite3_errstr(iResult), "opens");
	return pDb;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Numbers, text, dates and the things of the C runtime under them, in memory.
static void TestValues(void)
{
	sqlite3 *pDb = OpenFile(":memory:");
	Check(pDb, "SELECT sqlite_version()", SQLITE_VERSION);
	Check(pDb, "SELECT 1 + 1", "2");
	Check(pDb, "SELECT 7 / 2", "3");
	Check(pDb, "SELECT 7 / 2.0", "3.5");
	Check(pDb, "SELECT -7 % 3", "-1");
	//Reals are text with 15 digits, or 17 when 15 do not give the same number back.
	Check(pDb, "SELECT 0.1 + 0.2", "0.30000000000000004");
	Check(pDb, "SELECT 1e300 * 1e300", "Inf");
	Check(pDb, "SELECT -1e300 * 1e300", "-Inf");
	Check(pDb, "SELECT 1.5e-7 * 2", "3.0e-07");
	Check(pDb, "SELECT 9223372036854775807", "9223372036854775807");
	Check(pDb, "SELECT 9223372036854775807 + 1", "9.2233720368547758e+18");
	Check(pDb, "SELECT -9223372036854775808", "-9223372036854775808");
	Check(pDb, "SELECT 0x7FFFFFFFFFFF", "140737488355327");
	Check(pDb, "SELECT round(2.5), round(-2.5), round(3.14159, 3)", "3.0");
	Check(pDb, "SELECT round(3.14159, 3)", "3.142");
	Check(pDb, "SELECT round(-2.5)", "-3.0");
	Check(pDb, "SELECT abs(-42)", "42");
	Check(pDb, "SELECT floor(-2.5)", "-3.0");
	Check(pDb, "SELECT ceil(-2.5)", "-2.0");
	Check(pDb, "SELECT trunc(-2.5)", "-2.0");
	Check(pDb, "SELECT mod(10, 3), mod(-7.5, 2)", "1.0");
	Check(pDb, "SELECT mod(-7.5, 2)", "-1.5");
	Check(pDb, "SELECT sqrt(2) * sqrt(2)", "2.0000000000000004");
	Check(pDb, "SELECT sqrt(-1)", NULL);
	Check(pDb, "SELECT pow(2, 10)", "1024.0");
	Check(pDb, "SELECT pow(-2, 3)", "-8.0");
	Check(pDb, "SELECT pow(-2, 0.5)", NULL);
	Check(pDb, "SELECT pow(2, -2)", "0.25");
	Check(pDb, "SELECT pow(10, 400)", "Inf");
	Check(pDb, "SELECT exp(1)", "2.7182818284590451");
	Check(pDb, "SELECT ln(exp(2))", "2.0");
	Check(pDb, "SELECT log(1000)", "3.0");
	Check(pDb, "SELECT log2(1024)", "10.0");
	Check(pDb, "SELECT log(2, 64)", "6.0");
	Check(pDb, "SELECT ln(0)", NULL);
	Check(pDb, "SELECT pi()", "3.1415926535897931");
	Check(pDb, "SELECT sin(pi() / 2)", "1.0");
	Check(pDb, "SELECT round(cos(pi()), 12)", "-1.0");
	Check(pDb, "SELECT round(tan(pi() / 4), 12)", "1.0");
	Check(pDb, "SELECT degrees(atan2(1, 1))", "45.0");
	Check(pDb, "SELECT degrees(atan2(-1, -1))", "-135.0");
	Check(pDb, "SELECT round(degrees(asin(0.5)), 10)", "30.0");
	Check(pDb, "SELECT round(degrees(acos(0.5)), 10)", "60.0");
	Check(pDb, "SELECT asin(2)", NULL);
	Check(pDb, "SELECT round(sinh(1), 12), round(cosh(1), 12)", "1.175201193644");
	Check(pDb, "SELECT round(cosh(1), 12)", "1.543080634815");
	Check(pDb, "SELECT round(tanh(0.5), 12)", "0.46211715726");
	Check(pDb, "SELECT asinh(sinh(2)), acosh(cosh(3))", "2.0");
	Check(pDb, "SELECT acosh(cosh(3))", "3.0");
	Check(pDb, "SELECT atanh(tanh(0.25))", "0.25");
	Check(pDb, "SELECT printf('%5.2f|%-4d|%04x|%s', 3.14159, 7, 255, 'ok')", " 3.14|7   |00ff|ok");
	Check(pDb, "SELECT printf('%,d', 1234567)", "1,234,567");
	Check(pDb, "SELECT CAST('12abc' AS INTEGER)", "12");
	Check(pDb, "SELECT CAST(' -3.25e2 ' AS REAL)", "-325.0");
	Check(pDb, "SELECT CAST(1e20 AS INTEGER)", "9223372036854775807");
	Check(pDb, "SELECT 10 > 9, '10' > '9'", "1");
	Check(pDb, "SELECT '10' > '9'", "0");
	Check(pDb, "SELECT NULL + 1", NULL);
	Check(pDb, "SELECT coalesce(NULL, NULL, 'third')", "third");
	Check(pDb, "SELECT typeof(1), typeof(1.0), typeof('a'), typeof(x'00'), typeof(NULL)", "integer");
	Check(pDb, "SELECT typeof(x'00')", "blob");
	Check(pDb, "SELECT upper('abc') || lower('DEF')", "ABCdef");
	Check(pDb, "SELECT length('h\xC3\xA9llo')", "5");
	Check(pDb, "SELECT unicode('\xE2\x82\xAC')", "8364");
	Check(pDb, "SELECT hex(char(8364))", "E282AC");
	Check(pDb, "SELECT substr('TediOS', 2, 3)", "edi");
	Check(pDb, "SELECT replace('a-b-c', '-', '+')", "a+b+c");
	Check(pDb, "SELECT instr('database', 'base')", "5");
	Check(pDb, "SELECT trim('  x  ') || '|'", "x|");
	Check(pDb, "SELECT 'TediOS' LIKE 'tedi%', 'TediOS' GLOB 'tedi*'", "1");
	Check(pDb, "SELECT 'TediOS' GLOB 'tedi*'", "0");
	Check(pDb, "SELECT quote('it''s')", "'it''s'");
	Check(pDb, "SELECT hex(zeroblob(3))", "000000");
	Check(pDb, "SELECT length(randomblob(1000))", "1000");
	Check(pDb, "SELECT date('2024-02-28', '+1 day')", "2024-02-29");
	Check(pDb, "SELECT date('2023-02-28', '+1 day')", "2023-03-01");
	Check(pDb, "SELECT julianday('2000-01-01')", "2451544.5");
	Check(pDb, "SELECT strftime('%Y-%m-%d %H:%M:%S', 1700000000, 'unixepoch')", "2023-11-14 22:13:20");
	Check(pDb, "SELECT unixepoch('1970-01-02')", "86400");
	Check(pDb, "SELECT strftime('%Y', 'now') >= '2024' AND strftime('%Y', 'now') < '2100'", "1");
	Check(pDb, "SELECT abs(unixepoch('now') - unixepoch(datetime('now'))) < 2", "1");
	Check(pDb, "SELECT json_extract('{\"a\": [1, 2, {\"b\": \"x\"}]}', '$.a[2].b')", "x");
	Check(pDb, "SELECT json_array_length('[1, 2, 3]')", "3");
	Check(pDb, "SELECT json_object('n', 1.5, 's', 'two')", "{\"n\":1.5,\"s\":\"two\"}");
	sqlite3_close(pDb);
}

//Tables, sorting, joins and the other things that SQL does, in memory.
static void TestQueries(void)
{
	sqlite3 *pDb = OpenFile(":memory:");
	Run(pDb, "CREATE TABLE n(x INTEGER PRIMARY KEY, r INTEGER, s TEXT);"
		"WITH RECURSIVE c(i) AS (SELECT 1 UNION ALL SELECT i + 1 FROM c WHERE i < 5000)"
		" INSERT INTO n SELECT i, abs(random()) % 100000, printf('row %05d', i) FROM c;");
	Check(pDb, "SELECT count(*) FROM n", "5000");
	Check(pDb, "SELECT sum(x) FROM n", "12502500");
	Check(pDb, "SELECT count(*) FROM (SELECT r, lag(r) OVER (ORDER BY r) AS p FROM n) WHERE p > r", "0");
	Check(pDb, "SELECT count(*) FROM (SELECT s, lag(s) OVER (ORDER BY s DESC) AS p FROM n) WHERE p < s", "0");
	Check(pDb, "SELECT s FROM n ORDER BY s DESC LIMIT 1 OFFSET 1", "row 04999");
	Check(pDb, "SELECT max(r) - min(r) < 100000 FROM n", "1");
	Check(pDb, "SELECT count(*) FROM (SELECT x % 7 AS k, count(*) FROM n GROUP BY k)", "7");
	Check(pDb, "SELECT count(*) FROM n WHERE x % 7 = 0", "714");
	Check(pDb, "SELECT group_concat(x, ',') FROM (SELECT x FROM n WHERE x BETWEEN 10 AND 14 ORDER BY x)", "10,11,12,13,14");
	Run(pDb, "CREATE TABLE m(x INTEGER, label TEXT); INSERT INTO m VALUES (1, 'one'), (2, 'two'), (2, 'deux'), (9999, 'big');");
	Check(pDb, "SELECT count(*) FROM n JOIN m USING (x)", "3");
	Check(pDb, "SELECT count(*) FROM n LEFT JOIN m USING (x)", "5001");
	Check(pDb, "SELECT label FROM m WHERE x = (SELECT max(x) FROM m)", "big");
	Check(pDb, "SELECT count(*) FROM n WHERE x IN (SELECT x FROM m)", "2");
	Run(pDb, "CREATE INDEX nr ON n(r);");
	Check(pDb, "SELECT (SELECT count(*) FROM n WHERE r >= 50000) = (SELECT count(*) FROM n WHERE r + 0 >= 50000)", "1");
	Check(pDb, "PRAGMA integrity_check", "ok");
	Run(pDb, "CREATE VIEW v AS SELECT x * 2 AS d FROM n WHERE x <= 3;");
	Check(pDb, "SELECT sum(d) FROM v", "12");
	Run(pDb, "CREATE TRIGGER t AFTER INSERT ON m BEGIN UPDATE n SET s = new.label WHERE x = new.x; END;"
		"INSERT INTO m VALUES (3, 'three');");
	Check(pDb, "SELECT s FROM n WHERE x = 3", "three");
	Check(pDb, "SELECT count(*) FROM pragma_table_info('n')", "3");
	Check(pDb, "INSERT INTO n(x) VALUES (1)", "UNIQUE constraint failed: n.x");
	Run(pDb, "CREATE VIRTUAL TABLE f USING fts5(body);"
		"INSERT INTO f VALUES ('the quick brown fox'), ('lazy dogs sleep'), ('a quick test');");
	Check(pDb, "SELECT count(*) FROM f WHERE f MATCH 'quick'", "2");
	Run(pDb, "CREATE VIRTUAL TABLE r USING rtree(id, x0, x1, y0, y1);"
		"INSERT INTO r VALUES (1, 0, 10, 0, 10), (2, 20, 30, 20, 30);");
	Check(pDb, "SELECT id FROM r WHERE x0 <= 25 AND x1 >= 25 AND y0 <= 25 AND y1 >= 25", "2");
	sqlite3_close(pDb);
}

//A deep expression: SQLite parses and runs it with recursion, on the stack of the thread.
static void TestDepth(void)
{
	sqlite3 *pDb = OpenFile(":memory:");
	char *sSql = sqlite3_mprintf("SELECT 0");
	for(int i = 0; i < TEST_DEPTH && sSql; i++)
	{
		char *sMore = sqlite3_mprintf("%s + 1", sSql);
		sqlite3_free(sSql);
		sSql = sMore;
	}
	char sExpected[16];
	itoa(TEST_DEPTH, sExpected);
	Check(pDb, sSql, sExpected);
	sqlite3_free(sSql);

	sSql = sqlite3_mprintf("SELECT 1");
	for(int i = 0; i < 40 && sSql; i++)
	{
		char *sMore = sqlite3_mprintf("SELECT (%s)", sSql);
		sqlite3_free(sSql);
		sSql = sMore;
	}
	Check(pDb, sSql, "1");
	sqlite3_free(sSql);
	sqlite3_close(pDb);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Says if a wait took about as long as it should.
static void Waited(const char *sWhat, uint uStart, uint uLeast, uint uMost)
{
	const uint uWaited = GetTickCount() - uStart;
	char sGot[32], sExpected[48];
	snprintf(sGot, sizeof(sGot), "%u ms", uWaited);
	snprintf(sExpected, sizeof(sExpected), "%u to %u ms", uLeast, uMost);
	Report(uWaited >= uLeast && uWaited <= uMost, sWhat, sGot, sExpected);
}

//For TestLocks(), in another thread: gives back the locks of a handle after a while, or closes it.
static int UnlockLater(void *pArgument)
{
	Sleep(200);
	((File *)pArgument)->Lock(0, 0xFFFFFFFFu, FILE_LOCK_NONE);
	return 0;
}

static int CloseLater(void *pArgument)
{
	Sleep(200);
	((File *)pArgument)->Close();
	return 0;
}

//Every 8 bytes of the test files hold their own position, so any part can be checked.
static void FillChunk(ui64 *pChunk, ui64 uPosition, uint uBytes)
{
	for(uint u = 0; u < uBytes / 8; u++)
	{
		pChunk[u] = uPosition + u * 8;
	}
}

//Writes uSize bytes of positions. False if it failed. pChunk has TEST_CHUNK bytes.
static bool WritePositions(File *pFile, ui64 uSize, ui64 *pChunk)
{
	for(ui64 uAt = 0; uAt < uSize; uAt += TEST_CHUNK)
	{
		const uint uPart = (uSize - uAt < TEST_CHUNK) ? (uint)(uSize - uAt) : TEST_CHUNK;
		FillChunk(pChunk, uAt, uPart);
		if(pFile->Write(pChunk, uPart) != uPart)
		{
			return false;
		}
	}
	return true;
}

//Reads uCount values at random places of a file from WritePositions(). Returns how many were wrong.
static uint ReadAtRandom(File *pFile, ui64 uSize, uint uCount)
{
	uint uWrong = 0;
	ui64 uRandom = 12345;
	for(uint u = 0; u < uCount; u++)
	{
		uRandom = uRandom * 6364136223846793005ull + 1442695040888963407ull;
		const ui64 uAt = ((uRandom >> 16) % (uSize / 8)) * 8;
		ui64 uValue = 0;
		if(!pFile->Seek(uAt) || pFile->Read(&uValue, 8) != 8 || uValue != uAt)
		{
			uWrong++;
		}
	}
	return uWrong;
}

//Reads out of order: the file system finds each place without following all the blocks before it.
static void TestRandom(const char *sDirectory)
{
	char sPath[APPLICATION_MAX_PATH];
	snprintf(sPath, sizeof(sPath), "%s\\Random.bin", sDirectory);
	ui64 *pChunk = (ui64 *)malloc(TEST_CHUNK);
	File Test(sPath, FILE_READ | FILE_WRITE | FILE_CREATE | FILE_TRUNCATE);
	uint uStart = GetTickCount();
	Expect(pChunk && Test.IsOpen() && WritePositions(&Test, TEST_RANDOM_SIZE, pChunk), "Writing a file for random reads");
	printf("%u MB written: %u ms\n", TEST_RANDOM_SIZE / (1024 * 1024), GetTickCount() - uStart);
	uStart = GetTickCount();
	const uint uWrong = ReadAtRandom(&Test, TEST_RANDOM_SIZE, TEST_RANDOM_READS);
	printf("%u reads at random places of %u MB: %u ms\n", TEST_RANDOM_READS, TEST_RANDOM_SIZE / (1024 * 1024), GetTickCount() - uStart);
	Expect(uWrong == 0, "Reads at random places");
	Test.Close();
	free(pChunk);
	FileSystem::DeleteFile(sPath);
}

//"sqltest large D:\": a file of more than 4 GB, on a disk with room for it.
static int TestLarge(const char *sDirectory)
{
	printf("\n");
	char sPath[APPLICATION_MAX_PATH];
	snprintf(sPath, sizeof(sPath), "%s%sLarge.bin", sDirectory, sDirectory[strlen(sDirectory) - 1] == '\\' ? "" : "\\");
	const ui64 uSize = 0x100000000ull + TEST_LARGE_EXTRA;
	ui64 uFreeBefore = 0, uFree = 0;
	FileSystem::DeleteFile(sPath);
	Expect(FileSystem::GetFreeSpace(sPath, &uFreeBefore), "Free space");
	printf("Free: %llu bytes\n", uFreeBefore);

	ui64 *pChunk = (ui64 *)malloc(TEST_CHUNK);
	File Test(sPath, FILE_READ | FILE_WRITE | FILE_CREATE | FILE_TRUNCATE | FILE_SHARED);
	uint uStart = GetTickCount();
	Expect(pChunk && Test.IsOpen() && WritePositions(&Test, uSize, pChunk), "Writing more than 4 GB");
	uint uTime = GetTickCount() - uStart;
	printf("%llu bytes written: %u ms, %u MB/s\n", uSize, uTime, (uint)(uSize / 1024 / 1024 * 1000 / (uTime ? uTime : 1)));

	SYSFILEINFO Info;
	char sGot[32], sExpected[32];
	snprintf(sExpected, sizeof(sExpected), "%llu", uSize);
	snprintf(sGot, sizeof(sGot), "%llu", Test.Size());
	Report(Test.Size() == uSize, "The size of the open file", sGot, sExpected);
	snprintf(sGot, sizeof(sGot), "%llu", FileSystem::GetFileInfo(sPath, &Info) ? Info.uSize : 0);
	Report(strcmp(sGot, sExpected) == 0, "The size in the directory", sGot, sExpected);
	Expect(FileSystem::GetFreeSpace(sPath, &uFree) && uFreeBefore - uFree >= uSize && uFreeBefore - uFree < uSize + 65536,
		"The free space is less by the size");

	ui64 uValue = 0;
	Expect(Test.Seek(0x100000000ull) && Test.Read(&uValue, 8) == 8 && uValue == 0x100000000ull, "Reading at 4 GB");
	Expect(Test.Seek(uSize - 5) && Test.Read(&uValue, 8) == 5, "Reading the last 5 bytes");
	Expect(!Test.Seek(uSize + 1), "No position after the end");
	uStart = GetTickCount();
	const uint uWrong = ReadAtRandom(&Test, uSize & ~7ull, TEST_RANDOM_READS);
	printf("%u reads at random places of 4 GB: %u ms\n", TEST_RANDOM_READS, GetTickCount() - uStart);
	Expect(uWrong == 0, "Reads at random places of 4 GB");

	//Changing and locking past 4 GB, with a second handle.
	uValue = 0x1122334455667788ull;
	File Other(sPath, FILE_READ | FILE_WRITE | FILE_SHARED);
	Expect(Test.Seek(0x100000008ull) && Test.Write(&uValue, 8) == 8, "Writing at 4 GB");
	uValue = 0;
	Expect(Other.Seek(0x100000008ull) && Other.Read(&uValue, 8) == 8 && uValue == 0x1122334455667788ull, "Reading that with another handle");
	Expect(Test.Lock(0x100000000ull, 16, FILE_LOCK_EXCLUSIVE), "A lock at 4 GB");
	Expect(!Other.Lock(0x10000000Full, 1, FILE_LOCK_SHARED) && Other.Lock(0x100000010ull, 1, FILE_LOCK_SHARED), "Locks after 4 GB");
	Expect(Test.SetSize(0x100000003ull) && Other.Size() == 0x100000003ull, "A size of 4 GB and 3 bytes");
	Expect(Other.Seek(0xFFFFFFFEull) && Other.Read(&uValue, 8) == 5, "Reading over 4 GB to the new end");
	Other.Close();
	Test.Close();
	free(pChunk);

	uStart = GetTickCount();
	Expect(FileSystem::DeleteFile(sPath), "Deleting it");
	printf("Deleting: %u ms\n", GetTickCount() - uStart);
	Expect(FileSystem::GetFreeSpace(sPath, &uFree) && uFree == uFreeBefore, "The free space is back");
	printf("%d tests passed, %d failed.\n", gPassed, gFailed);
	return gFailed ? 1 : 0;
}

//For TestFile(), in another thread: finishes the transaction of a connection after a while.
static int CommitLater(void *pArgument)
{
	Sleep(300);
	sqlite3_exec((sqlite3 *)pArgument, "COMMIT", NULL, NULL, NULL);
	return 0;
}

//The calls of the kernel under SQLite: two handles of a file with FILE_SHARED, and the locks of SYS_FILE_LOCK.
static void TestLocks(const char *sDirectory)
{
	char sPath[APPLICATION_MAX_PATH];
	snprintf(sPath, sizeof(sPath), "%s\\Locks.bin", sDirectory);
	File A(sPath, FILE_READ | FILE_WRITE | FILE_CREATE | FILE_SHARED);
	File B(sPath, FILE_READ | FILE_WRITE | FILE_SHARED);
	Expect(A.IsOpen() && B.IsOpen(), "Two handles with FILE_SHARED");
	File C(sPath, FILE_READ);
	Expect(!C.IsOpen() && FileSystem::LastError() == SFSERROR_IN_USE, "No handle without FILE_SHARED");

	//Each sees what the other one wrote, and how large the file is.
	char sText[8] = "";
	Expect(A.Write("0123456789", 10) == 10 && B.Size() == 10, "The size for the other handle");
	Expect(B.Seek(4) && B.Read(sText, 3) == 3 && strncmp(sText, "456", 3) == 0, "Reading what the other handle wrote");
	Expect(A.SetSize(2) && B.Size() == 2, "A smaller size for the other handle");
	Expect(B.Read(sText, 3) == 0, "Reading past the new end");
	Expect(B.Write("x", 1) != 1 && B.Seek(2) && B.Write("abc", 3) == 3 && A.Size() == 5, "Writing after the new end");

	//Locks, past the end of the file.
	Expect(A.Lock(100, 10, FILE_LOCK_EXCLUSIVE), "An exclusive lock");
	Expect(!B.Lock(105, 1, FILE_LOCK_SHARED) && FileSystem::LastError() == SFSERROR_LOCKED, "No lock in an exclusive one");
	Expect(B.Lock(110, 5, FILE_LOCK_EXCLUSIVE), "A lock right after it");
	Expect(A.Lock(100, 5, FILE_LOCK_NONE) && B.Lock(100, 5, FILE_LOCK_SHARED), "Unlocking a part of a lock");
	Expect(!B.Lock(105, 1, FILE_LOCK_SHARED), "The rest is still locked");
	Expect(A.Lock(100, 10, FILE_LOCK_SHARED) && B.Lock(105, 1, FILE_LOCK_SHARED), "An exclusive lock that becomes shared");
	Expect(!B.Lock(100, 1, FILE_LOCK_EXCLUSIVE), "No exclusive lock in a shared one");
	uint uLocks = 1;
	while(A.Lock(1000 + uLocks * 2, 1, FILE_LOCK_SHARED))
	{
		uLocks++;
	}
	Expect(uLocks == FILE_MAX_LOCKS && FileSystem::LastError() == SFSERROR_TOO_MANY_LOCKS, "FILE_MAX_LOCKS locks");
	Expect(!A.Lock(0xFFFFFFFFFFFFFFF0ull, 0x20, FILE_LOCK_SHARED) && FileSystem::LastError() == SFSERROR_INVALID_PARAMETER,
		"No lock past the end of 64 bits");
	A.Close();
	Expect(B.Lock(100, 10, FILE_LOCK_EXCLUSIVE), "The locks are gone with the handle");

	//Waiting for a lock: until the time is over, until the other handle gives it back, and until it is closed.
	File D(sPath, FILE_READ | FILE_SHARED);
	uint uStart = GetTickCount();
	Expect(!D.Lock(100, 1, FILE_LOCK_SHARED, 150) && FileSystem::LastError() == SFSERROR_LOCKED, "A lock that waits in vain");
	Waited("Waiting until the time is over", uStart, 145, 400);
	uint uThread = 0;
	Expect(CreateThread(UnlockLater, &B, &uThread, TEST_THREAD_STACK), "A thread that unlocks");
	uStart = GetTickCount();
	Expect(D.Lock(100, 1, FILE_LOCK_SHARED, 5000), "A lock that waits until another handle unlocks");
	Waited("Waiting until the other handle unlocks", uStart, 150, 1000);
	WaitThread(uThread, WAIT_FOREVER, NULL);
	Expect(CreateThread(CloseLater, &D, &uThread, TEST_THREAD_STACK), "A thread that closes a file");
	uStart = GetTickCount();
	Expect(B.Lock(100, 1, FILE_LOCK_EXCLUSIVE, WAIT_FOREVER), "A lock that waits until another handle closes");
	Waited("Waiting until the other handle closes", uStart, 150, 1000);
	WaitThread(uThread, WAIT_FOREVER, NULL);
	B.Close();
	Expect(FileSystem::DeleteFile(sPath), "Deleting it after the last handle");
}

//Changes in a file: transactions, rollback, a second connection, large values and VACUUM.
static void TestFile(const char *sDirectory)
{
	char sPath[APPLICATION_MAX_PATH], sJournal[APPLICATION_MAX_PATH];
	snprintf(sPath, sizeof(sPath), "%s\\Test.db", sDirectory);
	snprintf(sJournal, sizeof(sJournal), "%s-journal", sPath);
	FileSystem::DeleteFile(sPath);
	FileSystem::DeleteFile(sJournal);

	sqlite3 *pDb = OpenFile(sPath);
	uint uStart = GetTickCount();
	Run(pDb, "CREATE TABLE t(id INTEGER PRIMARY KEY, name TEXT, value REAL);");
	sqlite3_stmt *pInsert = NULL;
	sqlite3_prepare_v2(pDb, "INSERT INTO t(name, value) VALUES (?, ?)", -1, &pInsert, NULL);
	Run(pDb, "BEGIN");
	for(int i = 1; i <= TEST_ROWS; i++)
	{
		char sName[32];
		snprintf(sName, sizeof(sName), "name %d", i);
		sqlite3_bind_text(pInsert, 1, sName, -1, SQLITE_TRANSIENT);
		sqlite3_bind_double(pInsert, 2, i / 4.0);
		sqlite3_step(pInsert);
		sqlite3_reset(pInsert);
	}
	Run(pDb, "COMMIT");
	sqlite3_finalize(pInsert);
	printf("%d rows in one transaction: %u ms\n", TEST_ROWS, GetTickCount() - uStart);
	Check(pDb, "SELECT count(*), sum(value) FROM t", "10000");
	Check(pDb, "SELECT sum(value) FROM t", "12501250.0");
	Report(!Exists(sJournal), "The journal is gone after COMMIT", Exists(sJournal) ? "exists" : "gone", "gone");

	uStart = GetTickCount();
	for(int i = 0; i < 50; i++)
	{
		Run(pDb, "UPDATE t SET value = value + 1 WHERE id = 1");
	}
	printf("50 transactions: %u ms\n", GetTickCount() - uStart);
	Check(pDb, "SELECT value FROM t WHERE id = 1", "50.25");

	//A second connection reads while the first one writes, and waits for it. Without sqlite3_busy_timeout() it gets SQLITE_BUSY.
	sqlite3 *pSecond = OpenFile(sPath);
	Check(pSecond, "SELECT count(*) FROM t", "10000");
	Run(pDb, "BEGIN IMMEDIATE; UPDATE t SET value = 0 WHERE id = 2;");
	Check(pSecond, "SELECT value FROM t WHERE id = 2", "0.5");
	Busy(pSecond, "BEGIN IMMEDIATE");
	Run(pDb, "COMMIT");
	Check(pSecond, "SELECT value FROM t WHERE id = 2", "0.0");
	Run(pSecond, "BEGIN; SELECT count(*) FROM t;");
	Run(pDb, "BEGIN; UPDATE t SET value = 1 WHERE id = 2;");
	Busy(pDb, "COMMIT");	//While the second one reads.
	Check(pSecond, "SELECT value FROM t WHERE id = 2", "0.0");

	//With a busy timeout, the writer waits for the reader: once in vain, once until the reader finishes in another thread.
	sqlite3_busy_timeout(pDb, 200);
	uStart = GetTickCount();
	Busy(pDb, "COMMIT");
	Waited("COMMIT waits for the busy timeout", uStart, 195, 450);
	sqlite3_busy_timeout(pDb, 5000);
	uint uThread = 0;
	Report(CreateThread(CommitLater, pSecond, &uThread, TEST_THREAD_STACK), "A thread for the reader", "failed", "started");
	uStart = GetTickCount();
	Run(pDb, "COMMIT");
	Waited("COMMIT waits for the reader to finish", uStart, 250, 1500);
	WaitThread(uThread, WAIT_FOREVER, NULL);
	sqlite3_busy_timeout(pDb, 0);
	Check(pSecond, "SELECT value FROM t WHERE id = 2", "1.0");
	sqlite3_close(pSecond);

	Run(pDb, "BEGIN; DELETE FROM t WHERE id > 100; UPDATE t SET name = 'changed';");
	Check(pDb, "SELECT count(*) FROM t", "100");
	Report(Exists(sJournal), "The journal during a transaction", Exists(sJournal) ? "exists" : "gone", "exists");
	Run(pDb, "ROLLBACK");
	Check(pDb, "SELECT count(*) FROM t", "10000");
	Check(pDb, "SELECT name FROM t WHERE id = 5000", "name 5000");

	//Large values, over many pages, and a file that gets smaller.
	uStart = GetTickCount();
	Run(pDb, "CREATE TABLE b(id INTEGER PRIMARY KEY, data BLOB);");
	char sSql[160];
	snprintf(sSql, sizeof(sSql), "WITH RECURSIVE c(i) AS (SELECT 1 UNION ALL SELECT i + 1 FROM c WHERE i < %d)"
		" INSERT INTO b SELECT i, randomblob(%d) FROM c;", TEST_BLOBS, TEST_BLOB_SIZE);
	Run(pDb, sSql);
	printf("%d KB of blobs: %u ms\n", TEST_BLOBS * TEST_BLOB_SIZE / 1024, GetTickCount() - uStart);
	snprintf(sSql, sizeof(sSql), "%d", TEST_BLOBS * TEST_BLOB_SIZE);
	Check(pDb, "SELECT sum(length(data)) FROM b", sSql);
	Check(pDb, "SELECT count(DISTINCT data) FROM b", "40");
	const uint uLarge = SizeOf(sPath);
	Run(pDb, "DROP TABLE b;");
	uStart = GetTickCount();
	Run(pDb, "VACUUM;");
	printf("VACUUM: %u ms, from %u KB to %u KB\n", GetTickCount() - uStart, uLarge / 1024, SizeOf(sPath) / 1024);
	Report(SizeOf(sPath) < uLarge / 4, "VACUUM makes the file smaller", "larger", "smaller");
	Check(pDb, "PRAGMA integrity_check", "ok");
	snprintf(sSql, sizeof(sSql), "SELECT page_count * page_size = %u FROM pragma_page_count, pragma_page_size", SizeOf(sPath));
	Check(pDb, sSql, "1");
	sqlite3_close(pDb);

	//Everything is still there after it was closed.
	pDb = OpenFile(sPath);
	Check(pDb, "SELECT count(*) FROM t", "10000");
	Check(pDb, "SELECT value FROM t WHERE id = 1", "50.25");
	Check(pDb, "SELECT count(*) FROM sqlite_schema WHERE name = 'b'", "0");
	sqlite3_close(pDb);
}

//A transaction over two files: SQLite writes a super-journal so that both commit, or neither.
static void TestAttach(const char *sDirectory)
{
	char sPath[APPLICATION_MAX_PATH], sOther[APPLICATION_MAX_PATH];
	snprintf(sPath, sizeof(sPath), "%s\\Test.db", sDirectory);
	snprintf(sOther, sizeof(sOther), "%s\\Other.db", sDirectory);
	FileSystem::DeleteFile(sOther);

	sqlite3 *pDb = OpenFile(sPath);
	char *sSql = sqlite3_mprintf("ATTACH %Q AS other", sOther);
	Run(pDb, sSql);
	sqlite3_free(sSql);
	Run(pDb, "CREATE TABLE other.o(x); BEGIN; INSERT INTO other.o SELECT id FROM t WHERE id <= 10; DELETE FROM t WHERE id <= 10; COMMIT;");
	Check(pDb, "SELECT (SELECT count(*) FROM other.o) || '/' || (SELECT count(*) FROM t)", "10/9990");
	Run(pDb, "BEGIN; INSERT INTO t SELECT x, 'back', 0 FROM other.o; DELETE FROM other.o; ROLLBACK;");
	Check(pDb, "SELECT (SELECT count(*) FROM other.o) || '/' || (SELECT count(*) FROM t)", "10/9990");
	Run(pDb, "DETACH other");
	sqlite3_close(pDb);

	uint uPosition = 0;
	SYSFILEINFO Files[16];
	const uint uCount = FileSystem::ReadDirectory(sDirectory, &uPosition, Files, 16);
	char sFiles[256] = "";
	for(uint u = 0; u < uCount && u < 16; u++)
	{
		strcat(sFiles, Files[u].sName);
		strcat(sFiles, " ");
	}
	Report(uCount == 2, "Only the databases are left", sFiles, "Other.db Test.db ");
}

//Another process changes the database and exits in the middle of the transaction. The next connection that opens it finds the
//	journal, and puts the database back as it was.
static void TestCrash(const char *sDirectory)
{
	char sPath[APPLICATION_MAX_PATH], sJournal[APPLICATION_MAX_PATH], sArguments[APPLICATION_MAX_PATH + 8];
	snprintf(sPath, sizeof(sPath), "%s\\Test.db", sDirectory);
	snprintf(sJournal, sizeof(sJournal), "%s-journal", sPath);
	snprintf(sArguments, sizeof(sArguments), "crash \"%s\"", sPath);

	const uint uBefore = SizeOf(sPath);
	int iExitCode = -1;
	const uint uResult = RunApplication(GetApplicationPath(), sArguments, &iExitCode);
	Report(uResult == PROCESS_EXITED && iExitCode == 7, "The process that exits in a transaction", StartErrorText(uResult), "exits");
	Report(Exists(sJournal), "Its journal is left", Exists(sJournal) ? "exists" : "gone", "exists");
	Report(SizeOf(sPath) != uBefore, "It changed the file", "the same size", "another size");

	sqlite3 *pDb = OpenFile(sPath);
	Check(pDb, "SELECT count(*) FROM t", "9990");
	Check(pDb, "SELECT count(*) FROM t WHERE name LIKE 'name %'", "9990");
	Check(pDb, "PRAGMA integrity_check", "ok");
	Report(!Exists(sJournal), "The journal is gone after it was used", Exists(sJournal) ? "exists" : "gone", "gone");
	Report(SizeOf(sPath) == uBefore, "The file has its size again", "another size", "the same size");
	sqlite3_close(pDb);
}

//Adds 3 rows with 3 KB each and removes the oldest one, in a transaction, until CTRL+C. The table s counts the rows.
static int Power(const char *sPath)
{
	sqlite3 *pDb = NULL;
	const int iOpen = sqlite3_open(sPath, &pDb);
	sqlite3_busy_timeout(pDb, 20000); //Several can run on one database.
	if(iOpen != SQLITE_OK
		|| sqlite3_exec(pDb, "CREATE TABLE IF NOT EXISTS r(id INTEGER PRIMARY KEY, data BLOB);"
			"CREATE TABLE IF NOT EXISTS s(total INTEGER, commits INTEGER);"
			"INSERT INTO s SELECT 0, 0 WHERE NOT EXISTS (SELECT * FROM s);", NULL, NULL, NULL) != SQLITE_OK)
	{
		printf("power: %s\n", sqlite3_errmsg(pDb));
		return 1;
	}
	while(!Keyboard::KillCommand())
	{
		//IMMEDIATE: it locks for writing at the start. With BEGIN, two that read first would wait for each other.
		if(sqlite3_exec(pDb, "BEGIN IMMEDIATE; INSERT INTO r(data) VALUES (randomblob(3000)), (randomblob(3000)), (randomblob(3000));"
			"DELETE FROM r WHERE id = (SELECT min(id) FROM r); UPDATE s SET total = total + 2, commits = commits + 1; COMMIT;",
			NULL, NULL, NULL) != SQLITE_OK)
		{
			printf("power, in a transaction: %s\n", sqlite3_errmsg(pDb));
			return 1;
		}
		sqlite3_stmt *pStatement = NULL;
		sqlite3_prepare_v2(pDb, "SELECT commits FROM s", -1, &pStatement, NULL);
		if(sqlite3_step(pStatement) == SQLITE_ROW && sqlite3_column_int(pStatement, 0) % 50 == 0)
		{
			printf("%d commits\n", sqlite3_column_int(pStatement, 0));
		}
		sqlite3_finalize(pStatement);
	}
	sqlite3_close(pDb);
	return 0;
}

//Processes that add to a number at the same time, each in transactions of its own: none may get lost.
static void TestProcesses(const char *sDirectory)
{
	char sPath[APPLICATION_MAX_PATH], sArguments[APPLICATION_MAX_PATH + 16];
	snprintf(sPath, sizeof(sPath), "%s\\Count.db", sDirectory);
	snprintf(sArguments, sizeof(sArguments), "add \"%s\" %d", sPath, TEST_ADDS);
	sqlite3 *pDb = OpenFile(sPath);
	Run(pDb, "CREATE TABLE c(n INTEGER); INSERT INTO c VALUES (0);");
	sqlite3_busy_timeout(pDb, 20000);

	const uint uStart = GetTickCount();
	uint Ids[TEST_PROCESSES];
	for(uint u = 0; u < TEST_PROCESSES; u++)
	{
		const uint uResult = StartApplication(GetApplicationPath(), sArguments, &Ids[u]);
		Report(uResult == PROCESS_EXITED, "Starting a process that adds", StartErrorText(uResult), "starts");
	}
	int iResult = SQLITE_OK;
	for(int i = 0; i < TEST_ADDS && iResult == SQLITE_OK; i++)
	{
		iResult = sqlite3_exec(pDb, "UPDATE c SET n = n + 1", NULL, NULL, NULL);
	}
	Report(iResult == SQLITE_OK, "Adding at the same time as the processes", sqlite3_errstr(iResult), "OK");
	//A started process is gone once it exited, and its exit code with it: then the number says if it did its part.
	for(uint u = 0; u < TEST_PROCESSES; u++)
	{
		int iExitCode = -1;
		const uint uResult = WaitProcess(Ids[u], 120000, &iExitCode);
		Report((uResult == PROCESS_EXITED && iExitCode == 0) || uResult == PROCESS_NOT_FOUND, "A process that adds",
			StartErrorText(uResult), "exits with 0");
	}
	char sExpected[16];
	itoa(TEST_ADDS * (TEST_PROCESSES + 1), sExpected);
	Check(pDb, "SELECT n FROM c", sExpected);
	printf("%d processes, %d transactions each, on one database: %u ms\n", TEST_PROCESSES + 1, TEST_ADDS, GetTickCount() - uStart);
	sqlite3_close(pDb);
	FileSystem::DeleteFile(sPath);
}

//A thread of TestThreads(): adds rows to a shared connection, or to its own one.
static int ThreadWork(void *pArgument)
{
	THREADTEST *pTest = (THREADTEST *)pArgument;
	sqlite3 *pDb = pTest->pDb;
	if(!pDb && sqlite3_open(pTest->sPath, &pDb) != SQLITE_OK)
	{
		AtomicAdd(&pTest->uFailed, 1);
		return 1;
	}
	sqlite3_busy_timeout(pDb, 20000);
	for(int i = 0; i < TEST_THREAD_ADDS; i++)
	{
		if(sqlite3_exec(pDb, "INSERT INTO w(thread) VALUES (1); UPDATE c SET n = n + 1;", NULL, NULL, NULL) != SQLITE_OK)
		{
			AtomicAdd(&pTest->uFailed, 1);
			break;
		}
	}
	if(!pTest->pDb)
	{
		sqlite3_close(pDb);
	}
	return 0;
}

//Threads that use one connection together, and threads with a connection each to the same file.
static void TestThreads(const char *sDirectory)
{
	char sPath[APPLICATION_MAX_PATH], sExpected[16];
	snprintf(sPath, sizeof(sPath), "%s\\Threads.db", sDirectory);
	sqlite3 *pDb = OpenFile(sPath);
	Run(pDb, "CREATE TABLE w(thread INTEGER); CREATE TABLE c(n INTEGER); INSERT INTO c VALUES (0);");

	for(int iShared = 1; iShared >= 0; iShared--)
	{
		THREADTEST Test;
		Test.pDb = iShared ? pDb : NULL;
		Test.sPath = sPath;
		Test.uFailed = 0;
		const uint uStart = GetTickCount();
		uint Ids[TEST_THREADS];
		uint uStarted = 0;
		for(uint u = 0; u < TEST_THREADS; u++)
		{
			uStarted += CreateThread(ThreadWork, &Test, &Ids[uStarted], TEST_THREAD_STACK) ? 1 : 0;
		}
		for(uint u = 0; u < uStarted; u++)
		{
			WaitThread(Ids[u], WAIT_FOREVER, NULL);
		}
		Report(uStarted == TEST_THREADS && Test.uFailed == 0, iShared ? "Threads with one connection" : "Threads with a connection each",
			"failed", "all worked");
		printf("%d threads with %s: %u ms\n", TEST_THREADS, iShared ? "one connection" : "a connection each", GetTickCount() - uStart);
		itoa(TEST_THREAD_ADDS * TEST_THREADS * (iShared ? 1 : 2), sExpected);
		Check(pDb, "SELECT count(*) FROM w", sExpected);
		Check(pDb, "SELECT n FROM c", sExpected);
	}
	Check(pDb, "PRAGMA integrity_check", "ok");
	sqlite3_close(pDb);
	Report(sqlite3_threadsafe() == 1, "sqlite3_threadsafe()", "not 1", "1");
	FileSystem::DeleteFile(sPath);
}

//For TestProcesses(), in another process.
static int Add(const char *sPath, int iCount)
{
	sqlite3 *pDb = NULL;
	if(sqlite3_open(sPath, &pDb) != SQLITE_OK)
	{
		printf("add: %s\n", sqlite3_errmsg(pDb));
		return 1;
	}
	sqlite3_busy_timeout(pDb, 20000);
	for(int i = 0; i < iCount; i++)
	{
		if(sqlite3_exec(pDb, "UPDATE c SET n = n + 1", NULL, NULL, NULL) != SQLITE_OK)
		{
			printf("add: %s\n", sqlite3_errmsg(pDb));
			return 1;
		}
	}
	sqlite3_close(pDb);
	return 0;
}

//The stack of the first thread starts small, and the kernel adds pages when it is used: SQLite needs that for deep expressions.
//The classes of SQLite.h: parameters of every type, reading by name, and the errors that are values and not exceptions.
static void TestWrapper(void)
{
	SQLite Db;
	Expect(!Db.IsOpen() && !Db.Execute("SELECT 1;") && *Db.GetError(), "class: Execute() on a database that is not open fails");
	Expect(Db.Open(":memory:") && Db.IsOpen(), "class: Open()");
	Expect(Db.ExecuteScript("CREATE TABLE T (Id INTEGER PRIMARY KEY, S TEXT, I INTEGER, D REAL); CREATE TABLE U (A);"), "class: ExecuteScript()");

	SQLiteParameters P;
	P.Add("@S", "it's \"quoted\"; DROP TABLE T; --");
	P.Add("@I", (long long)5000000000LL);
	P.Add("@D", 0.1);
	Expect(Db.Execute("INSERT INTO T (S, I, D) VALUES (@S, @I, @D);", &P), "class: Execute() with text, 64 bits and a double");
	Expect(Db.GetLastInsertId() == 1 && Db.GetLastRowCount() == 1, "class: GetLastInsertId() and GetLastRowCount()");

	P.Clear();
	P.AddNull("@S");
	P.Add("@I", -7);
	P.Add("@D", 2.5f);
	Expect(Db.Execute("INSERT INTO T (S, I, D) VALUES (@S, @I, @D);", &P), "class: Execute() with NULL");
	Expect(Db.GetLastInsertId() == 2, "class: GetLastInsertId() of the second");

	SQLiteRecordSet Rows;
	Expect(Db.ExecuteQuery(&Rows, "SELECT Id, S, I, D FROM T ORDER BY Id;"), "class: ExecuteQuery()");
	Expect(Rows.GetFieldCount() == 4 && Rows.HasField("s") && !Rows.HasField("Nothing") && strcmp(Rows.GetFieldName(3), "D") == 0 && !Rows.GetFieldName(4), "class: fields");
	Expect(Rows.GetInt("Id") == 0 && *Rows.GetError(), "class: a get before Next() fails");
	Expect(Rows.Next() && Rows.GetInt("id") == 1, "class: first row, a name without its case");
	Expect(strcmp(Rows.GetString("S"), "it's \"quoted\"; DROP TABLE T; --") == 0 && !Rows.IsNull("S"), "class: text came back as it was put in");
	Expect(Rows.GetInt64("I") == 5000000000LL, "class: 64 bits");
	Expect(Rows.GetDouble("D") == 0.1, "class: double");
	Expect(Rows.Next() && Rows.IsNull("S") && *Rows.GetString("S") == '\0' && Rows.GetInt("I") == -7 && Rows.GetDouble("D") == 2.5, "class: second row, NULL and the values");
	Expect(!Rows.Next(), "class: no third row");
	Rows.Close();

	P.Clear();
	P.Add("@Min", 1);
	Expect(Db.ExecuteQuery(&Rows, "SELECT count(*) AS N FROM T WHERE Id > @Min;", &P) && Rows.Next() && Rows.GetInt("N") == 1, "class: a record set is used again");
	Rows.GetInt("Missing");
	Expect(strncmp(Rows.GetError(), "Field not found", 15) == 0, "class: a field that is not there");
	Rows.Close();

	P.Clear();
	P.Add("@Nothing", 1);
	Expect(!Db.Execute("DELETE FROM T WHERE Id = @Id;", &P) && strncmp(Db.GetError(), "Parameter not found", 19) == 0, "class: a parameter that the statement does not have");
	Expect(!Db.Execute("SELEKT 1;") && strncmp(Db.GetError(), "Error preparing", 15) == 0, "class: SQL with an error");
	Expect(!Db.Execute("SELECT 1;") && strncmp(Db.GetError(), "Execute() does not give rows", 28) == 0, "class: Execute() with a query");
	Expect(!Db.Execute("INSERT INTO T (Id) VALUES (1);") && strncmp(Db.GetError(), "Error executing statement: UNIQUE", 33) == 0, "class: a constraint");
	Expect(Db.Execute("") == false && *Db.GetError(), "class: an empty statement");

	//Parameters grow: 200 of them, and a name of 100 characters.
	char *sSql = (char *)malloc(4096);
	char sLong[128];
	P.Clear();
	strcpy(sSql, "SELECT 0");
	long long iSum = 0;
	for(int i = 0; i < 200; i++)
	{
		char sName[16];
		snprintf(sName, sizeof(sName), "@P%d", i);
		P.Add(sName, i);
		strcat(sSql, " + ");
		strcat(sSql, sName);
		iSum += i;
	}
	strcat(sSql, " AS N;");
	Expect(Db.ExecuteQuery(&Rows, sSql, &P) && Rows.Next() && Rows.GetInt64("N") == iSum, "class: 200 parameters");
	Rows.Close();
	free(sSql);
	strcpy(sLong, "@");
	for(int i = 0; i < 100; i++)
	{
		strcat(sLong, "N");
	}
	P.Clear();
	P.Add(sLong, 41);
	char sLongSql[160];
	snprintf(sLongSql, sizeof(sLongSql), "SELECT %s + 1 AS N;", sLong);
	Expect(Db.ExecuteQuery(&Rows, sLongSql, &P) && Rows.Next() && Rows.GetInt("N") == 42, "class: a name of 100 characters");
	Rows.Close();

	//Blobs: with zero bytes inside, empty, NULL, and larger than a page.
	Expect(Db.Execute("CREATE TABLE B (Id INTEGER PRIMARY KEY, Data BLOB);"), "class: a table for blobs");
	const unsigned char Small[6] = { 1, 0, 2, 0, 255, 3 };
	unsigned char *pBig = (unsigned char *)malloc(300000);
	for(uint u = 0; u < 300000; u++)
	{
		pBig[u] = (unsigned char)(u * 7 + (u >> 8));
	}
	P.Clear();
	P.AddBlob("@Data", Small, sizeof(Small));
	Expect(Db.Execute("INSERT INTO B (Data) VALUES (@Data);", &P), "class: a blob with zero bytes");
	P.Clear();
	P.AddBlob("@Data", Small, 0);
	Expect(Db.Execute("INSERT INTO B (Data) VALUES (@Data);", &P), "class: an empty blob");
	P.Clear();
	P.AddBlob("@Data", NULL, 0);
	Expect(Db.Execute("INSERT INTO B (Data) VALUES (@Data);", &P), "class: a blob that is NULL");
	P.Clear();
	P.AddBlob("@Data", pBig, 300000);
	Expect(Db.Execute("INSERT INTO B (Data) VALUES (@Data);", &P), "class: a blob of 300000 bytes");

	Expect(Db.ExecuteQuery(&Rows, "SELECT Id, Data, typeof(Data) AS T FROM B ORDER BY Id;"), "class: query of blobs");
	ui64 uBytes = 99;
	Expect(Rows.Next() && Rows.GetBlob("Data", &uBytes) && uBytes == 6 && memcmp((void *)Rows.GetBlob("Data"), (void *)Small, 6) == 0 && Rows.GetSize("Data") == 6, "class: the blob with zero bytes came back");
	Expect(Rows.Next() && !Rows.IsNull("Data") && Rows.GetSize("Data") == 0 && strcmp(Rows.GetString("T"), "blob") == 0, "class: the empty blob is not NULL");
	Expect(Rows.Next() && Rows.IsNull("Data") && !Rows.GetBlob("Data", &uBytes) && uBytes == 0, "class: the NULL blob");
	Expect(Rows.Next() && Rows.GetSize("Data") == 300000 && memcmp((void *)Rows.GetBlob("Data"), pBig, 300000) == 0, "class: the large blob came back");
	free(pBig);
	Rows.Close();

	P.Clear();
	P.Add("@Id", 2);
	Expect(Db.Begin() && Db.Execute("DELETE FROM T WHERE Id = @Id;", &P) && Db.GetLastRowCount() == 1 && Db.Rollback(), "class: Begin(), Execute() and Rollback()");
	Expect(Db.ExecuteQuery(&Rows, "SELECT count(*) AS N FROM T;") && Rows.Next() && Rows.GetInt("N") == 2, "class: the rollback kept the row");
	Expect(Db.Begin() && Db.Execute("DELETE FROM T WHERE Id = @Id;", &P) && Db.Commit(), "class: Begin() and Commit()");
	Rows.Close();
	Expect(Db.ExecuteQuery(&Rows, "SELECT count(*) AS N FROM T;") && Rows.Next() && Rows.GetInt("N") == 1, "class: the commit deleted the row");
	Rows.Close();

	Expect(!Db.Open("C:\\Nothing\\There\\Is.db") && *Db.GetError() && !Db.IsOpen(), "class: Open() of a path that is not there");
}

static void TestStack(void)
{
	int iExitCode = -1;
	uint uResult = RunApplication(GetApplicationPath(), "stack 4096", &iExitCode);
	Report(uResult == PROCESS_EXITED && iExitCode == 0, "4 MB of stack", StartErrorText(uResult), "exits");
	uResult = RunApplication(GetApplicationPath(), "stack 9000", &iExitCode);
	Report(uResult == PROCESS_CRASHED, "9000 KB of stack", StartErrorText(uResult), "crashes");
}

//Each call has 1 KB on the stack. The sum is used, so that the compiler can not leave anything out.
static uint UseStack(uint uKilobytes)
{
	volatile byte Block[1024];
	for(uint u = 0; u < sizeof(Block); u++)
	{
		Block[u] = (byte)(u + uKilobytes);
	}
	return (uKilobytes > 1) ? Block[uKilobytes % sizeof(Block)] + UseStack(uKilobytes - 1) : Block[0];
}

//For TestCrash(), in another process: a small cache makes SQLite write to the database before the COMMIT.
static int Crash(const char *sPath)
{
	sqlite3 *pDb = NULL;
	if(sqlite3_open(sPath, &pDb) != SQLITE_OK
		|| sqlite3_exec(pDb, "PRAGMA cache_size = 10; BEGIN; UPDATE t SET name = printf('%.500c', 'x');"
			" INSERT INTO t(name) SELECT name FROM t;", NULL, NULL, NULL) != SQLITE_OK)
	{
		printf("crash: %s\n", sqlite3_errmsg(pDb));
		return 1;
	}
	Exit(7); //Without a COMMIT, and without closing anything.
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


extern "C" int ApplicationMain(void)
{
	const char *sArguments = GetArguments();
	char sWord[APPLICATION_MAX_PATH] = "";
	if(NextArgument(&sArguments, sWord, sizeof(sWord)) && strcmpi(sWord, "crash") == 0)
	{
		return NextArgument(&sArguments, sWord, sizeof(sWord)) ? Crash(sWord) : 1;
	}
	if(strcmpi(sWord, "add") == 0)
	{
		char sPath[APPLICATION_MAX_PATH];
		return (NextArgument(&sArguments, sPath, sizeof(sPath)) && NextArgument(&sArguments, sWord, sizeof(sWord)))
			? Add(sPath, atoi(sWord)) : 1;
	}
	if(strcmpi(sWord, "power") == 0)
	{
		return NextArgument(&sArguments, sWord, sizeof(sWord)) ? Power(sWord) : 1;
	}
	if(strcmpi(sWord, "large") == 0)
	{
		return NextArgument(&sArguments, sWord, sizeof(sWord)) ? TestLarge(sWord) : 1;
	}
	if(strcmpi(sWord, "stack") == 0)
	{
		const uint uKilobytes = NextArgument(&sArguments, sWord, sizeof(sWord)) ? (uint)atoi(sWord) : 0;
		printf("The stack: %u KB used, %u\n", uKilobytes, UseStack(uKilobytes));
		return 0;
	}

	printf("\n"); //The shell leaves the cursor after the command.
	char sDirectory[APPLICATION_MAX_PATH];
	AppSettings::GetPath("SQLTest", "", sDirectory);
	const uint uLength = strlen(sDirectory);
	if(uLength > 0 && sDirectory[uLength - 1] == '\\')
	{
		sDirectory[uLength - 1] = 0;
	}
	FileSystem::DeleteTree(sDirectory);
	FileSystem::CreateDirectory(sDirectory);

	const uint uStart = GetTickCount();
	TestValues();
	TestQueries();
	TestDepth();
	TestLocks(sDirectory);
	TestRandom(sDirectory);
	TestFile(sDirectory);
	TestAttach(sDirectory);
	TestCrash(sDirectory);
	TestProcesses(sDirectory);
	TestThreads(sDirectory);
	TestWrapper();
	TestStack();
	printf("%d tests passed, %d failed, in %u ms.\n", gPassed, gFailed, GetTickCount() - uStart);
	return gFailed ? 1 : 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
