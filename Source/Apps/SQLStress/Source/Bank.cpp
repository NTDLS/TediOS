////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SQLSTRESS_BANK_CPP_
#define _SQLSTRESS_BANK_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The bank of Stress.h, and the workers that use it: each thread of a worker process has a connection of its own and does
        random operations until the time is up. What goes wrong is written to the table errors, and what each thread did to
        the table stats, so that the process that started them can see it.
    With bShared, the first two threads share one connection. A transaction of one thread would then also contain the statements
        of the other, so those two only use statements that keep the sums right on their own.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Stress.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define OP_DEADLOCK		1000	//An operation result: SQLITE_BUSY at once, in a deferred transaction.
#define OP_NO_WORKER	1001	//An operation result: the worker has no row in the table worker, so history would not agree.
#define JOIN_TRIES		10		//Of adding the row of a worker, each with the busy timeout.
#define NOTE_MAX		100		//Bytes of random text in a history row, as hex.
#define BATCH_SIZE		50		//Transfers in one large transaction.
#define PRUNE_SIZE		20		//History rows that are deleted at once.
#define SCRATCH_MAX		20000	//Bytes of a blob in the table scratch.

//A connection and the statements that transfers use again and again.
struct BANKCONN {
	sqlite3 *pDb;
	bool bOwn;				//Closed by the thread, or shared.
	sqlite3_stmt *pMove;	//(id, amount)
	sqlite3_stmt *pAuxMove;
	sqlite3_stmt *pHistory;	//(src, dst, amount, worker, note bytes)
	sqlite3_stmt *pRows;	//(worker)
	sqlite3_stmt *pOneMove;	//(src, dst, amount): a whole transfer in one statement, for shared connections.
};

struct WORKERTHREAD {
	const char *sPath;
	uint uEnd;				//GetTickCount() when it stops.
	bool bShared;			//Uses the shared connection.
	sqlite3 *pSharedDb;
	uint uSeed;
	WORKERSTATS Stats;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static const char *sSchema =
	"CREATE TABLE account(id INTEGER PRIMARY KEY, balance INTEGER NOT NULL);"
	"CREATE TABLE history(id INTEGER PRIMARY KEY, src INTEGER NOT NULL, dst INTEGER NOT NULL, amount INTEGER NOT NULL,"
		" worker INTEGER NOT NULL, note TEXT);"
	"CREATE INDEX history_worker ON history(worker, id);"
	"CREATE TABLE worker(id INTEGER PRIMARY KEY, rows INTEGER NOT NULL);"
	"CREATE TABLE stats(worker INTEGER, transactions INTEGER, rollbacks INTEGER, busy INTEGER, deadlocks INTEGER,"
		" failures INTEGER, violations INTEGER, maxtime INTEGER);"
	"CREATE TABLE errors(worker INTEGER, what TEXT);"
	"CREATE TABLE scratch(id INTEGER PRIMARY KEY, worker INTEGER NOT NULL, data BLOB);"
	"CREATE TABLE aux.account(id INTEGER PRIMARY KEY, balance INTEGER NOT NULL);";

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A new bank, also when there was one.
bool CreateBank(const char *sPath)
{
	DeleteDatabase(sPath);
	sqlite3 *pDb = OpenBank(sPath);
	if(!pDb)
	{
		return false;
	}
	char *sFill = sqlite3_mprintf(
		"WITH RECURSIVE n(i) AS (SELECT 1 UNION ALL SELECT i + 1 FROM n WHERE i < %d) INSERT INTO main.account SELECT i, %d FROM n;"
		"WITH RECURSIVE n(i) AS (SELECT 1 UNION ALL SELECT i + 1 FROM n WHERE i < %d) INSERT INTO aux.account SELECT i, %d FROM n;",
		BANK_ACCOUNTS, BANK_START, BANK_AUX_ACCOUNTS, BANK_START);
	const bool bDone = Exec(pDb, "BEGIN") == SQLITE_OK && Exec(pDb, sSchema) == SQLITE_OK && Exec(pDb, sFill) == SQLITE_OK
		&& Exec(pDb, "COMMIT") == SQLITE_OK;
	if(!bDone)
	{
		printf("Making the bank: %s\n", sqlite3_errmsg(pDb));
	}
	sqlite3_free(sFill);
	sqlite3_close(pDb);
	return bDone;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The main database with aux attached, and the busy timeout. NULL if that did not work.
sqlite3 *OpenBank(const char *sPath)
{
	char sAux[STRESS_PATH_SIZE];
	AuxPath(sPath, sAux);
	sqlite3 *pDb = NULL;
	if(sqlite3_open(sPath, &pDb) != SQLITE_OK)
	{
		printf("Opening %s: %s\n", sPath, sqlite3_errmsg(pDb));
		sqlite3_close(pDb);
		return NULL;
	}
	sqlite3_busy_timeout(pDb, BANK_BUSY_TIMEOUT);
	char *sAttach = sqlite3_mprintf("ATTACH %Q AS aux", sAux);
	const int iResult = Exec(pDb, sAttach);
	sqlite3_free(sAttach);
	if(iResult != SQLITE_OK)
	{
		printf("Attaching %s: %s\n", sAux, sqlite3_errmsg(pDb));
		sqlite3_close(pDb);
		return NULL;
	}
	return pDb;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Reads both sums in one transaction. BANK_*, with what was wrong in sProblem.
int CheckBank(sqlite3 *pDb, char *sProblem, uint uMaxSize)
{
	sProblem[0] = '\0';
	sqlite3_stmt *pStatement = NULL;
	int iResult = sqlite3_prepare_v2(pDb,
		"SELECT (SELECT sum(balance) FROM main.account) + (SELECT sum(balance) FROM aux.account),"
		" (SELECT count(*) FROM history), (SELECT sum(rows) FROM worker)", -1, &pStatement, NULL);
	//An explicit transaction, so that it is also right across statements: SQLite holds the locks of both files until COMMIT.
	if(iResult == SQLITE_OK)
	{
		iResult = Exec(pDb, "BEGIN");
	}
	if(iResult == SQLITE_OK)
	{
		iResult = sqlite3_step(pStatement);
	}
	int iBank = BANK_OK;
	if(iResult == SQLITE_ROW)
	{
		const sqlite3_int64 iTotal = sqlite3_column_int64(pStatement, 0);
		const sqlite3_int64 iHistory = sqlite3_column_int64(pStatement, 1);
		const sqlite3_int64 iRows = sqlite3_column_int64(pStatement, 2);
		if(iTotal != BANK_TOTAL || iHistory != iRows)
		{
			snprintf(sProblem, uMaxSize, "the money is %lld instead of %d, history has %lld rows and the workers %lld",
				iTotal, BANK_TOTAL, iHistory, iRows);
			iBank = BANK_WRONG;
		}
	}
	else{
		snprintf(sProblem, uMaxSize, "%s", sqlite3_errmsg(pDb));
		iBank = (iResult == SQLITE_BUSY) ? BANK_BUSY : BANK_ERROR;
	}
	sqlite3_finalize(pStatement);
	if(!sqlite3_get_autocommit(pDb))
	{
		Exec(pDb, "COMMIT");
	}
	if(!sqlite3_get_autocommit(pDb))
	{
		Exec(pDb, "ROLLBACK");
	}
	return iBank;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void CloseConnection(BANKCONN *pConn)
{
	sqlite3_finalize(pConn->pMove);
	sqlite3_finalize(pConn->pAuxMove);
	sqlite3_finalize(pConn->pHistory);
	sqlite3_finalize(pConn->pRows);
	sqlite3_finalize(pConn->pOneMove);
	if(pConn->bOwn)
	{
		sqlite3_close(pConn->pDb);
	}
	memset(pConn, 0, sizeof(BANKCONN));
}

//A connection of its own, or the statements on the shared one. False if that did not work.
static bool OpenConnection(WORKERTHREAD *pThread, BANKCONN *pConn)
{
	memset(pConn, 0, sizeof(BANKCONN));
	pConn->bOwn = !pThread->bShared;
	pConn->pDb = pThread->bShared ? pThread->pSharedDb : OpenBank(pThread->sPath);
	if(!pConn->pDb)
	{
		return false;
	}
	sqlite3 *pDb = pConn->pDb;
	if(sqlite3_prepare_v2(pDb, "UPDATE main.account SET balance = balance + ?2 WHERE id = ?1", -1, &pConn->pMove, NULL) != SQLITE_OK
		|| sqlite3_prepare_v2(pDb, "UPDATE aux.account SET balance = balance + ?2 WHERE id = ?1", -1, &pConn->pAuxMove, NULL) != SQLITE_OK
		|| sqlite3_prepare_v2(pDb, "INSERT INTO history(src, dst, amount, worker, note)"
			" VALUES (?1, ?2, ?3, ?4, CASE WHEN ?5 > 0 THEN hex(randomblob(?5)) END)", -1, &pConn->pHistory, NULL) != SQLITE_OK
		|| sqlite3_prepare_v2(pDb, "UPDATE worker SET rows = rows + 1 WHERE id = ?1", -1, &pConn->pRows, NULL) != SQLITE_OK
		|| sqlite3_prepare_v2(pDb, "UPDATE main.account SET balance = balance + CASE id WHEN ?1 THEN -?3 ELSE ?3 END"
			" WHERE id IN (?1, ?2)", -1, &pConn->pOneMove, NULL) != SQLITE_OK)
	{
		printf("Preparing: %s\n", sqlite3_errmsg(pDb));
		CloseConnection(pConn);
		return false;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Runs a prepared statement once. SQLITE_OK if it was done.
static int Step(sqlite3_stmt *pStatement)
{
	const int iResult = sqlite3_step(pStatement);
	sqlite3_reset(pStatement);
	return (iResult == SQLITE_DONE || iResult == SQLITE_ROW) ? SQLITE_OK : iResult;
}

//Moves money from one account to another, in the transaction that is open. With bCross, one of them is in aux.
static int Transfer(BANKCONN *pConn, uint uWorker, uint *pRandom, bool bCross)
{
	const int iSource = (int)(Random(pRandom) % BANK_ACCOUNTS) + 1;
	int iTarget = (int)(Random(pRandom) % (bCross ? BANK_AUX_ACCOUNTS : BANK_ACCOUNTS)) + 1;
	if(!bCross && iTarget == iSource)
	{
		iTarget = iTarget % BANK_ACCOUNTS + 1;
	}
	const int iAmount = (int)(Random(pRandom) % 100) + 1;
	const bool bToAux = bCross && (Random(pRandom) & 1);

	//Into aux or out of it: aux ids are negative in history.
	sqlite3_stmt *pFrom = (bCross && !bToAux) ? pConn->pAuxMove : pConn->pMove;
	sqlite3_stmt *pTo = (bCross && bToAux) ? pConn->pAuxMove : pConn->pMove;
	sqlite3_bind_int(pFrom, 1, bCross && !bToAux ? iTarget : iSource);
	sqlite3_bind_int(pFrom, 2, -iAmount);
	int iResult = Step(pFrom);
	if(iResult == SQLITE_OK)
	{
		sqlite3_bind_int(pTo, 1, bCross && !bToAux ? iSource : iTarget);
		sqlite3_bind_int(pTo, 2, iAmount);
		iResult = Step(pTo);
	}
	if(iResult == SQLITE_OK)
	{
		sqlite3_bind_int(pConn->pHistory, 1, (bCross && !bToAux) ? -iTarget : iSource);
		sqlite3_bind_int(pConn->pHistory, 2, (bCross && bToAux) ? -iTarget : (bCross ? iSource : iTarget));
		sqlite3_bind_int(pConn->pHistory, 3, iAmount);
		sqlite3_bind_int(pConn->pHistory, 4, (int)uWorker);
		sqlite3_bind_int(pConn->pHistory, 5, (int)(Random(pRandom) % NOTE_MAX));
		iResult = Step(pConn->pHistory);
	}
	if(iResult == SQLITE_OK)
	{
		sqlite3_bind_int(pConn->pRows, 1, (int)uWorker);
		iResult = Step(pConn->pRows);
		iResult = (iResult == SQLITE_OK && sqlite3_changes(pConn->pDb) != 1) ? OP_NO_WORKER : iResult;
	}
	return iResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Transfers in a transaction that locks for writing at the start, then COMMIT or, with bRollback, ROLLBACK.
static int TransferTransaction(BANKCONN *pConn, uint uWorker, uint *pRandom, uint uCount, bool bCross, bool bRollback)
{
	int iResult = Exec(pConn->pDb, "BEGIN IMMEDIATE");
	for(uint u = 0; u < uCount && iResult == SQLITE_OK; u++)
	{
		iResult = Transfer(pConn, uWorker, pRandom, bCross);
	}
	return (iResult == SQLITE_OK) ? Exec(pConn->pDb, bRollback ? "ROLLBACK" : "COMMIT") : iResult;
}

//Reads first, and wants to write later. Two of these keep each other out, and SQLite says so at once.
static int DeferredTransfer(BANKCONN *pConn, uint uWorker, uint *pRandom)
{
	int iResult = Exec(pConn->pDb, "BEGIN");
	if(iResult == SQLITE_OK)
	{
		sqlite3_int64 iBalance = QueryNumber(pConn->pDb, "SELECT balance FROM account WHERE id = 1");
		iResult = (iBalance == -1 && sqlite3_errcode(pConn->pDb) != SQLITE_OK) ? sqlite3_errcode(pConn->pDb) : SQLITE_OK;
	}
	if(iResult == SQLITE_OK)
	{
		iResult = Transfer(pConn, uWorker, pRandom, false);
		if(iResult == SQLITE_BUSY)
		{
			return OP_DEADLOCK;
		}
	}
	if(iResult == SQLITE_OK)
	{
		iResult = Exec(pConn->pDb, "COMMIT");
	}
	return iResult;
}

//A savepoint that is undone, and one that is kept.
static int SavepointTransfer(BANKCONN *pConn, uint uWorker, uint *pRandom)
{
	int iResult = Exec(pConn->pDb, "BEGIN IMMEDIATE; SAVEPOINT a");
	if(iResult == SQLITE_OK)
	{
		iResult = Transfer(pConn, uWorker, pRandom, false);
	}
	if(iResult == SQLITE_OK)
	{
		iResult = Exec(pConn->pDb, "ROLLBACK TO a");
	}
	if(iResult == SQLITE_OK)
	{
		iResult = Transfer(pConn, uWorker, pRandom, true);
	}
	return (iResult == SQLITE_OK) ? Exec(pConn->pDb, "RELEASE a; COMMIT") : iResult;
}

//Deletes the oldest history rows of the worker, and counts that.
static int Prune(BANKCONN *pConn, uint uWorker)
{
	char *sSql = sqlite3_mprintf("BEGIN IMMEDIATE;"
		"DELETE FROM history WHERE id IN (SELECT id FROM history WHERE worker = %u ORDER BY id LIMIT %d);"
		"UPDATE worker SET rows = rows - changes() WHERE id = %u; COMMIT", uWorker, PRUNE_SIZE, uWorker);
	const int iResult = Exec(pConn->pDb, sSql);
	sqlite3_free(sSql);
	return iResult;
}

//A blob with overflow pages, and the old ones of the worker go: pages are freed and used again all the time.
static int Scratch(BANKCONN *pConn, uint uWorker, uint *pRandom)
{
	char *sSql = sqlite3_mprintf("BEGIN IMMEDIATE; INSERT INTO scratch(worker, data) VALUES (%u, randomblob(%u));"
		"DELETE FROM scratch WHERE worker = %u AND id < (SELECT max(id) FROM scratch WHERE worker = %u) - 3; COMMIT",
		uWorker, Random(pRandom) % SCRATCH_MAX, uWorker, uWorker);
	const int iResult = Exec(pConn->pDb, sSql);
	sqlite3_free(sSql);
	return iResult;
}

//A query that sorts and groups, with temporary tables in memory.
static int Report(BANKCONN *pConn)
{
	sqlite3_stmt *pStatement = NULL;
	int iResult = sqlite3_prepare_v2(pConn->pDb, "SELECT h.worker, count(*), sum(h.amount), max(a.balance) FROM history h"
		" JOIN account a ON a.id = h.dst GROUP BY h.worker ORDER BY 3 DESC LIMIT 5", -1, &pStatement, NULL);
	while(iResult == SQLITE_OK && (iResult = sqlite3_step(pStatement)) == SQLITE_ROW)
	{
		iResult = SQLITE_OK;
	}
	sqlite3_finalize(pStatement);
	return (iResult == SQLITE_DONE) ? SQLITE_OK : iResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Writes what went wrong to the table errors, and displays it.
static void Failed(BANKCONN *pConn, WORKERTHREAD *pThread, const char *sWhat, int iResult, const char *sMessage)
{
	pThread->Stats.uFailures++;
	printf("Worker %u, %s: %d %s\n", pThread->Stats.uId, sWhat, iResult, sMessage);
	char *sSql = sqlite3_mprintf("INSERT INTO errors VALUES (%u, '%q: %d %q')", pThread->Stats.uId, sWhat, iResult, sMessage);
	Exec(pConn->pDb, sSql);
	sqlite3_free(sSql);
}

//One random operation of a thread that has a connection of its own. Returns what happened, and whether it was a transaction.
static int OwnOperation(BANKCONN *pConn, WORKERTHREAD *pThread, uint *pRandom, const char **sWhat, bool *bCommitted)
{
	const uint uWorker = pThread->Stats.uId;
	const uint uOperation = Random(pRandom) % 100;
	char sProblem[160];
	*bCommitted = true;

	if(uOperation < 30)
	{
		*sWhat = "transfer";
		return TransferTransaction(pConn, uWorker, pRandom, 1, false, false);
	}
	if(uOperation < 40)
	{
		*sWhat = "deferred transfer";
		return DeferredTransfer(pConn, uWorker, pRandom);
	}
	if(uOperation < 55)
	{
		*sWhat = "check";
		*bCommitted = false;
		const int iBank = CheckBank(pConn->pDb, sProblem, sizeof(sProblem));
		if(iBank == BANK_WRONG)
		{
			pThread->Stats.uViolations++;
			Failed(pConn, pThread, "check", 0, sProblem);
		}
		return (iBank == BANK_BUSY) ? SQLITE_BUSY : (iBank == BANK_ERROR) ? SQLITE_ERROR : SQLITE_OK;
	}
	if(uOperation < 60)
	{
		*sWhat = "batch";
		return TransferTransaction(pConn, uWorker, pRandom, BATCH_SIZE, (Random(pRandom) & 3) == 0, false);
	}
	if(uOperation < 65)
	{
		*sWhat = "rollback";
		*bCommitted = false;
		const int iResult = TransferTransaction(pConn, uWorker, pRandom, 3, true, true);
		pThread->Stats.uRollbacks += (iResult == SQLITE_OK);
		return iResult;
	}
	if(uOperation < 70)
	{
		*sWhat = "savepoint";
		return SavepointTransfer(pConn, uWorker, pRandom);
	}
	if(uOperation < 75)
	{
		*sWhat = "prune";
		return Prune(pConn, uWorker);
	}
	if(uOperation < 82)
	{
		*sWhat = "cross transfer";
		return TransferTransaction(pConn, uWorker, pRandom, 1, true, false);
	}
	if(uOperation < 85)
	{
		*sWhat = "reopen";
		*bCommitted = false;
		CloseConnection(pConn);
		return OpenConnection(pThread, pConn) ? SQLITE_OK : SQLITE_CANTOPEN;
	}
	if(uOperation < 87)
	{
		//Every other connection has to prepare its statements again.
		*sWhat = "schema change";
		return Exec(pConn->pDb, (Random(pRandom) & 1) ? "CREATE INDEX IF NOT EXISTS history_amount ON history(amount)"
			: "DROP INDEX IF EXISTS history_amount");
	}
	if(uOperation < 92)
	{
		*sWhat = "report";
		*bCommitted = false;
		return Report(pConn);
	}
	if(uOperation < 99 || uWorker % 8 != 0 || Random(pRandom) % 4 != 0)
	{
		*sWhat = "scratch";
		return Scratch(pConn, uWorker, pRandom);
	}
	*sWhat = "vacuum";
	return Exec(pConn->pDb, "VACUUM");
}

//One random operation on the shared connection: each statement keeps the sums right on its own.
static int SharedOperation(BANKCONN *pConn, WORKERTHREAD *pThread, uint *pRandom, const char **sWhat, bool *bCommitted)
{
	*bCommitted = false;
	if(Random(pRandom) % 3 != 0)
	{
		*sWhat = "shared transfer";
		*bCommitted = true;
		const int iSource = (int)(Random(pRandom) % BANK_ACCOUNTS) + 1;
		sqlite3_bind_int(pConn->pOneMove, 1, iSource);
		sqlite3_bind_int(pConn->pOneMove, 2, iSource % BANK_ACCOUNTS + 1);
		sqlite3_bind_int(pConn->pOneMove, 3, (int)(Random(pRandom) % 100) + 1);
		return Step(pConn->pOneMove);
	}
	*sWhat = "shared check";
	const sqlite3_int64 iTotal = QueryNumber(pConn->pDb,
		"SELECT (SELECT sum(balance) FROM main.account) + (SELECT sum(balance) FROM aux.account)");
	if(iTotal == -1)
	{
		return sqlite3_errcode(pConn->pDb);
	}
	if(iTotal != BANK_TOTAL)
	{
		char sProblem[64];
		snprintf(sProblem, sizeof(sProblem), "the money is %lld", iTotal);
		pThread->Stats.uViolations++;
		Failed(pConn, pThread, "shared check", 0, sProblem);
	}
	return SQLITE_OK;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A thread of a worker process.
static int WorkerThread(void *pArgument)
{
	WORKERTHREAD *pThread = (WORKERTHREAD *)pArgument;
	uint uRandom = pThread->uSeed;
	BANKCONN Conn;
	if(!OpenConnection(pThread, &Conn))
	{
		pThread->Stats.uFailures++;
		return 1;
	}
	//When many start at once, the busy timeout can be over before it gets a turn.
	char *sSql = sqlite3_mprintf("INSERT OR IGNORE INTO worker VALUES (%u, 0)", pThread->Stats.uId);
	int iJoined = SQLITE_BUSY;
	for(uint uTry = 0; uTry < JOIN_TRIES && iJoined == SQLITE_BUSY; uTry++)
	{
		iJoined = Exec(Conn.pDb, sSql);
		pThread->Stats.uBusy += (iJoined == SQLITE_BUSY);
	}
	sqlite3_free(sSql);
	if(iJoined != SQLITE_OK)
	{
		Failed(&Conn, pThread, "joining", iJoined, sqlite3_errmsg(Conn.pDb));
		CloseConnection(&Conn);
		return 1;
	}

	while((int)(GetTickCount() - pThread->uEnd) < 0 && !Keyboard::KillCommand())
	{
		const char *sWhat = "";
		bool bCommitted = false;
		const uint uStart = GetTickCount();
		const int iResult = pThread->bShared ? SharedOperation(&Conn, pThread, &uRandom, &sWhat, &bCommitted)
			: OwnOperation(&Conn, pThread, &uRandom, &sWhat, &bCommitted);
		const uint uTime = GetTickCount() - uStart;

		if(Conn.pDb && !pThread->bShared && !sqlite3_get_autocommit(Conn.pDb))
		{
			Exec(Conn.pDb, "ROLLBACK"); //After an error in the middle.
		}
		if(iResult == SQLITE_OK)
		{
			pThread->Stats.uTransactions += bCommitted;
			pThread->Stats.uMaxTime = (uTime > pThread->Stats.uMaxTime) ? uTime : pThread->Stats.uMaxTime;
		}
		else if(iResult == OP_DEADLOCK)
		{
			pThread->Stats.uDeadlocks++;
		}
		else if(iResult == SQLITE_BUSY)
		{
			pThread->Stats.uBusy++;
		}
		else if(iResult == OP_NO_WORKER)
		{
			Failed(&Conn, pThread, sWhat, iResult, "the worker has no row in the table worker");
		}
		else if(!Conn.pDb)
		{
			pThread->Stats.uFailures++;
			printf("Worker %u, %s: could not open the bank again\n", pThread->Stats.uId, sWhat);
			return 1;
		}
		else{
			Failed(&Conn, pThread, sWhat, iResult, sqlite3_errmsg(Conn.pDb));
		}
	}
	CloseConnection(&Conn);
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//"sqlstress worker": the threads of one process, until the time is up. Then each writes what it did to the table stats.
int RunWorkers(const char *sPath, uint uFirstId, uint uThreads, uint uSeconds, bool bShared)
{
	uThreads = (uThreads > BANK_MAX_THREADS) ? BANK_MAX_THREADS : (uThreads ? uThreads : 1);
	sqlite3 *pShared = bShared ? OpenBank(sPath) : NULL;
	if(bShared && !pShared)
	{
		return 1;
	}

	WORKERTHREAD Threads[BANK_MAX_THREADS];
	uint Ids[BANK_MAX_THREADS];
	uint uStarted = 0;
	const uint uEnd = GetTickCount() + uSeconds * 1000;
	for(uint u = 0; u < uThreads; u++)
	{
		WORKERTHREAD *pThread = &Threads[u];
		memset(pThread, 0, sizeof(WORKERTHREAD));
		pThread->sPath = sPath;
		pThread->uEnd = uEnd;
		pThread->bShared = bShared && u < 2;
		pThread->pSharedDb = pShared;
		pThread->uSeed = (GetTickCount() * 2654435761u) ^ ((uFirstId + u) * 40503u) ^ 0x9E3779B9u;
		pThread->Stats.uId = uFirstId + u;
		if(CreateThread(WorkerThread, pThread, &Ids[uStarted], STRESS_STACK))
		{
			uStarted++;
		}
		else{
			printf("Worker %u: no thread\n", uFirstId + u);
		}
	}
	for(uint u = 0; u < uStarted; u++)
	{
		WaitThread(Ids[u], WAIT_FOREVER, NULL);
	}

	sqlite3 *pDb = OpenBank(sPath);
	uint uProblems = (uStarted != uThreads);
	for(uint u = 0; u < uThreads && pDb; u++)
	{
		const WORKERSTATS *pStats = &Threads[u].Stats;
		char *sSql = sqlite3_mprintf("INSERT INTO stats VALUES (%u, %u, %u, %u, %u, %u, %u, %u)", pStats->uId, pStats->uTransactions,
			pStats->uRollbacks, pStats->uBusy, pStats->uDeadlocks, pStats->uFailures, pStats->uViolations, pStats->uMaxTime);
		int iResult = SQLITE_BUSY;
		for(uint uTry = 0; uTry < 5 && iResult == SQLITE_BUSY; uTry++)
		{
			iResult = Exec(pDb, sSql);
		}
		sqlite3_free(sSql);
		uProblems += (iResult != SQLITE_OK) + pStats->uFailures + pStats->uViolations;
		printf("Worker %u: %u transactions, %u busy, %u deadlocks, %u failures, longest %u ms\n", pStats->uId, pStats->uTransactions,
			pStats->uBusy, pStats->uDeadlocks, pStats->uFailures, pStats->uMaxTime);
	}
	sqlite3_close(pDb);
	sqlite3_close(pShared);
	return (pDb && uProblems == 0) ? 0 : 1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
