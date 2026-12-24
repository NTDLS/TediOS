///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SQLSTUDIO_RESULTSET_CPP_
#define _SQLSTUDIO_RESULTSET_CPP_
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ResultSet, see ResultSet.h.
*/
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"

#include "ResultSet.h"

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CHUNK_SIZE		(64 * 1024)
#define FIRST_ROWS		64

//What was in a column until now.
#define COLUMN_EMPTY	0
#define COLUMN_NUMBERS	1
#define COLUMN_OTHER	2

static const char sNullCell[] = "\005NULL";	//SQLITE_NULL is 5.

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ResultSet::ResultSet(void)
{
	this->iColumns = 0;
	this->iRows = 0;
	this->iCapacity = 0;
	this->pNames = NULL;
	this->pKinds = NULL;
	this->pCells = NULL;
	this->pChunks = NULL;
	this->uBytes = 0;
}

ResultSet::~ResultSet(void)
{
	while(this->pChunks)
	{
		CHUNK *pNext = this->pChunks->pNext;
		free(this->pChunks);
		this->pChunks = pNext;
	}
	free(this->pNames);
	free(this->pKinds);
	free(this->pCells);
}

//Copies a text into the chunks, after its type. NULL without memory.
const char *ResultSet::Keep(char cType, const char *sText, int iLength)
{
	const uint uNeeded = iLength + 2;
	if(!this->pChunks || this->pChunks->uSize - this->pChunks->uUsed < uNeeded)
	{
		const uint uSize = (uNeeded > CHUNK_SIZE) ? uNeeded : CHUNK_SIZE;
		CHUNK *pChunk = (CHUNK *)malloc(sizeof(CHUNK) + uSize);
		if(!pChunk)
		{
			return NULL;
		}
		pChunk->uSize = uSize;
		pChunk->uUsed = 0;
		pChunk->pNext = this->pChunks;
		this->pChunks = pChunk;
		this->uBytes += sizeof(CHUNK) + uSize;
	}
	char *sCopy = (char *)(this->pChunks + 1) + this->pChunks->uUsed;
	this->pChunks->uUsed += uNeeded;
	sCopy[0] = cType;
	memcpy(sCopy + 1, sText, iLength);
	sCopy[1 + iLength] = '\0';
	return sCopy;
}

//Its size and its first bytes.
const char *ResultSet::KeepBlob(const byte *pBlob, int iLength)
{
	char sText[32 + RESULT_BLOB_BYTES * 3 + 4];
	int iText = snprintf(sText, sizeof(sText), "%d byte%s", iLength, (iLength == 1) ? "" : "s");
	const int iShown = (iLength < RESULT_BLOB_BYTES) ? iLength : RESULT_BLOB_BYTES;
	for(int iByte = 0; iByte < iShown && pBlob; iByte++)
	{
		iText += snprintf(sText + iText, sizeof(sText) - iText, "%s%02X", iByte ? " " : ": ", pBlob[iByte]);
	}
	if(iLength > iShown)
	{
		iText += snprintf(sText + iText, sizeof(sText) - iText, "...");
	}
	return this->Keep(SQLITE_BLOB, sText, iText);
}

bool ResultSet::Start(sqlite3_stmt *pStatement)
{
	this->iColumns = sqlite3_column_count(pStatement);
	this->pNames = (const char **)calloc(this->iColumns + 1, sizeof(char *));
	this->pKinds = (byte *)calloc(this->iColumns + 1, 1);
	if(!this->pNames || !this->pKinds)
	{
		return false;
	}
	for(int iColumn = 0; iColumn < this->iColumns; iColumn++)
	{
		const char *sName = sqlite3_column_name(pStatement, iColumn);
		const char *sKept = sName ? this->Keep(SQLITE_TEXT, sName, strlen(sName)) : NULL;
		if(!sKept)
		{
			return false;
		}
		this->pNames[iColumn] = sKept + 1;
	}
	return true;
}

bool ResultSet::Append(sqlite3_stmt *pStatement, uint uMaxBytes)
{
	if(this->iRows == RESULT_MAX_ROWS || this->uBytes >= uMaxBytes)
	{
		return false;
	}
	if(this->iRows == this->iCapacity)
	{
		const int iNew = this->iCapacity ? this->iCapacity * 2 : FIRST_ROWS;
		const size_t uRow = this->iColumns * sizeof(char *);
		const char **pNew = (const char **)realloc(this->pCells, iNew * uRow);
		if(!pNew)
		{
			return false;
		}
		this->uBytes += (uint)((iNew - this->iCapacity) * uRow);
		this->pCells = pNew;
		this->iCapacity = iNew;
	}

	const char **pRow = this->pCells + (size_t)this->iRows * this->iColumns;
	for(int iColumn = 0; iColumn < this->iColumns; iColumn++)
	{
		const int iType = sqlite3_column_type(pStatement, iColumn);
		if(iType == SQLITE_NULL)
		{
			pRow[iColumn] = sNullCell;
			continue;
		}
		if(iType == SQLITE_BLOB)
		{
			const byte *pBlob = (const byte *)sqlite3_column_blob(pStatement, iColumn);
			pRow[iColumn] = this->KeepBlob(pBlob, sqlite3_column_bytes(pStatement, iColumn));
		}
		else{
			const char *sText = (const char *)sqlite3_column_text(pStatement, iColumn);
			const int iLength = sqlite3_column_bytes(pStatement, iColumn);
			pRow[iColumn] = sText ? this->Keep((char)iType, sText, (iLength < RESULT_MAX_CELL) ? iLength : RESULT_MAX_CELL) : NULL;
		}
		if(!pRow[iColumn])
		{
			return false; //The row does not count.
		}
		if(iType != SQLITE_INTEGER && iType != SQLITE_FLOAT)
		{
			this->pKinds[iColumn] = COLUMN_OTHER;
		}
		else if(this->pKinds[iColumn] == COLUMN_EMPTY)
		{
			this->pKinds[iColumn] = COLUMN_NUMBERS;
		}
	}
	this->iRows++;
	return true;
}

const char *ResultSet::CellText(int iRow, int iColumn)
{
	return this->pCells[(size_t)iRow * this->iColumns + iColumn] + 1;
}

bool ResultSet::IsNull(int iRow, int iColumn)
{
	return this->pCells[(size_t)iRow * this->iColumns + iColumn] == sNullCell;
}

bool ResultSet::IsRight(int iColumn)
{
	return this->pKinds[iColumn] == COLUMN_NUMBERS;
}

bool ResultSet::IsGray(int iRow, int iColumn)
{
	const char cType = this->pCells[(size_t)iRow * this->iColumns + iColumn][0];
	return cType == SQLITE_NULL || cType == SQLITE_BLOB;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
