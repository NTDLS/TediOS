////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SQL_ENTRY_CPP_
#define _SQL_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    A command line for SQLite databases, like sqlite3 on other systems.
        SQL                         a database in memory, that is gone when SQL exits.
        SQL <file>                  opens the database, and creates it when it does not exist.
        SQL <file> "<statements>"   runs the statements, displays what they give and exits. 1 when one failed.

    Statements can take several lines: they run when a line ends with a ";". Lines that start with "." are commands, see .help.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


#include "../../../Common/STDLib.H"
#include "../../../Common/Application/API.h"
#include "../../../Common/SQLite/sqlite3.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


#define SQL_LINE_SIZE		1024
#define SQL_MAX_FILE		(64 * 1024 * 1024)	//For .read.
#define SQL_MAX_COLUMNS		32		//Displayed. A result with more has its first 32.
#define SQL_MAX_WIDTH		40		//Of a column. Longer values end with "~".
#define SQL_MAX_ROWS		500		//That are kept to find the widths. Results with more are displayed in parts.
#define SQL_NULL_TEXT		"NULL"
#define SQL_BUSY_WAIT		10000	//Milliseconds that a statement waits for another connection that has the database.

struct SQLSTATE {
	sqlite3 *pDb;
	char sPath[APPLICATION_MAX_PATH];	//Empty for a database in memory.
	bool bFailed;						//A statement failed.
};

struct ROWS {
	uint uColumns;
	uint uRows;
	uint uWidths[SQL_MAX_COLUMNS];
	char *sValues[SQL_MAX_ROWS][SQL_MAX_COLUMNS];	//From sqlite3_mprintf(), NULL for NULL.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Writes sText in a column of uWidth characters, cut off with "~" when it is longer.
static void PutColumn(const char *sText, uint uWidth)
{
	const uint uLength = strlen(sText);
	for(uint u = 0; u < uWidth; u++)
	{
		if(u + 1 == uWidth && uLength > uWidth)
		{
			Console::PutCh('~');
		}
		else{
			Console::PutCh((u < uLength) ? sText[u] : ' ');
		}
	}
}

static uint Shorter(uint uLength)
{
	return (uLength > SQL_MAX_WIDTH) ? SQL_MAX_WIDTH : uLength;
}

//Displays the rows that are kept, under the names of the columns, and forgets them.
static void DisplayRows(sqlite3_stmt *pStatement, ROWS *pRows)
{
	for(uint uColumn = 0; uColumn < pRows->uColumns; uColumn++)
	{
		PutColumn(sqlite3_column_name(pStatement, uColumn), pRows->uWidths[uColumn]);
		Console::PutS((uColumn + 1 < pRows->uColumns) ? "  " : "\n");
	}
	for(uint uColumn = 0; uColumn < pRows->uColumns; uColumn++)
	{
		for(uint u = 0; u < pRows->uWidths[uColumn]; u++)
		{
			Console::PutCh('-');
		}
		Console::PutS((uColumn + 1 < pRows->uColumns) ? "  " : "\n");
	}
	for(uint uRow = 0; uRow < pRows->uRows; uRow++)
	{
		for(uint uColumn = 0; uColumn < pRows->uColumns; uColumn++)
		{
			const char *sValue = pRows->sValues[uRow][uColumn];
			PutColumn(sValue ? sValue : SQL_NULL_TEXT, pRows->uWidths[uColumn]);
			Console::PutS((uColumn + 1 < pRows->uColumns) ? "  " : "\n");
			sqlite3_free(pRows->sValues[uRow][uColumn]);
		}
	}
	pRows->uRows = 0;
}

//The widths start with those of the names of the columns.
static void StartRows(sqlite3_stmt *pStatement, ROWS *pRows)
{
	const int iColumns = sqlite3_column_count(pStatement);
	pRows->uColumns = (iColumns > SQL_MAX_COLUMNS) ? SQL_MAX_COLUMNS : iColumns;
	pRows->uRows = 0;
	for(uint uColumn = 0; uColumn < pRows->uColumns; uColumn++)
	{
		pRows->uWidths[uColumn] = Shorter(strlen(sqlite3_column_name(pStatement, uColumn)));
	}
}

static void KeepRow(sqlite3_stmt *pStatement, ROWS *pRows)
{
	for(uint uColumn = 0; uColumn < pRows->uColumns; uColumn++)
	{
		char *sValue = NULL;
		if(sqlite3_column_type(pStatement, uColumn) == SQLITE_BLOB)
		{
			sValue = sqlite3_mprintf("(%d bytes)", sqlite3_column_bytes(pStatement, uColumn));
		}
		else if(sqlite3_column_type(pStatement, uColumn) != SQLITE_NULL)
		{
			sValue = sqlite3_mprintf("%s", (const char *)sqlite3_column_text(pStatement, uColumn));
		}
		const uint uWidth = Shorter(strlen(sValue ? sValue : SQL_NULL_TEXT));
		if(uWidth > pRows->uWidths[uColumn])
		{
			pRows->uWidths[uColumn] = uWidth;
		}
		pRows->sValues[pRows->uRows][uColumn] = sValue;
	}
	pRows->uRows++;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Runs all statements in sSql, and displays the rows that they give. False when one failed: the ones after it do not run.
static bool RunStatements(SQLSTATE *pState, const char *sSql)
{
	ROWS *pRows = (ROWS *)calloc(1, sizeof(ROWS));
	if(!pRows)
	{
		printf("Error: there is not enough memory.\n");
		return false;
	}

	bool bOk = true;
	while(bOk && *sSql)
	{
		sqlite3_stmt *pStatement = NULL;
		const char *sRest = NULL;
		if(sqlite3_prepare_v2(pState->pDb, sSql, -1, &pStatement, &sRest) != SQLITE_OK)
		{
			printf("Error: %s\n", sqlite3_errmsg(pState->pDb));
			bOk = false;
			break;
		}
		sSql = sRest;
		if(!pStatement)
		{
			continue; //Only spaces or a comment.
		}

		const int iChangesBefore = sqlite3_total_changes(pState->pDb);
		uint uTotal = 0;
		int iResult;
		StartRows(pStatement, pRows);
		while((iResult = sqlite3_step(pStatement)) == SQLITE_ROW)
		{
			if(Keyboard::KillCommand())
			{
				iResult = SQLITE_INTERRUPT;
				break;
			}
			KeepRow(pStatement, pRows);
			uTotal++;
			if(pRows->uRows == SQL_MAX_ROWS)
			{
				DisplayRows(pStatement, pRows);
			}
		}
		if(pRows->uRows > 0)
		{
			DisplayRows(pStatement, pRows);
		}

		if(iResult == SQLITE_INTERRUPT)
		{
			printf("Canceled.\n");
			bOk = false;
		}
		else if(iResult != SQLITE_DONE)
		{
			printf("Error: %s\n", sqlite3_errmsg(pState->pDb));
			bOk = false;
		}
		else if(pRows->uColumns > 0)
		{
			printf("%u row%s\n", uTotal, (uTotal == 1) ? "" : "s");
		}
		else if(sqlite3_total_changes(pState->pDb) != iChangesBefore)
		{
			const int iChanges = sqlite3_changes(pState->pDb);
			printf("%d row%s changed\n", iChanges, (iChanges == 1) ? "" : "s");
		}
		sqlite3_finalize(pStatement);
	}

	free(pRows);
	if(!bOk)
	{
		pState->bFailed = true;
	}
	return bOk;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//An empty path is a database in memory.
static bool OpenDatabase(SQLSTATE *pState, const char *sPath)
{
	char sFull[APPLICATION_MAX_PATH];
	if(*sPath && !FullPath(sPath, sFull))
	{
		printf("Error: %s is not a valid path.\n", sPath);
		return false;
	}

	sqlite3 *pDb = NULL;
	if(sqlite3_open(*sPath ? sFull : ":memory:", &pDb) != SQLITE_OK)
	{
		printf("Error: %s could not be opened: %s\n", sPath, pDb ? sqlite3_errmsg(pDb) : "there is not enough memory");
		sqlite3_close(pDb);
		return false;
	}
	sqlite3_busy_timeout(pDb, SQL_BUSY_WAIT);
	sqlite3_close(pState->pDb);
	pState->pDb = pDb;
	strcpy(pState->sPath, *sPath ? sFull : "");
	return true;
}

//Runs the statements in a file, like ones that make a database.
static void ReadFile(SQLSTATE *pState, const char *sPath)
{
	char sFull[APPLICATION_MAX_PATH];
	SYSFILEINFO Info;
	if(!FullPath(sPath, sFull) || !FileSystem::GetFileInfo(sFull, &Info))
	{
		printf("Error: %s does not exist.\n", sPath);
		return;
	}
	if(Info.uSize > SQL_MAX_FILE)
	{
		printf("Error: %s is too large, .read takes files up to %u MB.\n", sPath, SQL_MAX_FILE / (1024 * 1024));
		return;
	}
	char *sText = (char *)malloc(Info.uSize + 1);
	File Input(sFull, FILE_READ);
	if(!sText || !Input.IsOpen() || Input.Read(sText, (uint)Info.uSize) != Info.uSize)
	{
		printf("Error: %s could not be read.\n", sPath);
		free(sText);
		return;
	}
	sText[Info.uSize] = 0;
	RunStatements(pState, sText);
	free(sText);
}

static void DisplayHelp(void)
{
	printf("Statements end with a ;, and can take several lines.\n"
		".tables             the names of the tables\n"
		".schema [table]     the statements that made the tables\n"
		".open <file>        opens another database, and creates it when it does not exist\n"
		".read <file>        runs the statements in a file\n"
		".databases          the database that is open\n"
		".quit               exits, also .exit\n");
}

//A line that starts with a dot. False for .quit.
static bool RunCommand(SQLSTATE *pState, const char *sLine)
{
	const char *sRest = sLine + 1;
	char sCommand[32], sArgument[APPLICATION_MAX_PATH];
	if(!NextArgument(&sRest, sCommand, sizeof(sCommand)))
	{
		return true;
	}
	const bool bArgument = NextArgument(&sRest, sArgument, sizeof(sArgument));

	if(strcmpi(sCommand, "quit") == 0 || strcmpi(sCommand, "exit") == 0)
	{
		return false;
	}
	if(strcmpi(sCommand, "help") == 0)
	{
		DisplayHelp();
	}
	else if(strcmpi(sCommand, "tables") == 0)
	{
		RunStatements(pState, "SELECT name FROM sqlite_schema WHERE type IN ('table', 'view') AND name NOT LIKE 'sqlite_%' ORDER BY 1;");
	}
	else if(strcmpi(sCommand, "schema") == 0)
	{
		char *sSql = bArgument
			? sqlite3_mprintf("SELECT sql || ';' AS sql FROM sqlite_schema WHERE tbl_name LIKE %Q AND sql IS NOT NULL;", sArgument)
			: sqlite3_mprintf("SELECT sql || ';' AS sql FROM sqlite_schema WHERE sql IS NOT NULL;");
		RunStatements(pState, sSql);
		sqlite3_free(sSql);
	}
	else if(strcmpi(sCommand, "open") == 0 && bArgument)
	{
		OpenDatabase(pState, sArgument);
	}
	else if(strcmpi(sCommand, "read") == 0 && bArgument)
	{
		ReadFile(pState, sArgument);
	}
	else if(strcmpi(sCommand, "databases") == 0)
	{
		printf("%s\n", *pState->sPath ? pState->sPath : "In memory");
	}
	else{
		printf("Error: .%s is not a command, or it needs a file. See .help.\n", sCommand);
	}
	return true;
}

//Reads lines until the statements are complete, and runs them.
static void RunInteractive(SQLSTATE *pState)
{
	printf("SQLite %s. Statements end with a ;. Type .help for the commands.\n", sqlite3_libversion());
	if(!*pState->sPath)
	{
		printf("The database is in memory: it is gone when SQL exits. Use .open to keep it in a file.\n");
	}

	char *sStatements = NULL;
	uint uLength = 0;
	for(;;)
	{
		printf(sStatements ? "   ...> " : "sql> ");
		char sLine[SQL_LINE_SIZE];
		int iLength;
		Keyboard::KillCommand(false);
		if(!Keyboard::GetText(sLine, sizeof(sLine), &iLength))
		{
			printf("\n");
			free(sStatements); //CTRL+C forgets what was typed.
			sStatements = NULL;
			uLength = 0;
			continue;
		}
		printf("\n");

		if(!sStatements && sLine[0] == '.')
		{
			if(!RunCommand(pState, sLine))
			{
				break;
			}
			continue;
		}

		char *sMore = (char *)realloc(sStatements, uLength + iLength + 2);
		if(!sMore)
		{
			printf("Error: there is not enough memory.\n");
			continue;
		}
		sStatements = sMore;
		memcpy(sStatements + uLength, sLine, iLength);
		uLength += iLength;
		sStatements[uLength++] = '\n';
		sStatements[uLength] = 0;

		if(sqlite3_complete(sStatements))
		{
			Keyboard::KillCommand(false);
			RunStatements(pState, sStatements);
			free(sStatements);
			sStatements = NULL;
			uLength = 0;
		}
	}
	free(sStatements);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


extern "C" int ApplicationMain(void)
{
	SQLSTATE State;
	memset(&State, 0, sizeof(State));
	printf("\n"); //The shell leaves the cursor after the command.

	const char *sArguments = GetArguments();
	char sPath[APPLICATION_MAX_PATH] = "";
	NextArgument(&sArguments, sPath, sizeof(sPath));
	while(*sArguments == ' ')
	{
		sArguments++;
	}
	if(*sArguments == '"')
	{
		//The statements, without the quotes around them.
		sArguments++;
	}

	if(!OpenDatabase(&State, sPath))
	{
		return 1;
	}
	if(*sArguments)
	{
		char *sStatements = sqlite3_mprintf("%s", sArguments);
		const uint uLength = strlen(sStatements);
		if(uLength > 0 && sStatements[uLength - 1] == '"')
		{
			sStatements[uLength - 1] = 0;
		}
		RunStatements(&State, sStatements);
		sqlite3_free(sStatements);
	}
	else{
		RunInteractive(&State);
	}
	sqlite3_close(State.pDb);
	return State.bFailed ? 1 : 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
