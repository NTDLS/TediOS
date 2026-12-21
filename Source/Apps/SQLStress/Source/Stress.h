////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SQLSTRESS_STRESS_H_
#define _SQLSTRESS_STRESS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What the parts of SQLStress share. See Entry.cpp for what it does.

    The bank: money moves between accounts, and never appears or disappears. Every transfer adds a row to history and adds 1
        to the rows of its worker, in the same transaction. So at any moment, in any transaction:
            sum(main.account.balance) + sum(aux.account.balance) = BANK_TOTAL
            count(history) = sum(worker.rows)
        aux is a second database file, attached to every connection: a transfer between the two is a transaction over two files,
        which SQLite makes with a super-journal.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/Application/API.h"
#include "../../../Common/SQLite/sqlite3.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define BANK_ACCOUNTS		1000
#define BANK_AUX_ACCOUNTS	100
#define BANK_START			1000		//Of each account.
#define BANK_TOTAL			((BANK_ACCOUNTS + BANK_AUX_ACCOUNTS) * BANK_START)
#define BANK_BUSY_TIMEOUT	10000		//Milliseconds.
#define BANK_MAX_THREADS	8
#define STRESS_STACK		(256 * 1024)	//Of a thread: SQLite needs more than THREAD_STACK_SIZE.
#define STRESS_PATH_SIZE	APPLICATION_MAX_PATH

//Results of CheckBank().
enum {
	BANK_OK = 0,
	BANK_BUSY,			//It could not read: others wrote all the time.
	BANK_WRONG,			//The sums do not add up: SQLite or TediOS lost or mixed up something.
	BANK_ERROR			//Any other error.
};

//What a worker thread did. The workers write them to the table stats when they end, killed ones do not.
struct WORKERSTATS {
	uint uId;
	uint uTransactions;		//Committed.
	uint uRollbacks;		//On purpose.
	uint uBusy;				//SQLITE_BUSY after the busy timeout.
	uint uDeadlocks;		//SQLITE_BUSY at once: two deferred transactions that both want to write.
	uint uFailures;			//Anything else. Each is also a row in the table errors.
	uint uViolations;		//The sums did not add up.
	uint uMaxTime;			//Of one transaction, milliseconds.
};

//Results of the checks of the whole run, see Check().
extern int gPassed;
extern int gFailed;

//Entry.cpp:
void Check(bool bPassed, const char *sWhat, ...) __attribute__((format(printf, 2, 3)));
int Exec(sqlite3 *pDb, const char *sSql);
bool QueryText(sqlite3 *pDb, const char *sSql, char *sOut, uint uMaxSize);
sqlite3_int64 QueryNumber(sqlite3 *pDb, const char *sSql);
uint Random(uint *pState);
void AuxPath(const char *sPath, char *sOut);
void DeleteDatabase(const char *sPath);

//Bank.cpp:
bool CreateBank(const char *sPath);
sqlite3 *OpenBank(const char *sPath);
int CheckBank(sqlite3 *pDb, char *sProblem, uint uMaxSize);	//BANK_*
int RunWorkers(const char *sPath, uint uFirstId, uint uThreads, uint uSeconds, bool bShared);

//Tests.cpp:
void TestBank(const char *sDirectory, uint uProcesses, uint uThreads, uint uSeconds, bool bKill, bool bShared, bool bKeep);
void TestLeaks(const char *sDirectory);
int Leaks(const char *sPath);
void TestFuzz(uint uSeconds);
int Fuzz(uint uSeconds, uint uSeed);
int TestFull(const char *sDirectory);
int TestLarge(const char *sDirectory, uint uMegabytes);
int Verify(const char *sPath);
void TestSpeed(const char *sDirectory);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
