///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SQLSTUDIO_RESULTSET_H_
#define _SQLSTUDIO_RESULTSET_H_
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ResultSet: the rows that a statement gave, kept in memory as text for a DataGrid.
*/
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Forms/Forms.h"
#include "../../../Common/SQLite/sqlite3.h"

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define RESULT_MAX_ROWS		100000
#define RESULT_MAX_BYTES	(64 * 1024 * 1024)	//Of all results of a script together.
#define RESULT_MAX_CELL		(1024 * 1024)		//Longer text is cut off.
#define RESULT_BLOB_BYTES	64					//That are displayed of a blob.

class ResultSet : public GridSource {
public:
	ResultSet(void);
	virtual ~ResultSet(void);

	bool Start(sqlite3_stmt *pStatement);				//The names of the columns. False without memory.
	bool Append(sqlite3_stmt *pStatement, uint uMaxBytes = RESULT_MAX_BYTES);	//The current row. False if there is no room for it.
	uint Bytes(void) { return this->uBytes; }
	bool IsNull(int iRow, int iColumn);

	virtual int RowCount(void) { return this->iRows; }
	virtual int ColumnCount(void) { return this->iColumns; }
	virtual const char *ColumnName(int iColumn) { return this->pNames[iColumn]; }
	virtual const char *CellText(int iRow, int iColumn);	//"NULL" for NULL.
	virtual bool IsRight(int iColumn);						//Only numbers in it.
	virtual bool IsGray(int iRow, int iColumn);				//NULL and blobs.

private:
	ResultSet(const ResultSet &);
	ResultSet &operator=(const ResultSet &);

	const char *Keep(char cType, const char *sText, int iLength);
	const char *KeepBlob(const byte *pBlob, int iLength);

	struct CHUNK {
		CHUNK *pNext;
		uint uSize;
		uint uUsed;
	};

	int iColumns;
	int iRows;
	int iCapacity;			//Rows that pCells has room for.
	const char **pNames;
	byte *pKinds;			//COLUMN_*, of each column.
	const char **pCells;	//All rows after each other. Each is a character with the type, SQLITE_*, and then the text.
	CHUNK *pChunks;			//The memory of the texts, the one that is being filled first.
	uint uBytes;
};

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
