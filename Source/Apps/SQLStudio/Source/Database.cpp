///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SQLSTUDIO_DATABASE_CPP_
#define _SQLSTUDIO_DATABASE_CPP_
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Database, see Database.h.
*/
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Application/API.h"

#include "Database.h"

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define JOB_STACK_SIZE		(1024 * 1024)	//SQLite needs a lot of it for statements that are inside of each other.
#define JOB_BUSY_LIMIT		10000			//Milliseconds to wait for another connection that has the database.
#define DIRECT_BUSY_LIMIT	2000			//The same for what the form waits for.
#define BUSY_SLEEP			25
#define PROGRESS_STEPS		1000			//Instructions of SQLite between the looks at bStop.
#define HEADER_READ_VERSION	19				//The byte in the file that is 2 for a write-ahead log.

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Database::Database(void)
{
	this->pDb = NULL;
	this->sPath[0] = '\0';
	this->sError[0] = '\0';
	this->eJob = JOB_NONE;
	this->uThread = 0;
	this->bStop = false;
	this->uBusyStart = 0;
	this->uBusyLimit = DIRECT_BUSY_LIMIT;
	this->bFailed = false;
	this->sSql = NULL;
	this->iFirstLine = 1;
	this->iErrorOffset = -1;
	this->bChangedData = false;
	this->pLog = NULL;
	this->sMessages = NULL;
	this->iResults = 0;
	this->uResultBytes = 0;
	this->sBrowse = NULL;
	this->sCount = NULL;
	this->iFirst = 0;
	this->iTotal = -1;
	this->pPage = NULL;
	this->sVersion[0] = '\0';
	this->bSchemaChanged = false;
	this->pObjects = NULL;
	this->pColumns = NULL;
}

Database::~Database(void)
{
	this->Close();
}

const char *Database::Name(void)
{
	const char *sName = this->sPath;
	for(const char *sPos = this->sPath; *sPos; sPos++)
	{
		sName = (*sPos == '\\') ? sPos + 1 : sName;
	}
	return sName;
}

void Database::SetError(const char *sFormat, ...)
{
	va_list Arguments;
	va_start(Arguments, sFormat);
	sqlite3_vsnprintf(sizeof(this->sError), this->sError, sFormat, Arguments);
	va_end(Arguments);
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Called by SQLite.

//Another connection has the database: waits a moment, until the time is up. 0 gives up.
int Database::OnBusy(void *pArgument, int iCount)
{
	Database *pThis = (Database *)pArgument;
	if(iCount == 0)
	{
		pThis->uBusyStart = GetTickCount();
	}
	if(pThis->bStop || GetTickCount() - pThis->uBusyStart >= pThis->uBusyLimit)
	{
		return 0;
	}
	Sleep(BUSY_SLEEP);
	return 1;
}

//Anything but 0 stops the statement.
int Database::OnProgress(void *pArgument)
{
	return ((Database *)pArgument)->bStop ? 1 : 0;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The connection.

//Databases from other systems can use a write-ahead log, which SQLite on TediOS does not have.
static bool HasWriteAheadLog(const char *sPath)
{
	byte pHeader[HEADER_READ_VERSION + 1];
	File Input(sPath, FILE_READ | FILE_SHARED);
	return Input.IsOpen() && Input.Read(pHeader, sizeof(pHeader)) == sizeof(pHeader) && memcmp(pHeader, (void *)"SQLite format 3", 16) == 0
		&& pHeader[HEADER_READ_VERSION] == 2;
}

bool Database::Open(const char *sPath, bool bCreate)
{
	this->Close();
	this->bStop = false;
	this->uBusyLimit = DIRECT_BUSY_LIMIT;

	int iResult = sqlite3_open_v2(sPath, &this->pDb, SQLITE_OPEN_READWRITE | (bCreate ? SQLITE_OPEN_CREATE : 0), NULL);
	if(iResult != SQLITE_OK && !bCreate)
	{
		//On a CD, or the file can not be changed.
		sqlite3_close(this->pDb);
		this->pDb = NULL;
		iResult = sqlite3_open_v2(sPath, &this->pDb, SQLITE_OPEN_READONLY, NULL);
	}
	if(iResult == SQLITE_OK)
	{
		sqlite3_busy_handler(this->pDb, OnBusy, this);
		sqlite3_progress_handler(this->pDb, PROGRESS_STEPS, OnProgress, this);
		iResult = sqlite3_exec(this->pDb, "SELECT count(*) FROM sqlite_schema;", NULL, NULL, NULL); //Reads the file for the first time.
	}
	if(iResult != SQLITE_OK)
	{
		const bool bLog = HasWriteAheadLog(sPath);
		this->SetError("%s could not be opened: %s.%s", sPath, this->pDb ? sqlite3_errmsg(this->pDb) : "there is not enough memory",
			bLog ? "\n\nIt uses a write-ahead log, which TediOS does not support. Run \"PRAGMA journal_mode = DELETE;\" on the computer "
			"that it comes from, and copy it again." : "");
		sqlite3_close(this->pDb);
		this->pDb = NULL;
		return false;
	}
	snprintf(this->sPath, sizeof(this->sPath), "%s", sPath);
	return true;
}

void Database::Close(void)
{
	if(this->Busy())
	{
		this->Stop();
		while(!this->Finished(1000))
		{
		}
	}
	this->ClearResults();
	delete this->pPage;
	delete this->pObjects;
	delete this->pColumns;
	this->pPage = NULL;
	this->pObjects = NULL;
	this->pColumns = NULL;
	this->sVersion[0] = '\0';
	this->sPath[0] = '\0';
	sqlite3_close(this->pDb); //This rolls back an open transaction.
	this->pDb = NULL;
}

bool Database::IsReadOnly(void)
{
	return this->pDb && sqlite3_db_readonly(this->pDb, "main") == 1;
}

bool Database::HasChanges(void)
{
	return this->pDb && !sqlite3_get_autocommit(this->pDb);
}

bool Database::EndTransaction(bool bSave)
{
	this->bStop = false;
	this->uBusyLimit = DIRECT_BUSY_LIMIT;
	if(this->HasChanges() && sqlite3_exec(this->pDb, bSave ? "COMMIT;" : "ROLLBACK;", NULL, NULL, NULL) != SQLITE_OK)
	{
		this->SetError("%s", sqlite3_errmsg(this->pDb));
		return false;
	}
	return true;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Jobs.

bool Database::Start(DATABASEJOB eJob)
{
	this->eJob = eJob;
	this->bStop = false;
	this->bFailed = false;
	this->bSchemaChanged = false;
	this->sError[0] = '\0';
	this->uBusyLimit = JOB_BUSY_LIMIT;
	if(!CreateThread(RunThread, this, &this->uThread, JOB_STACK_SIZE))
	{
		this->eJob = JOB_NONE;
		this->SetError("There is not enough memory.");
		return false;
	}
	return true;
}

bool Database::Finished(uint uWait)
{
	int iExitCode;
	if(!this->Busy() || WaitThread(this->uThread, uWait, &iExitCode) == PROCESS_RUNNING)
	{
		return false;
	}
	this->eJob = JOB_NONE;
	return true;
}

void Database::Stop(void)
{
	if(this->Busy())
	{
		this->bStop = true;
		sqlite3_interrupt(this->pDb); //Also ends what does not ask OnProgress(), like counting the rows of a table.
	}
}

int Database::RunThread(void *pArgument)
{
	Database *pThis = (Database *)pArgument;
	if(pThis->eJob == JOB_SCRIPT)
	{
		pThis->DoScript();
	}
	else if(pThis->eJob == JOB_BROWSE)
	{
		pThis->DoBrowse();
	}
	pThis->bStop = false; //The list of tables has to be right, also after a statement was stopped.
	pThis->DoSchema();
	return 0;
}

bool Database::StartSchema(void)
{
	return !this->Busy() && this->pDb && this->Start(JOB_SCHEMA);
}

bool Database::StartScript(char *sSql, int iFirstLine)
{
	if(this->Busy() || !this->pDb)
	{
		free(sSql);
		return false;
	}
	this->ClearResults();
	free(this->sSql);
	this->sSql = sSql;
	this->iFirstLine = iFirstLine;
	return this->Start(JOB_SCRIPT);
}

bool Database::StartBrowse(const char *sSchema, const char *sTable, sqlite3_int64 iFirst, int iSort, bool bDown, sqlite3_int64 iTotal)
{
	if(this->Busy() || !this->pDb)
	{
		return false;
	}
	delete this->pPage;
	this->pPage = NULL;
	sqlite3_free(this->sBrowse);
	sqlite3_free(this->sCount);
	char sOrder[48] = "";
	if(iSort >= 0)
	{
		snprintf(sOrder, sizeof(sOrder), " ORDER BY %d%s", iSort + 1, bDown ? " DESC" : ""); //By number, names can be there twice.
	}
	this->sBrowse = sqlite3_mprintf("SELECT * FROM \"%w\".\"%w\"%s LIMIT %d OFFSET ?1;", sSchema, sTable, sOrder, DATABASE_PAGE_ROWS);
	this->sCount = sqlite3_mprintf("SELECT count(*) FROM \"%w\".\"%w\";", sSchema, sTable);
	this->iFirst = iFirst;
	this->iTotal = iTotal;
	if(!this->sBrowse || !this->sCount)
	{
		this->SetError("There is not enough memory.");
		return false;
	}
	return this->Start(JOB_BROWSE);
}

void Database::ClearResults(void)
{
	for(int iResult = 0; iResult < this->iResults; iResult++)
	{
		delete this->pResults[iResult];
	}
	this->iResults = 0;
	this->uResultBytes = 0;
	free(this->sSql);
	this->sSql = NULL;
	sqlite3_free(this->sMessages);
	this->sMessages = NULL;
	this->iErrorOffset = -1;
	this->bChangedData = false;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//A script, in the thread.

//The first character that is not a space, a ";" or part of a comment.
static const char *SkipBlank(const char *sSql)
{
	while(true)
	{
		if(*sSql == ' ' || *sSql == '\t' || *sSql == '\n' || *sSql == '\r' || *sSql == '\f' || *sSql == ';')
		{
			sSql++;
		}
		else if(sSql[0] == '-' && sSql[1] == '-')
		{
			while(*sSql && *sSql != '\n')
			{
				sSql++;
			}
		}
		else if(sSql[0] == '/' && sSql[1] == '*')
		{
			sSql += 2;
			while(*sSql && !(sSql[0] == '*' && sSql[1] == '/'))
			{
				sSql++;
			}
			sSql += *sSql ? 2 : 0;
		}
		else{
			return sSql;
		}
	}
}

//If the statement works by itself: it handles transactions, or does not work (or not the same) inside of one.
static bool IsOutsideTransaction(const char *sStatement)
{
	static const char *const sWords[] = { "BEGIN", "COMMIT", "END", "ROLLBACK", "SAVEPOINT", "RELEASE", "VACUUM", "PRAGMA", "ATTACH", "DETACH" };
	int iLength = 0;
	while((sStatement[iLength] >= 'a' && sStatement[iLength] <= 'z') || (sStatement[iLength] >= 'A' && sStatement[iLength] <= 'Z'))
	{
		iLength++;
	}
	for(uint uWord = 0; uWord < sizeof(sWords) / sizeof(sWords[0]); uWord++)
	{
		if((int)strlen(sWords[uWord]) == iLength && sqlite3_strnicmp(sStatement, sWords[uWord], iLength) == 0)
		{
			return true;
		}
	}
	return false;
}

int Database::LineAt(const char *sPosition)
{
	int iLine = this->iFirstLine;
	for(const char *sPos = this->sSql; sPos < sPosition; sPos++)
	{
		iLine += (*sPos == '\n') ? 1 : 0;
	}
	return iLine;
}

void Database::DoScript(void)
{
	this->pLog = sqlite3_str_new(NULL);
	const char *sNext = SkipBlank(this->sSql);
	bool bAny = false;
	while(*sNext && !this->bFailed)
	{
		const char *sStatement = sNext;
		const int iLine = this->LineAt(sStatement);
		sqlite3_stmt *pStatement = NULL;
		if(this->bStop)
		{
			this->SetError("Stopped");
			this->bFailed = true;
		}
		else if(sqlite3_prepare_v2(this->pDb, sStatement, -1, &pStatement, &sNext) != SQLITE_OK)
		{
			const int iOffset = sqlite3_error_offset(this->pDb);
			this->iErrorOffset = (int)(sStatement - this->sSql) + ((iOffset > 0) ? iOffset : 0);
			this->SetError("%s", sqlite3_errmsg(this->pDb));
			this->bFailed = true;
		}
		else if(pStatement)
		{
			bAny = true;
			this->bFailed = !this->DoStatement(pStatement, sStatement, iLine);
			if(this->bFailed)
			{
				this->iErrorOffset = (int)(sStatement - this->sSql);
			}
		}
		if(this->bFailed)
		{
			const int iErrorLine = (this->iErrorOffset >= 0) ? this->LineAt(this->sSql + this->iErrorOffset) : iLine;
			sqlite3_str_appendf(this->pLog, "Line %d: Error: %s\n", iErrorLine, this->sError);
			if(pStatement && *SkipBlank(sNext)) //After a syntax error, where the next one starts is not known.
			{
				sqlite3_str_appendall(this->pLog, "The statements after it were not executed.\n");
			}
		}
		sNext = SkipBlank(sNext);
	}
	if(!bAny && !this->bFailed)
	{
		sqlite3_str_appendall(this->pLog, "There is no statement to execute.\n");
	}
	this->sMessages = sqlite3_str_finish(this->pLog);
	this->pLog = NULL;
}

//Executes a statement, keeps its rows, and finalizes it. False if it failed, with the reason in sError.
bool Database::DoStatement(sqlite3_stmt *pStatement, const char *sStatement, int iLine)
{
	const uint uStart = GetTickCount();
	const bool bChanges = !sqlite3_stmt_readonly(pStatement);
	const bool bWasOpen = !sqlite3_get_autocommit(this->pDb);
	const int iChangesBefore = sqlite3_total_changes(this->pDb);
	bool bBegan = false;
	this->bChangedData = this->bChangedData || bChanges;
	if(bChanges && !bWasOpen && !IsOutsideTransaction(sStatement))
	{
		if(sqlite3_exec(this->pDb, "BEGIN;", NULL, NULL, NULL) != SQLITE_OK)
		{
			this->SetError("%s", sqlite3_errmsg(this->pDb));
			sqlite3_finalize(pStatement);
			return false;
		}
		bBegan = true;
	}

	ResultSet *pResult = NULL;
	bool bNoRoom = false;
	if(sqlite3_column_count(pStatement) > 0 && this->iResults < DATABASE_MAX_RESULTS)
	{
		pResult = new ResultSet();
		bNoRoom = !pResult || !pResult->Start(pStatement);
	}
	int iRows = 0;
	int iResult;
	while((iResult = sqlite3_step(pStatement)) == SQLITE_ROW)
	{
		if(pResult && !bNoRoom)
		{
			bNoRoom = !pResult->Append(pStatement, RESULT_MAX_BYTES - this->uResultBytes);
			iRows += bNoRoom ? 0 : 1;
		}
		if(bNoRoom && !bChanges)
		{
			iResult = SQLITE_DONE; //Nobody can see the others. A statement that changes something has to finish.
			break;
		}
	}
	const bool bOk = iResult == SQLITE_DONE;
	if(!bOk)
	{
		this->SetError("%s", (iResult == SQLITE_INTERRUPT) ? "Stopped" : sqlite3_errmsg(this->pDb));
	}
	const int iColumns = sqlite3_column_count(pStatement);
	sqlite3_finalize(pStatement);
	const uint uTime = GetTickCount() - uStart;

	if(!bOk)
	{
		delete pResult;
		if(bWasOpen && sqlite3_get_autocommit(this->pDb))
		{
			//SQLite does this itself after some errors, like a full disk, and when a change is stopped.
			sqlite3_str_appendall(this->pLog, "All changes that were not saved have been rolled back, because of this error:\n");
		}
		else if(bBegan && !sqlite3_get_autocommit(this->pDb) && sqlite3_total_changes(this->pDb) == iChangesBefore)
		{
			sqlite3_exec(this->pDb, "ROLLBACK;", NULL, NULL, NULL); //It changed nothing, so there is nothing to save.
		}
		return false;
	}

	if(pResult)
	{
		this->pResults[this->iResults++] = pResult;
		this->uResultBytes += pResult->Bytes();
		sqlite3_str_appendf(this->pLog, "Line %d: %,d row%s, %u ms\n", iLine, iRows, (iRows == 1) ? "" : "s", uTime);
		if(bNoRoom)
		{
			sqlite3_str_appendall(this->pLog, "There are more rows, but no room to display them. LIMIT and OFFSET give a part of them.\n");
		}
	}
	else if(iColumns > 0)
	{
		sqlite3_str_appendf(this->pLog, "Line %d: The rows are not displayed, only those of the first %d statements.\n", iLine, DATABASE_MAX_RESULTS);
	}
	else if(sqlite3_total_changes(this->pDb) != iChangesBefore)
	{
		const int iChanges = sqlite3_changes(this->pDb);
		sqlite3_str_appendf(this->pLog, "Line %d: %,d row%s changed, %u ms\n", iLine, iChanges, (iChanges == 1) ? "" : "s", uTime);
	}
	else{
		sqlite3_str_appendf(this->pLog, "Line %d: Done, %u ms\n", iLine, uTime);
	}
	return true;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//A page of a table, in the thread.

void Database::DoBrowse(void)
{
	sqlite3_stmt *pStatement = NULL;
	int iResult = SQLITE_OK;
	if(this->iTotal < 0)
	{
		iResult = sqlite3_prepare_v2(this->pDb, this->sCount, -1, &pStatement, NULL);
		if(iResult == SQLITE_OK && (iResult = sqlite3_step(pStatement)) == SQLITE_ROW)
		{
			this->iTotal = sqlite3_column_int64(pStatement, 0);
			iResult = SQLITE_OK;
		}
	}
	if(iResult == SQLITE_OK)
	{
		sqlite3_finalize(pStatement);
		pStatement = NULL;
		if(this->iFirst >= this->iTotal)
		{
			this->iFirst = (this->iTotal > 0) ? (this->iTotal - 1) / DATABASE_PAGE_ROWS * DATABASE_PAGE_ROWS : 0;
		}
		iResult = sqlite3_prepare_v2(this->pDb, this->sBrowse, -1, &pStatement, NULL);
	}
	ResultSet *pRows = NULL;
	if(iResult == SQLITE_OK)
	{
		sqlite3_bind_int64(pStatement, 1, this->iFirst);
		pRows = new ResultSet();
		bool bRoom = pRows && pRows->Start(pStatement);
		while(bRoom && (iResult = sqlite3_step(pStatement)) == SQLITE_ROW)
		{
			bRoom = pRows->Append(pStatement);
		}
		if(!bRoom)
		{
			this->SetError("There is not enough memory for these rows");
			this->bFailed = true;
			iResult = SQLITE_DONE;
		}
	}
	if(iResult != SQLITE_DONE)
	{
		this->SetError("%s", (iResult == SQLITE_INTERRUPT) ? "Stopped" : sqlite3_errmsg(this->pDb));
		this->bFailed = true;
	}
	sqlite3_finalize(pStatement);
	if(this->bFailed)
	{
		delete pRows;
		pRows = NULL;
	}
	this->pPage = pRows;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The tables, in the thread.

//A text that is another one when a table was made, changed or deleted, also by another connection.
bool Database::ReadVersion(char *sOut, uint uSize)
{
	static const char *const sPragmas[] = { "PRAGMA main.schema_version;", "PRAGMA temp.schema_version;" };
	int iVersions[2] = { 0, 0 };
	for(int iPragma = 0; iPragma < 2; iPragma++)
	{
		sqlite3_stmt *pStatement = NULL;
		if(sqlite3_prepare_v2(this->pDb, sPragmas[iPragma], -1, &pStatement, NULL) != SQLITE_OK || sqlite3_step(pStatement) != SQLITE_ROW)
		{
			sqlite3_finalize(pStatement);
			return false;
		}
		iVersions[iPragma] = sqlite3_column_int(pStatement, 0);
		sqlite3_finalize(pStatement);
	}
	snprintf(sOut, uSize, "%d %d", iVersions[0], iVersions[1]);
	return true;
}

void Database::DoSchema(void)
{
	char sNow[sizeof(this->sVersion)];
	if(!this->ReadVersion(sNow, sizeof(sNow)))
	{
		if(!this->bFailed && this->eJob == JOB_SCHEMA)
		{
			this->SetError("%s", sqlite3_errmsg(this->pDb));
			this->bFailed = true;
		}
		return;
	}
	if(strcmp(sNow, this->sVersion) == 0)
	{
		return;
	}
	ResultSet *pNewObjects = new ResultSet();
	ResultSet *pNewColumns = new ResultSet();
	if(!pNewObjects || !pNewColumns || !this->ReadSchema(pNewObjects, pNewColumns))
	{
		delete pNewObjects;
		delete pNewColumns;
		return; //The next job tries it again.
	}
	delete this->pObjects;
	delete this->pColumns;
	this->pObjects = pNewObjects;
	this->pColumns = pNewColumns;
	strcpy(this->sVersion, sNow);
	this->bSchemaChanged = true;
}

bool Database::ReadSchema(ResultSet *pObjects, ResultSet *pColumns)
{
	sqlite3_stmt *pStatement = NULL;
	int iResult = sqlite3_prepare_v2(this->pDb,
		"SELECT type, name, 'main', sql, tbl_name FROM main.sqlite_schema WHERE name NOT GLOB 'sqlite_autoindex_*' "
		"UNION ALL SELECT type, name, 'temp', sql, tbl_name FROM temp.sqlite_schema WHERE name NOT GLOB 'sqlite_autoindex_*' "
		"ORDER BY 2 COLLATE NOCASE;", -1, &pStatement, NULL);
	bool bOk = iResult == SQLITE_OK && pObjects->Start(pStatement);
	while(bOk && (iResult = sqlite3_step(pStatement)) == SQLITE_ROW)
	{
		bOk = pObjects->Append(pStatement);
	}
	sqlite3_finalize(pStatement);
	if(!bOk || iResult != SQLITE_DONE)
	{
		return false;
	}

	pStatement = NULL;
	if(sqlite3_prepare_v2(this->pDb, "SELECT ?1, name, type, pk FROM pragma_table_xinfo(?2, ?3);", -1, &pStatement, NULL) != SQLITE_OK)
	{
		return false;
	}
	bOk = pColumns->Start(pStatement);
	for(int iObject = 0; bOk && iObject < pObjects->RowCount(); iObject++)
	{
		const char *sType = pObjects->CellText(iObject, OBJECT_TYPE);
		if(strcmp(sType, "table") != 0 && strcmp(sType, "view") != 0)
		{
			continue;
		}
		sqlite3_bind_int(pStatement, 1, iObject);
		sqlite3_bind_text(pStatement, 2, pObjects->CellText(iObject, OBJECT_NAME), -1, SQLITE_STATIC);
		sqlite3_bind_text(pStatement, 3, pObjects->CellText(iObject, OBJECT_SCHEMA), -1, SQLITE_STATIC);
		while(bOk && sqlite3_step(pStatement) == SQLITE_ROW) //A view of a table that is gone gives an error: it has no columns then.
		{
			bOk = pColumns->Append(pStatement);
		}
		sqlite3_reset(pStatement);
	}
	sqlite3_finalize(pStatement);
	return bOk;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
