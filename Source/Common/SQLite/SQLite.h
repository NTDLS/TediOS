////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SQLITE_H_
#define _SQLITE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    A friendlier way to use SQLite from C++: a database, named parameters and the rows of a query. It is all in this header, over
        the C functions of "sqlite3.h", which stay available through Handle(). Applications name the library SQLite in Build.bat.

        SQLite Db;
        if(!Db.Open("C:\\AppData\\Shop\\Shop.db"))
        {
            printf("%s\n", Db.GetError());
            return 1;
        }
        Db.Execute("CREATE TABLE IF NOT EXISTS Notes (Id INTEGER PRIMARY KEY, Text TEXT);");

        SQLiteParameters Parameters;                        //Values are given by name, never put in the SQL text.
        Parameters.Add("@Text", "Buy milk");
        Db.Execute("INSERT INTO Notes (Text) VALUES (@Text);", &Parameters);
        printf("Added note %d\n", (int)Db.GetLastInsertId());

        Parameters.Clear();
        Parameters.Add("@Id", 0);
        SQLiteRecordSet Rows;
        if(Db.ExecuteQuery(&Rows, "SELECT Id, Text FROM Notes WHERE Id > @Id;", &Parameters))
        {
            while(Rows.Next())
            {
                printf("%d %s\n", Rows.GetInt("Id"), Rows.GetString("Text"));
            }
        }

    There are no exceptions in TediOS: what can fail gives false, and GetError() says why. A record set must be closed (or go out of
    scope) before the database it came from, so declare the database first. The names of fields are not case sensitive.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../Application/API/Heap.h"
#include "sqlite3.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SQLITE_DEFAULT_BUSY_TIMEOUT		10000	//Milliseconds that a statement waits for another connection that has the database.
#define SQLITE_ERROR_SIZE				256		//Room for the text of an error. Longer ones are cut off.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Writes sPrefix and then sMessage in sOut, cut off at SQLITE_ERROR_SIZE.
static void SQLiteSetError(char *sOut, const char *sPrefix, const char *sMessage)
{
	uint uLength = 0;
	for(const char *s = sPrefix; *s && uLength + 1 < SQLITE_ERROR_SIZE; s++)
	{
		sOut[uLength++] = *s;
	}
	for(const char *s = sMessage; s && *s && uLength + 1 < SQLITE_ERROR_SIZE; s++)
	{
		sOut[uLength++] = *s;
	}
	sOut[uLength] = '\0';
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The values for the "@Name" (or ":Name" and "$Name") of a statement, as many as are added. Text and blobs are copied, so they
//	do not have to stay. When the memory runs out, the statement that uses them fails.
class SQLiteParameters {
public:
	SQLiteParameters(void)
	{
		this->Values = NULL;
		this->uCount = 0;
		this->uRoom = 0;
		this->bFailed = false;
	}

	~SQLiteParameters(void)
	{
		this->Clear();
		free(this->Values);
	}

	//Text. NULL is SQL NULL, but AddNull() is clearer.
	void Add(const char *sName, const char *sText)
	{
		this->AddData(sName, SQLITE_TEXT, sText, sText ? strlen(sText) + 1 : 0);
	}

	//A blob of uBytes bytes, which can be zero. NULL with zero bytes is SQL NULL.
	void AddBlob(const char *sName, const void *pData, ui64 uBytes)
	{
		this->AddData(sName, SQLITE_BLOB, pData, uBytes);
	}

	void AddNull(const char *sName)
	{
		this->Next(sName);
	}

	void Add(const char *sName, int iValue) { this->AddInteger(sName, iValue); }
	void Add(const char *sName, unsigned int uValue) { this->AddInteger(sName, uValue); }
	void Add(const char *sName, long iValue) { this->AddInteger(sName, iValue); }
	void Add(const char *sName, unsigned long uValue) { this->AddInteger(sName, (long long)uValue); }
	void Add(const char *sName, long long iValue) { this->AddInteger(sName, iValue); }
	void Add(const char *sName, unsigned long long uValue) { this->AddInteger(sName, (long long)uValue); }

	void Add(const char *sName, double dValue)
	{
		VALUE *pValue = this->Next(sName);
		if(pValue)
		{
			pValue->iType = SQLITE_FLOAT;
			pValue->dValue = dValue;
		}
	}

	void Add(const char *sName, float fValue) { this->Add(sName, (double)fValue); }

	//Forgets all values, so the object can be used for the next statement.
	void Clear(void)
	{
		for(uint u = 0; u < this->uCount; u++)
		{
			free(this->Values[u].sName);
			free(this->Values[u].pData);
		}
		this->uCount = 0;
		this->bFailed = false;
	}

	//Gives the values to the statement. False when one has a name that the statement does not have, or the memory ran out:
	//	sError then has the reason.
	bool Bind(sqlite3_stmt *pStatement, char *sError) const
	{
		if(this->bFailed)
		{
			SQLiteSetError(sError, "There is not enough memory for the parameters.", "");
			return false;
		}
		for(uint u = 0; u < this->uCount; u++)
		{
			const VALUE *pValue = &this->Values[u];
			const int iIndex = sqlite3_bind_parameter_index(pStatement, pValue->sName);
			if(iIndex == 0)
			{
				SQLiteSetError(sError, "Parameter not found: ", pValue->sName);
				return false;
			}
			if(pValue->iType == SQLITE_INTEGER)
			{
				sqlite3_bind_int64(pStatement, iIndex, pValue->iValue);
			}
			else if(pValue->iType == SQLITE_FLOAT)
			{
				sqlite3_bind_double(pStatement, iIndex, pValue->dValue);
			}
			else if(pValue->iType == SQLITE_TEXT)
			{
				sqlite3_bind_text(pStatement, iIndex, (const char *)pValue->pData, -1, SQLITE_TRANSIENT);
			}
			else if(pValue->iType == SQLITE_BLOB)
			{
				if(pValue->uBytes == 0)
				{
					sqlite3_bind_zeroblob(pStatement, iIndex, 0); //An empty blob, not NULL: sqlite3_bind_blob() with no pointer is NULL.
				}
				else{
					sqlite3_bind_blob64(pStatement, iIndex, pValue->pData, pValue->uBytes, SQLITE_TRANSIENT);
				}
			}
			else{
				sqlite3_bind_null(pStatement, iIndex);
			}
		}
		return true;
	}

private:
	struct VALUE {
		char *sName;		//malloc()ed.
		int iType;			//SQLITE_INTEGER, SQLITE_FLOAT, SQLITE_TEXT, SQLITE_BLOB or SQLITE_NULL.
		long long iValue;
		double dValue;
		void *pData;		//malloc()ed, for SQLITE_TEXT (with its zero) and SQLITE_BLOB.
		sqlite3_uint64 uBytes;
	};

	//A copy would free the memory twice.
	SQLiteParameters(const SQLiteParameters &);
	SQLiteParameters &operator=(const SQLiteParameters &);

	//The next value, with the name, as NULL. The list doubles when it is full. NULL when the memory ran out, and then Bind() fails.
	VALUE *Next(const char *sName)
	{
		if(!sName)
		{
			this->bFailed = true;
			return NULL;
		}
		if(this->uCount == this->uRoom)
		{
			const uint uNewRoom = this->uRoom ? this->uRoom * 2 : 8;
			VALUE *pGrown = (VALUE *)realloc(this->Values, uNewRoom * sizeof(VALUE));
			if(!pGrown)
			{
				this->bFailed = true;
				return NULL;
			}
			this->Values = pGrown;
			this->uRoom = uNewRoom;
		}
		const uint uLength = strlen(sName) + 1;
		char *sCopy = (char *)malloc(uLength);
		if(!sCopy)
		{
			this->bFailed = true;
			return NULL;
		}
		memcpy(sCopy, sName, uLength);

		VALUE *pValue = &this->Values[this->uCount++];
		pValue->sName = sCopy;
		pValue->iType = SQLITE_NULL;
		pValue->iValue = 0;
		pValue->dValue = 0;
		pValue->pData = NULL;
		pValue->uBytes = 0;
		return pValue;
	}

	void AddInteger(const char *sName, long long iValue)
	{
		VALUE *pValue = this->Next(sName);
		if(pValue)
		{
			pValue->iType = SQLITE_INTEGER;
			pValue->iValue = iValue;
		}
	}

	//Text or a blob: a copy of uBytes bytes. A NULL pData is SQL NULL.
	void AddData(const char *sName, int iType, const void *pData, ui64 uBytes)
	{
		VALUE *pValue = this->Next(sName);
		if(!pValue || !pData)
		{
			return;
		}
		if(uBytes)
		{
			pValue->pData = malloc(uBytes);
			if(!pValue->pData)
			{
				this->bFailed = true;
				return;
			}
			memcpy(pValue->pData, pData, uBytes);
		}
		pValue->iType = iType;
		pValue->uBytes = uBytes;
	}

	VALUE *Values;
	uint uCount;
	uint uRoom;
	bool bFailed;
};

////////

class SQLite;

//The rows of a query, read one at a time with Next(), which must be called before the first row too. Filled by
//	SQLite::ExecuteQuery(). It finalizes the statement when it goes out of scope or at Close(), so that must be before the SQLite.
//	A field that is not in the query, or a get without a row, gives 0 or "" and a text in GetError().
class SQLiteRecordSet {
public:
	SQLiteRecordSet(void)
	{
		this->pDb = NULL;
		this->pStatement = NULL;
		this->bHasRow = false;
		this->sError[0] = '\0';
	}

	~SQLiteRecordSet(void)
	{
		this->Close();
	}

	//Moves to the next row. False when there are no more, or after an error: GetError() is not empty then.
	bool Next(void)
	{
		this->bHasRow = false;
		if(!this->pStatement)
		{
			return false;
		}
		const int iResult = sqlite3_step(this->pStatement);
		if(iResult == SQLITE_ROW)
		{
			this->bHasRow = true;
			return true;
		}
		if(iResult != SQLITE_DONE)
		{
			SQLiteSetError(this->sError, "Error reading rows: ", sqlite3_errmsg(this->pDb));
		}
		return false;
	}

	//Gives the statement back. It is called by the destructor, and before a record set is used again.
	void Close(void)
	{
		if(this->pStatement)
		{
			sqlite3_finalize(this->pStatement);
			this->pStatement = NULL;
		}
		this->bHasRow = false;
	}

	//The text of the last error, empty when there was none.
	const char *GetError(void) const
	{
		return this->sError;
	}

	int GetFieldCount(void) const
	{
		return this->pStatement ? sqlite3_column_count(this->pStatement) : 0;
	}

	bool HasField(const char *sName) const
	{
		return this->Find(sName) >= 0;
	}

	//The name of the field in the query, NULL when the number is not one.
	const char *GetFieldName(int iIndex) const
	{
		return (this->pStatement && iIndex >= 0 && iIndex < sqlite3_column_count(this->pStatement)) ? sqlite3_column_name(this->pStatement, iIndex) : NULL;
	}

	bool IsNull(const char *sName)
	{
		const int iIndex = this->Column(sName);
		return iIndex < 0 || sqlite3_column_type(this->pStatement, iIndex) == SQLITE_NULL;
	}

	//The value as text. NULL gives an empty text, IsNull() tells them apart. It is only good until the next Next(), copy it to keep it.
	const char *GetString(const char *sName)
	{
		const int iIndex = this->Column(sName);
		const char *sText = (iIndex >= 0) ? (const char *)sqlite3_column_text(this->pStatement, iIndex) : NULL;
		return sText ? sText : "";
	}

	//The value of a blob field, and with uBytes its size in bytes. NULL (and 0) for NULL and for an empty blob: it is only good until
	//	the next Next(), copy it to keep it.
	const void *GetBlob(const char *sName, ui64 *uBytes = NULL)
	{
		const int iIndex = this->Column(sName);
		const void *pData = (iIndex >= 0) ? sqlite3_column_blob(this->pStatement, iIndex) : NULL;
		if(uBytes)
		{
			*uBytes = pData ? sqlite3_column_bytes(this->pStatement, iIndex) : 0;
		}
		return pData;
	}

	//The size of the value in bytes: the characters of text, or the bytes of a blob. 0 for NULL.
	ui64 GetSize(const char *sName)
	{
		const int iIndex = this->Column(sName);
		return (iIndex >= 0) ? sqlite3_column_bytes(this->pStatement, iIndex) : 0;
	}

	int GetInt(const char *sName)
	{
		const int iIndex = this->Column(sName);
		return (iIndex >= 0) ? sqlite3_column_int(this->pStatement, iIndex) : 0;
	}

	long long GetInt64(const char *sName)
	{
		const int iIndex = this->Column(sName);
		return (iIndex >= 0) ? sqlite3_column_int64(this->pStatement, iIndex) : 0;
	}

	double GetDouble(const char *sName)
	{
		const int iIndex = this->Column(sName);
		return (iIndex >= 0) ? sqlite3_column_double(this->pStatement, iIndex) : 0;
	}

private:
	friend class SQLite;

	//A copy would finalize the statement twice.
	SQLiteRecordSet(const SQLiteRecordSet &);
	SQLiteRecordSet &operator=(const SQLiteRecordSet &);

	//Takes the statement of a query, to read.
	void Attach(sqlite3 *pDatabase, sqlite3_stmt *pPrepared)
	{
		this->Close();
		this->pDb = pDatabase;
		this->pStatement = pPrepared;
		this->sError[0] = '\0';
	}

	//The column with this name, -1 when there is none.
	int Find(const char *sName) const
	{
		const int iCount = this->GetFieldCount();
		for(int i = 0; sName && i < iCount; i++)
		{
			if(strcmpi(sqlite3_column_name(this->pStatement, i), sName) == 0)
			{
				return i;
			}
		}
		return -1;
	}

	//The column of a name, after checking that there is a row. -1 and an error if not.
	int Column(const char *sName)
	{
		if(!this->bHasRow)
		{
			SQLiteSetError(this->sError, "There is no current row: call Next() first, and stop when it gives false.", "");
			return -1;
		}
		const int iIndex = this->Find(sName);
		if(iIndex < 0)
		{
			SQLiteSetError(this->sError, "Field not found: ", sName);
		}
		return iIndex;
	}

	sqlite3 *pDb;
	sqlite3_stmt *pStatement;
	bool bHasRow;
	char sError[SQLITE_ERROR_SIZE];
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A database in a file, or in memory with ":memory:". Closed when it goes out of scope.
class SQLite {
public:
	SQLite(void)
	{
		this->pDb = NULL;
		this->iLastRowCount = 0;
		this->sError[0] = '\0';
	}

	~SQLite(void)
	{
		this->Close();
	}

	//Opens the database, and makes it when it does not exist. Closes the one that was open. False: GetError() says why.
	bool Open(const char *sPath, int iBusyTimeoutMs = SQLITE_DEFAULT_BUSY_TIMEOUT)
	{
		this->Close();
		sqlite3 *pOpened = NULL;
		if(sqlite3_open(sPath, &pOpened) != SQLITE_OK)
		{
			SQLiteSetError(this->sError, "Could not be opened: ", pOpened ? sqlite3_errmsg(pOpened) : "there is not enough memory");
			sqlite3_close(pOpened); //A failed open still gives a handle that must be closed. NULL is allowed.
			return false;
		}
		this->pDb = pOpened;
		sqlite3_busy_timeout(this->pDb, iBusyTimeoutMs);
		return true;
	}

	//Closes the database. The record sets of it must be closed before.
	void Close(void)
	{
		if(this->pDb)
		{
			sqlite3_close_v2(this->pDb);
			this->pDb = NULL;
		}
	}

	bool IsOpen(void) const
	{
		return this->pDb != NULL;
	}

	//The C handle, for the functions of "sqlite3.h" that this class does not have.
	sqlite3 *Handle(void) const
	{
		return this->pDb;
	}

	//The text of the last error, empty when there was none.
	const char *GetError(void) const
	{
		return this->sError;
	}

	//The rows that the last Execute() changed.
	int GetLastRowCount(void) const
	{
		return this->iLastRowCount;
	}

	//The rowid that the last INSERT on this connection gave.
	long long GetLastInsertId(void) const
	{
		return this->pDb ? sqlite3_last_insert_rowid(this->pDb) : 0;
	}

	//Runs one statement that gives no rows (INSERT, UPDATE, DELETE, CREATE...). False: GetError() says why.
	bool Execute(const char *sStatement, const SQLiteParameters *pParameters = NULL)
	{
		this->iLastRowCount = 0;
		sqlite3_stmt *pStatement = this->Prepare(sStatement, pParameters);
		if(!pStatement)
		{
			return false;
		}
		const int iResult = sqlite3_step(pStatement);
		if(iResult == SQLITE_ROW)
		{
			SQLiteSetError(this->sError, "Execute() does not give rows, use ExecuteQuery(): ", sStatement);
		}
		else if(iResult != SQLITE_DONE)
		{
			SQLiteSetError(this->sError, "Error executing statement: ", sqlite3_errmsg(this->pDb));
		}
		else{
			this->iLastRowCount = sqlite3_changes(this->pDb);
		}
		sqlite3_finalize(pStatement); //Also when it failed: a statement keeps its locks until then.
		return iResult == SQLITE_DONE;
	}

	//Runs a query, and gives its rows in pRows: read them with pRows->Next(). False: GetError() says why.
	bool ExecuteQuery(SQLiteRecordSet *pRows, const char *sStatement, const SQLiteParameters *pParameters = NULL)
	{
		pRows->Close();
		sqlite3_stmt *pStatement = this->Prepare(sStatement, pParameters);
		if(!pStatement)
		{
			return false;
		}
		pRows->Attach(this->pDb, pStatement);
		return true;
	}

	//Runs several statements, like the ones that make the tables. Without parameters. False: GetError() says why.
	bool ExecuteScript(const char *sStatements)
	{
		char *sMessage = NULL;
		if(!this->pDb || sqlite3_exec(this->pDb, sStatements, NULL, NULL, &sMessage) != SQLITE_OK)
		{
			SQLiteSetError(this->sError, "Error executing statements: ", this->pDb ? sMessage : "the database is not open");
			sqlite3_free(sMessage);
			return false;
		}
		return true;
	}

	//Many changes in one transaction are much faster than each in its own. Rollback() is for when one of them failed.
	bool Begin(void) { return this->Execute("BEGIN;"); }
	bool Commit(void) { return this->Execute("COMMIT;"); }
	bool Rollback(void) { return this->Execute("ROLLBACK;"); }

private:
	//Owns the handle: a copy would close it twice.
	SQLite(const SQLite &);
	SQLite &operator=(const SQLite &);

	//Prepares a statement and gives it the values. NULL, and the error, when that failed.
	sqlite3_stmt *Prepare(const char *sStatement, const SQLiteParameters *pParameters)
	{
		if(!this->pDb)
		{
			SQLiteSetError(this->sError, "The database is not open.", "");
			return NULL;
		}
		sqlite3_stmt *pStatement = NULL;
		if(sqlite3_prepare_v2(this->pDb, sStatement, -1, &pStatement, NULL) != SQLITE_OK)
		{
			SQLiteSetError(this->sError, "Error preparing statement: ", sqlite3_errmsg(this->pDb));
			return NULL;
		}
		if(!pStatement)
		{
			SQLiteSetError(this->sError, "The statement is empty.", "");
			return NULL;
		}
		if(pParameters && !pParameters->Bind(pStatement, this->sError))
		{
			sqlite3_finalize(pStatement);
			return NULL;
		}
		this->sError[0] = '\0';
		return pStatement;
	}

	sqlite3 *pDb;
	int iLastRowCount;
	char sError[SQLITE_ERROR_SIZE];
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
