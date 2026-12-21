////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _NOTES_ENTRY_CPP_
#define _NOTES_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    A list of notes in a SQLite database, as the smallest example of using SQLite from C++.
        NOTES                   displays all notes.
        NOTES add <text>        adds a note.
        NOTES find <text>       displays the notes that have the text in them.
        NOTES del <number>      deletes the note with that number.

    The database is C:\AppData\Notes\Notes.db. Every use of SQLite is the same four steps:
        1. sqlite3_open()       opens the file, and makes it when it is not there.
        2. sqlite3_prepare_v2() turns a line of SQL into a statement. A "?" in it is a value that is given later.
        3. sqlite3_bind_*()     gives the values for the "?", so the text of a user is never part of the SQL itself.
        4. sqlite3_step()       runs it: SQLITE_ROW is a row that sqlite3_column_*() reads, SQLITE_DONE is the end.
    sqlite3_finalize() and sqlite3_close() give it all back.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


#include "../../../Common/STDLib.H"
#include "../../../Common/Application/API.h"
#include "../../../Common/SQLite/sqlite3.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


#define NOTES_APPLICATION	"Notes"		//The name of the directory in AppData.
#define NOTES_BUSY_WAIT		10000		//Milliseconds that a statement waits for another process that has the database.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Opens the database in AppData\Notes, and makes the directory and the table when they are not there yet.
static sqlite3 *OpenNotes(void)
{
	char sPath[APPLICATION_MAX_PATH];
	char sDirectory[APPLICATION_MAX_PATH];
	AppSettings::GetPath(NOTES_APPLICATION, "Notes.db", sPath);
	AppSettings::GetPath(NOTES_APPLICATION, "", sDirectory);
	sDirectory[strlen(sDirectory) - 1] = '\0'; //Without the last backslash.

	SYSFILEINFO Info;
	if(!FileSystem::GetFileInfo(sDirectory, &Info))
	{
		FileSystem::CreateDirectory(sDirectory);
	}

	sqlite3 *pDb = NULL;
	if(sqlite3_open(sPath, &pDb) != SQLITE_OK)
	{
		printf("Error: %s could not be opened: %s\n", sPath, pDb ? sqlite3_errmsg(pDb) : "there is not enough memory");
		sqlite3_close(pDb);
		return NULL;
	}
	sqlite3_busy_timeout(pDb, NOTES_BUSY_WAIT);

	//A statement without values runs in one call.
	char *sError = NULL;
	if(sqlite3_exec(pDb, "CREATE TABLE IF NOT EXISTS Notes (Id INTEGER PRIMARY KEY, Created TEXT DEFAULT CURRENT_TIMESTAMP, Text TEXT NOT NULL);", NULL, NULL, &sError) != SQLITE_OK)
	{
		printf("Error: the table could not be made: %s\n", sError);
		sqlite3_free(sError);
		sqlite3_close(pDb);
		return NULL;
	}
	return pDb;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The WRITER: adds a note. The text is given to the statement with a bind, not put in the SQL.
static bool AddNote(sqlite3 *pDb, const char *sText)
{
	sqlite3_stmt *pStatement = NULL;
	if(sqlite3_prepare_v2(pDb, "INSERT INTO Notes (Text) VALUES (?1);", -1, &pStatement, NULL) != SQLITE_OK)
	{
		printf("Error: %s\n", sqlite3_errmsg(pDb));
		return false;
	}
	sqlite3_bind_text(pStatement, 1, sText, -1, SQLITE_TRANSIENT); //-1: the text ends with a zero. TRANSIENT: SQLite makes its own copy.

	const bool bDone = (sqlite3_step(pStatement) == SQLITE_DONE); //An INSERT has no rows to read: SQLITE_DONE is success.
	if(bDone)
	{
		printf("Added note %d.\n", (int)sqlite3_last_insert_rowid(pDb));
	}
	else{
		printf("Error: %s\n", sqlite3_errmsg(pDb));
	}
	sqlite3_finalize(pStatement);
	return bDone;
}

//Deletes the note with this number. sqlite3_changes() says how many rows the last statement changed.
static bool DeleteNote(sqlite3 *pDb, int iId)
{
	sqlite3_stmt *pStatement = NULL;
	if(sqlite3_prepare_v2(pDb, "DELETE FROM Notes WHERE Id = ?1;", -1, &pStatement, NULL) != SQLITE_OK)
	{
		printf("Error: %s\n", sqlite3_errmsg(pDb));
		return false;
	}
	sqlite3_bind_int(pStatement, 1, iId);

	bool bDeleted = false;
	if(sqlite3_step(pStatement) != SQLITE_DONE)
	{
		printf("Error: %s\n", sqlite3_errmsg(pDb));
	}
	else if(sqlite3_changes(pDb) == 0)
	{
		printf("There is no note %d.\n", iId);
	}
	else{
		printf("Deleted note %d.\n", iId);
		bDeleted = true;
	}
	sqlite3_finalize(pStatement);
	return bDeleted;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The READER: displays the notes that have sFind in their text, all of them when sFind is empty.
static bool ListNotes(sqlite3 *pDb, const char *sFind)
{
	sqlite3_stmt *pStatement = NULL;
	if(sqlite3_prepare_v2(pDb, "SELECT Id, Created, Text FROM Notes WHERE Text LIKE ?1 ORDER BY Id;", -1, &pStatement, NULL) != SQLITE_OK)
	{
		printf("Error: %s\n", sqlite3_errmsg(pDb));
		return false;
	}

	char *sPattern = sqlite3_mprintf("%%%s%%", sFind); //"%" is "anything", so this is "contains". sqlite3_mprintf() writes "%%" for one "%".
	sqlite3_bind_text(pStatement, 1, sPattern, -1, SQLITE_TRANSIENT);
	sqlite3_free(sPattern); //The statement has its own copy.

	//Each sqlite3_step() moves to the next row. The columns are numbered from 0, in the order of the SELECT.
	int iRows = 0;
	int iResult;
	while((iResult = sqlite3_step(pStatement)) == SQLITE_ROW)
	{
		const int iId = sqlite3_column_int(pStatement, 0);
		const char *sCreated = (const char *)sqlite3_column_text(pStatement, 1);	//Only good until the next step: print it, or copy it.
		const char *sText = (const char *)sqlite3_column_text(pStatement, 2);
		printf("%4d  %s  %s\n", iId, sCreated ? sCreated : "", sText ? sText : "");
		iRows++;
	}
	const bool bDone = (iResult == SQLITE_DONE); //Anything else is an error, like a damaged file.
	if(!bDone)
	{
		printf("Error: %s\n", sqlite3_errmsg(pDb));
	}
	else if(iRows == 0)
	{
		printf("There are no notes%s.\n", *sFind ? " with that text" : "");
	}
	sqlite3_finalize(pStatement);
	return bDone;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//True when sCommand is sName, whatever the case.
static bool Is(const char *sCommand, const char *sName)
{
	return strlen(sCommand) == strlen(sName) && strnicmp(sCommand, sName, strlen(sName)) == 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	printf("\n"); //The shell leaves the cursor after the command.

	const char *sArguments = GetArguments();
	char sCommand[16] = "";
	NextArgument(&sArguments, sCommand, sizeof(sCommand));
	while(*sArguments == ' ')
	{
		sArguments++;
	}
	//Now sArguments is the rest of the line: the text, or the number.

	const bool bAdd = (Is(sCommand, "add"));
	const bool bDelete = (Is(sCommand, "del"));
	const bool bFind = (Is(sCommand, "find"));
	const bool bList = (*sCommand == '\0' || Is(sCommand, "list"));
	if(!bAdd && !bDelete && !bFind && !bList)
	{
		printf("Use: notes [list] | add <text> | find <text> | del <number>\n");
		return 1;
	}
	if((bAdd || bFind || bDelete) && *sArguments == '\0')
	{
		printf("%s what? Use: notes [list] | add <text> | find <text> | del <number>\n", sCommand);
		return 1;
	}

	sqlite3 *pDb = OpenNotes();
	if(!pDb)
	{
		return 1;
	}

	bool bOk = false;
	if(bAdd)
	{
		bOk = AddNote(pDb, sArguments);
	}
	else if(bDelete)
	{
		bOk = DeleteNote(pDb, atoi(sArguments));
	}
	else{
		bOk = ListNotes(pDb, bFind ? sArguments : "");
	}
	sqlite3_close(pDb);
	return bOk ? 0 : 1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
