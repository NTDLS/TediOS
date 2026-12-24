///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SQLSTUDIO_DATABASE_H_
#define _SQLSTUDIO_DATABASE_H_
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Database: the connection to the database that is open, for MainForm.

    Scripts and the rows of tables are read by a thread of their own, so that the form still works while a query takes long. There is one
        job at a time: Start...() begins it, Finished() tells when it is done, and then its results are here until the next job. Nothing else
        can be called while a job runs, except Busy(), Stop(), Path() and Name().

    Changes are not saved until EndTransaction(true): the first statement of a script that changes something begins a transaction, if none
        is open. PRAGMA, VACUUM, ATTACH and DETACH do not begin one, most of them do not work inside of one.
*/
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "ResultSet.h"

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define DATABASE_MAX_RESULTS	10			//Of a script that are displayed.
#define DATABASE_PAGE_ROWS		1000		//Of a table that are read at once.
#define DATABASE_ERROR_SIZE		512

//The columns of Objects().
#define OBJECT_TYPE		0	//"table", "view", "index" or "trigger".
#define OBJECT_NAME		1
#define OBJECT_SCHEMA	2	//"main" or "temp".
#define OBJECT_SQL		3	//The statement that made it.
#define OBJECT_TABLE	4	//That an index or trigger belongs to.

//The columns of Columns().
#define COLUMN_OBJECT	0	//The row in Objects().
#define COLUMN_NAME		1
#define COLUMN_TYPE		2
#define COLUMN_KEY		3	//"0" if it is not part of the primary key.

enum DATABASEJOB {
	JOB_NONE = 0,
	JOB_SCHEMA,		//Only looks if there are other tables than before.
	JOB_SCRIPT,
	JOB_BROWSE
};

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Database {
public:
	Database(void);
	~Database(void);

	//Closes the one that was open. False if it is not possible, with the reason in Error().
	bool Open(const char *sPath, bool bCreate);
	void Close(void);							//Changes that were not saved are lost.
	bool IsOpen(void) { return this->pDb != NULL; }
	const char *Path(void) { return this->sPath; }
	const char *Name(void);						//Without the directory.
	bool IsReadOnly(void);
	bool HasChanges(void);						//A transaction is open.
	bool EndTransaction(bool bSave);			//False if that failed: the transaction is still open.
	const char *Error(void) { return this->sError; }

	//Each of these is false if the job could not start.
	bool StartSchema(void);
	bool StartScript(char *sSql, int iFirstLine);	//Frees sSql with free(), also when it fails. The line is for the messages.
	//One page of a table or view, from this row on. Sorted by a column, or -1. iTotal is the number of rows, -1 to count them.
	bool StartBrowse(const char *sSchema, const char *sTable, sqlite3_int64 iFirst, int iSort, bool bDown, sqlite3_int64 iTotal);
	DATABASEJOB Job(void) { return this->eJob; }
	bool Busy(void) { return this->eJob != JOB_NONE; }
	bool Finished(uint uWait);					//Waits this many milliseconds for the job. Only once true for each job.
	void Stop(void);							//The job ends soon, with an error.

	//After any job:
	bool Failed(void) { return this->bFailed; }	//Then Error() is the reason.
	bool SchemaChanged(void) { return this->bSchemaChanged; }	//Objects() and Columns() are new.
	ResultSet *Objects(void) { return this->pObjects; }		//Can be NULL.
	ResultSet *Columns(void) { return this->pColumns; }

	//After a script:
	int ResultCount(void) { return this->iResults; }
	ResultSet *Result(int iResult) { return this->pResults[iResult]; }
	const char *Messages(void) { return this->sMessages ? this->sMessages : ""; }
	int ErrorOffset(void) { return this->iErrorOffset; }	//In the script, -1 if there was none.
	bool ChangedData(void) { return this->bChangedData; }	//It had statements that can change something.

	//After browsing: a page, NULL if it failed.
	ResultSet *Page(void) { return this->pPage; }
	sqlite3_int64 PageFirst(void) { return this->iFirst; }	//Can be before what was asked for, if there are fewer rows now.
	sqlite3_int64 PageTotal(void) { return this->iTotal; }

private:
	Database(const Database &);
	Database &operator=(const Database &);

	static int OnBusy(void *pArgument, int iCount);
	static int OnProgress(void *pArgument);
	static int RunThread(void *pArgument);

	bool Start(DATABASEJOB eJob);
	void SetError(const char *sFormat, ...);
	void DoScript(void);
	bool DoStatement(sqlite3_stmt *pStatement, const char *sStatement, int iLine);
	void DoBrowse(void);
	void DoSchema(void);
	bool ReadSchema(ResultSet *pObjects, ResultSet *pColumns);
	bool ReadVersion(char *sOut, uint uSize);
	int LineAt(const char *sPosition);
	void ClearResults(void);

	sqlite3 *pDb;
	char sPath[APPLICATION_MAX_PATH];
	char sError[DATABASE_ERROR_SIZE];

	DATABASEJOB eJob;
	uint uThread;
	volatile bool bStop;
	uint uBusyStart;			//When it began to wait for another connection.
	uint uBusyLimit;			//Milliseconds.
	bool bFailed;

	char *sSql;					//The script.
	int iFirstLine;
	int iErrorOffset;
	bool bChangedData;
	sqlite3_str *pLog;			//While the script runs.
	char *sMessages;
	ResultSet *pResults[DATABASE_MAX_RESULTS];
	int iResults;
	uint uResultBytes;

	char *sBrowse;				//The statements, from sqlite3_mprintf().
	char *sCount;
	sqlite3_int64 iFirst;
	sqlite3_int64 iTotal;
	ResultSet *pPage;

	char sVersion[48];			//Of the tables that Objects() has, "" if there are none.
	bool bSchemaChanged;
	ResultSet *pObjects;
	ResultSet *pColumns;
};

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
