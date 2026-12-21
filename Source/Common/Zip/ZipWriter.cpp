////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _ZIP_ZIPWRITER_CPP_
#define _ZIP_ZIPWRITER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of ZipWriter.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../Crc32.h"
#include "ZipWriter.h"
#include "ZlibSetup.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define DIRECTORY_STEP	16384
#define MAX_DEPTH		(APPLICATION_MAX_PATH / 2)	//Directories in each other: each needs a letter and a "\".

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ZipWriter::ZipWriter(void)
{
	this->pDirectory = NULL;
	this->pIn = NULL;
	this->pOut = NULL;
	this->pStream = NULL;
	this->sTemporary[0] = '\0';
	this->uFiles = 0;
	this->uPosition = 0;
	this->uPending = 0;
}

ZipWriter::~ZipWriter(void)
{
	this->Stop(ZIP_OK);
}

//Ends the work, and deletes the temporary file if there still is one. Returns uError.
uint ZipWriter::Stop(uint uError)
{
	this->Output.Close();
	if(this->sTemporary[0])
	{
		FileSystem::DeleteFile(this->sTemporary);
		this->sTemporary[0] = '\0';
	}
	if(this->pStream)
	{
		deflateEnd(this->pStream);
		free(this->pStream);
		this->pStream = NULL;
	}
	free(this->pDirectory);
	free(this->pIn);
	free(this->pOut);
	this->pDirectory = NULL;
	this->pIn = NULL;
	this->pOut = NULL;
	this->uPending = 0;
	return uError;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint ZipWriter::Create(const char *sPath)
{
	this->Stop(ZIP_OK);
	this->uPosition = 0;
	this->uDirectorySize = 0;
	this->uDirectoryRoom = 0;
	this->uEntries = 0;
	this->uFiles = 0;

	SYSFILEINFO Info;
	char sNew[APPLICATION_MAX_PATH];
	if(strlen(sPath) >= APPLICATION_MAX_PATH || !FileSystem::MakeTemporary(sPath, sNew)
		|| (FileSystem::GetFileInfo(sPath, &Info) && (Info.uAttributes & FILEATTRIB_DIRECTORY)))
	{
		return this->Fail(ZIP_BAD_NAME);
	}
	strcpy(this->sTarget, sPath);

	this->pIn = (byte *)malloc(ZIP_IN_SIZE);
	this->pOut = (byte *)malloc(ZIP_OUT_SIZE);
	z_stream *pNew = (z_stream *)calloc(1, sizeof(z_stream));
	if(pNew)
	{
		pNew->zalloc = ZlibAlloc;
		pNew->zfree = ZlibFree;
		//A negative window: without the header of zlib.
		if(deflateInit2(pNew, Z_DEFAULT_COMPRESSION, Z_DEFLATED, -MAX_WBITS, 8, Z_DEFAULT_STRATEGY) == Z_OK)
		{
			this->pStream = pNew;
		}
		else{
			free(pNew);
		}
	}
	if(!this->pIn || !this->pOut || !this->pStream)
	{
		return this->Stop(this->Fail(ZIP_NO_MEMORY));
	}

	if(!this->Output.Open(sNew, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE))
	{
		return this->Stop(this->Fail(ZIP_FILE_ERROR));
	}
	strcpy(this->sTemporary, sNew);
	return ZIP_OK;
}

uint ZipWriter::Count(void)
{
	return this->uFiles;
}

uint ZipWriter::Size(void)
{
	return this->uPosition;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint ZipWriter::Finish(void)
{
	if(!this->Output.IsOpen())
	{
		return ZIP_FILE_ERROR; //After an error, which ErrorText() still has.
	}

	ZIPEND End;
	memset(&End, 0, sizeof(End));
	End.uSignature = ZIP_END_SIGNATURE;
	End.uDiskEntries = (ushort)this->uEntries;
	End.uEntries = (ushort)this->uEntries;
	End.uDirectorySize = this->uDirectorySize;
	End.uDirectoryOffset = this->uPosition;

	uint uError = this->Write(this->pDirectory, this->uDirectorySize);
	if(uError == ZIP_OK)
	{
		uError = this->Write(&End, sizeof(End));
	}
	if(uError == ZIP_OK)
	{
		uError = this->Flush();
	}
	if(uError != ZIP_OK)
	{
		return this->Stop(uError);
	}

	this->Output.Close();
	if(!FileSystem::Replace(this->sTemporary, this->sTarget))
	{
		return this->Stop(this->Fail(ZIP_FILE_ERROR));
	}
	this->sTemporary[0] = '\0';
	return this->Stop(ZIP_OK);
}

uint ZipWriter::Write(const void *pData, uint uBytes)
{
	if(uBytes >= ZIP_IS_ZIP64 - this->uPosition)
	{
		return this->Fail(ZIP_TOO_LARGE);
	}
	const byte *pFrom = (const byte *)pData;
	while(uBytes > 0)
	{
		const uint uRoom = ZIP_OUT_SIZE - this->uPending;
		const uint uPart = (uBytes < uRoom) ? uBytes : uRoom;
		memcpy(this->pOut + this->uPending, pFrom, uPart);
		this->uPending += uPart;
		this->uPosition += uPart;
		pFrom += uPart;
		uBytes -= uPart;
		if(this->uPending == ZIP_OUT_SIZE && this->Flush() != ZIP_OK)
		{
			return ZIP_FILE_ERROR;
		}
	}
	return ZIP_OK;
}

uint ZipWriter::Flush(void)
{
	if(this->uPending > 0 && this->Output.Write(this->pOut, this->uPending) != this->uPending)
	{
		return this->Fail(ZIP_FILE_ERROR);
	}
	this->uPending = 0;
	return ZIP_OK;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Is there already a file or directory with this name at the top of the zip file?
bool ZipWriter::HasName(const char *sName)
{
	const uint uLength = strlen(sName);
	for(uint uPos = 0; uPos < this->uDirectorySize; )
	{
		ZIPDIRECTORYENTRY Entry;
		memcpy(&Entry, this->pDirectory + uPos, sizeof(Entry));
		const char *pName = (const char *)this->pDirectory + uPos + sizeof(Entry);
		if(Entry.uNameLength >= uLength && strnicmp(pName, sName, uLength) == 0
			&& (Entry.uNameLength == uLength || pName[uLength] == '/'))
		{
			return true;
		}
		uPos += sizeof(Entry) + Entry.uNameLength;
	}
	return false;
}

//Writes the local header and keeps the entry for the directory. The name already has "/".
uint ZipWriter::AddEntry(const char *sName, ZIPDIRECTORYENTRY *pEntry)
{
	if(this->uEntries >= ZIP_MAX_ENTRIES)
	{
		return this->Fail(ZIP_TOO_LARGE);
	}

	const uint uLength = strlen(sName);
	pEntry->uSignature = ZIP_ENTRY_SIGNATURE;
	pEntry->uMadeBy = ZIP_VERSION;
	pEntry->uVersion = ZIP_VERSION;
	pEntry->uNameLength = (ushort)uLength;
	pEntry->uLocalOffset = this->uPosition;

	ZIPLOCAL Local;
	memset(&Local, 0, sizeof(Local));
	Local.uSignature = ZIP_LOCAL_SIGNATURE;
	Local.uVersion = pEntry->uVersion;
	Local.uMethod = pEntry->uMethod;
	Local.uTime = pEntry->uTime;
	Local.uDate = pEntry->uDate;
	Local.uNameLength = pEntry->uNameLength;

	const uint uNeeded = this->uDirectorySize + sizeof(ZIPDIRECTORYENTRY) + uLength;
	if(uNeeded > this->uDirectoryRoom)
	{
		const uint uRoom = uNeeded + this->uDirectoryRoom + DIRECTORY_STEP;
		byte *pNew = (byte *)realloc(this->pDirectory, uRoom);
		if(!pNew)
		{
			return this->Fail(ZIP_NO_MEMORY);
		}
		this->pDirectory = pNew;
		this->uDirectoryRoom = uRoom;
	}
	memcpy(this->pDirectory + this->uDirectorySize, pEntry, sizeof(ZIPDIRECTORYENTRY));
	memcpy(this->pDirectory + this->uDirectorySize + sizeof(ZIPDIRECTORYENTRY), sName, uLength);
	this->uDirectorySize = uNeeded;
	this->uEntries++;

	const uint uError = this->Write(&Local, sizeof(Local));
	return (uError == ZIP_OK) ? this->Write(sName, uLength) : uError;
}

//Copies a name with "/" between the directories, and at the end for a directory.
static void CopyName(const char *sName, bool bDirectory, char *sOut)
{
	uint uPos = 0;
	for(; sName[uPos]; uPos++)
	{
		sOut[uPos] = (sName[uPos] == '\\') ? '/' : sName[uPos];
	}
	if(bDirectory)
	{
		sOut[uPos++] = '/';
	}
	sOut[uPos] = '\0';
}

uint ZipWriter::AddDirectory(const char *sName, const SYSFILETIME *pTime)
{
	char sZipName[ZIP_MAX_NAME + 1];
	CopyName(sName, true, sZipName);

	ZIPDIRECTORYENTRY Entry;
	memset(&Entry, 0, sizeof(Entry));
	Entry.uAttributes = ZIP_ATTRIBUTE_DIRECTORY;
	ZipFromFileTime(pTime, &Entry.uDate, &Entry.uTime);
	return this->AddEntry(sZipName, &Entry);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint ZipWriter::AddFile(const char *sPath, const char *sName, const SYSFILEINFO *pInfo, ZIPPROGRESS Progress, void *pUser)
{
	if(pInfo->uSize > 0xFFFFFFFFull)
	{
		return this->Fail(ZIP_TOO_LARGE); //No Zip64.
	}
	if(Progress && !Progress(pUser, sName, 0, (uint)pInfo->uSize))
	{
		return this->Fail(ZIP_CANCELLED);
	}
	File Source(sPath, FILE_READ);
	if(!Source.IsOpen())
	{
		return this->Fail(ZIP_FILE_ERROR);
	}

	char sZipName[ZIP_MAX_NAME + 1];
	CopyName(sName, false, sZipName);

	ZIPDIRECTORYENTRY Entry;
	memset(&Entry, 0, sizeof(Entry));
	Entry.uMethod = pInfo->uSize ? ZIP_METHOD_DEFLATED : ZIP_METHOD_STORED;
	ZipFromFileTime(&pInfo->Modified, &Entry.uDate, &Entry.uTime);

	const uint uHeader = this->uPosition;
	const uint uEntryPosition = this->uDirectorySize;
	uint uError = this->AddEntry(sZipName, &Entry);
	if(uError != ZIP_OK)
	{
		return uError;
	}
	this->uFiles++;
	if(pInfo->uSize == 0)
	{
		return ZIP_OK;
	}

	const uint uDataPosition = this->uPosition;
	deflateReset(this->pStream);
	int iResult = Z_OK;
	while(iResult != Z_STREAM_END)
	{
		const uint uRead = Source.Read(this->pIn, ZIP_IN_SIZE);
		if(uRead == FILE_ERROR)
		{
			return this->Fail(ZIP_FILE_ERROR);
		}
		Entry.uCrc = Crc32(Entry.uCrc, this->pIn, uRead);
		Entry.uSize += uRead;
		this->pStream->next_in = this->pIn;
		this->pStream->avail_in = uRead;

		//When the output is not full, zlib has used all input. At the end of the file, with Z_FINISH, it is then done.
		do {
			const uint uRoom = ZIP_OUT_SIZE - this->uPending; //Never 0, it is written when it is full.
			this->pStream->next_out = this->pOut + this->uPending;
			this->pStream->avail_out = uRoom;
			iResult = deflate(this->pStream, uRead ? Z_NO_FLUSH : Z_FINISH);
			const uint uPacked = uRoom - this->pStream->avail_out;
			if(uPacked >= ZIP_IS_ZIP64 - this->uPosition)
			{
				return this->Fail(ZIP_TOO_LARGE);
			}
			this->uPending += uPacked;
			this->uPosition += uPacked;
			if(this->uPending == ZIP_OUT_SIZE && this->Flush() != ZIP_OK)
			{
				return ZIP_FILE_ERROR;
			}
		} while(this->pStream->avail_out == 0);

		if(Progress && !Progress(pUser, sName, Entry.uSize, (uint)pInfo->uSize))
		{
			return this->Fail(ZIP_CANCELLED);
		}
	}
	Entry.uPackedSize = this->uPosition - uDataPosition;

	//Now the checksum and the sizes are known: put them in the directory and in the local header.
	ZIPDIRECTORYENTRY *pEntry = (ZIPDIRECTORYENTRY *)(this->pDirectory + uEntryPosition);
	pEntry->uCrc = Entry.uCrc;
	pEntry->uPackedSize = Entry.uPackedSize;
	pEntry->uSize = Entry.uSize;

	const uint uValues[3] = {Entry.uCrc, Entry.uPackedSize, Entry.uSize};
	const uint uWritten = this->uPosition - this->uPending;
	if(uHeader >= uWritten)
	{
		memcpy(this->pOut + (uHeader - uWritten) + ZIP_LOCAL_SIZES, uValues, sizeof(uValues)); //Not in the file yet.
		return ZIP_OK;
	}
	if(this->Flush() != ZIP_OK || !this->Output.Seek(uHeader + ZIP_LOCAL_SIZES) || this->Output.Write(uValues, sizeof(uValues)) != sizeof(uValues)
		|| !this->Output.Seek(this->uPosition))
	{
		return this->Fail(ZIP_FILE_ERROR);
	}
	return ZIP_OK;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint ZipWriter::Add(const char *sPath, ZIPPROGRESS Progress, void *pUser)
{
	if(!this->Output.IsOpen())
	{
		return ZIP_FILE_ERROR; //After an error, which ErrorText() still has.
	}

	uint uLength = strlen(sPath);
	if(uLength < 3 || uLength >= APPLICATION_MAX_PATH)
	{
		return this->Stop(this->Fail(ZIP_BAD_NAME));
	}
	strcpy(this->sCurrent, sPath);
	while(uLength > 3 && this->sCurrent[uLength - 1] == '\\')
	{
		this->sCurrent[--uLength] = '\0';
	}

	SYSFILEINFO Info;
	if(!FileSystem::GetFileInfo(this->sCurrent, &Info))
	{
		return this->Stop(this->Fail(ZIP_FILE_ERROR));
	}

	//Where the name in the zip file starts: at the last part of the path. Empty for a whole disk.
	uint uNameStart = uLength;
	while(uNameStart > 3 && this->sCurrent[uNameStart - 1] != '\\')
	{
		uNameStart--;
	}
	const char *sName = this->sCurrent + uNameStart;
	if(sName[0] ? this->HasName(sName) : this->uEntries > 0)
	{
		return this->Stop(this->Fail(ZIP_DUPLICATE));
	}

	uint uError = ZIP_OK;
	if(Info.uAttributes & FILEATTRIB_DIRECTORY)
	{
		if(sName[0])
		{
			uError = this->AddDirectory(sName, &Info.Modified);
		}
		if(uError == ZIP_OK)
		{
			uError = this->AddTree(uLength, uNameStart, Progress, pUser);
		}
	}
	else{
		uError = this->AddFile(this->sCurrent, sName, &Info, Progress, pUser);
	}
	return (uError == ZIP_OK) ? ZIP_OK : this->Stop(uError);
}

//Everything in the directory in sCurrent. Not recursive, the stack of an application is too small for deep directories.
uint ZipWriter::AddTree(uint uPathLength, uint uNameStart, ZIPPROGRESS Progress, void *pUser)
{
	uint uPositions[MAX_DEPTH];		//Of ReadDirectory(), for each directory that it is in.
	ushort uLengths[MAX_DEPTH];		//Of the path of each.
	uint uDepth = 0;

	uPositions[0] = 0;
	uLengths[0] = (ushort)uPathLength;
	while(true)
	{
		SYSFILEINFO Info;
		const uint uLength = uLengths[uDepth];
		this->sCurrent[uLength] = '\0';
		const uint uFound = FileSystem::ReadDirectory(this->sCurrent, &uPositions[uDepth], &Info, 1);
		if(uFound == FILE_ERROR)
		{
			return this->Fail(ZIP_FILE_ERROR);
		}
		if(uFound == 0)
		{
			if(uDepth == 0)
			{
				return ZIP_OK;
			}
			uDepth--;
			continue;
		}

		//Only the path of a disk already ends with "\".
		const uint uNameAt = (this->sCurrent[uLength - 1] == '\\') ? uLength : uLength + 1;
		const uint uNewLength = uNameAt + strlen(Info.sName);
		if(uNewLength >= APPLICATION_MAX_PATH || uDepth + 1 >= MAX_DEPTH)
		{
			return this->Fail(ZIP_BAD_NAME);
		}
		this->sCurrent[uNameAt - 1] = '\\';
		strcpy(this->sCurrent + uNameAt, Info.sName);

		const char *sName = this->sCurrent + uNameStart;
		uint uError = ZIP_OK;
		if(Info.uAttributes & FILEATTRIB_DIRECTORY)
		{
			uError = this->AddDirectory(sName, &Info.Modified);
			uDepth++;
			uPositions[uDepth] = 0;
			uLengths[uDepth] = (ushort)uNewLength;
		}
		else if(strcmpi(this->sCurrent, this->sTarget) != 0 && strcmpi(this->sCurrent, this->sTemporary) != 0)
		{
			uError = this->AddFile(this->sCurrent, sName, &Info, Progress, pUser);
		}
		if(uError != ZIP_OK)
		{
			return uError;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
