////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _NOTES_ENTRY_CPP_
#define _NOTES_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    A list of notes in a SQLite database, as the smallest example of using SQLite from C++ with the classes of SQLite.h.
        NOTES                   displays all notes.
        NOTES add <text>        adds a note.
        NOTES find <text>       displays the notes that have the text in them.
        NOTES del <number>      deletes the note with that number.

    The database is C:\AppData\Notes\Notes.db.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


#include "../../../Common/STDLib.H"
#include "../../../Common/Application/API.h"
#include "../../../Common/SQLite/SQLite.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


#define NOTES_APPLICATION	"Notes"		//The name of the directory in AppData.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Opens the database in AppData\Notes, and makes the directory and the table when they are not there yet.
static bool OpenNotes(SQLite *pDb)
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

	if(!pDb->Open(sPath))
	{
		printf("Error: %s: %s\n", sPath, pDb->GetError());
		return false;
	}
	if(!pDb->Execute("CREATE TABLE IF NOT EXISTS Notes (Id INTEGER PRIMARY KEY, Created TEXT DEFAULT CURRENT_TIMESTAMP, Text TEXT NOT NULL);"))
	{
		printf("Error: the table could not be made: %s\n", pDb->GetError());
		return false;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The WRITER: adds a note. The text is a parameter, so it is never part of the SQL.
static bool AddNote(SQLite *pDb, const char *sText)
{
	SQLiteParameters Parameters;
	Parameters.Add("@Text", sText);
	if(!pDb->Execute("INSERT INTO Notes (Text) VALUES (@Text);", &Parameters))
	{
		printf("Error: %s\n", pDb->GetError());
		return false;
	}
	printf("Added note %d.\n", (int)pDb->GetLastInsertId());
	return true;
}

//Deletes the note with this number. GetLastRowCount() says how many rows that changed.
static bool DeleteNote(SQLite *pDb, int iId)
{
	SQLiteParameters Parameters;
	Parameters.Add("@Id", iId);
	if(!pDb->Execute("DELETE FROM Notes WHERE Id = @Id;", &Parameters))
	{
		printf("Error: %s\n", pDb->GetError());
		return false;
	}
	if(pDb->GetLastRowCount() == 0)
	{
		printf("There is no note %d.\n", iId);
		return false;
	}
	printf("Deleted note %d.\n", iId);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The READER: displays the notes that have sFind in their text, all of them when sFind is empty.
static bool ListNotes(SQLite *pDb, const char *sFind)
{
	SQLiteParameters Parameters;
	Parameters.Add("@Find", sFind);

	SQLiteRecordSet Rows;
	if(!pDb->ExecuteQuery(&Rows, "SELECT Id, Created, Text FROM Notes WHERE Text LIKE '%' || @Find || '%' ORDER BY Id;", &Parameters))
	{
		printf("Error: %s\n", pDb->GetError());
		return false;
	}

	int iCount = 0;
	while(Rows.Next())
	{
		printf("%4d  %s  %s\n", Rows.GetInt("Id"), Rows.GetString("Created"), Rows.GetString("Text"));
		iCount++;
	}
	if(*Rows.GetError())
	{
		printf("Error: %s\n", Rows.GetError());
		return false;
	}
	if(iCount == 0)
	{
		printf("There are no notes%s.\n", *sFind ? " with that text" : "");
	}
	return true;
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

	const bool bAdd = Is(sCommand, "add");
	const bool bDelete = Is(sCommand, "del");
	const bool bFind = Is(sCommand, "find");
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

	SQLite Db; //The database is closed when this goes out of scope.
	if(!OpenNotes(&Db))
	{
		return 1;
	}

	if(bAdd)
	{
		return AddNote(&Db, sArguments) ? 0 : 1;
	}
	if(bDelete)
	{
		return DeleteNote(&Db, atoi(sArguments)) ? 0 : 1;
	}
	return ListNotes(&Db, bFind ? sArguments : "") ? 0 : 1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
