////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _ZIP_ZIPREADER_CPP_
#define _ZIP_ZIPREADER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of ZipReader.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../Crc32.h"
#include "ZipReader.h"
#include "ZipFormat.h"
#include "ZlibSetup.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ZipReader::ZipReader(void)
{
	this->pDirectory = NULL;
	this->pOffsets = NULL;
	this->pIn = NULL;
	this->pOut = NULL;
	this->uCount = 0;
}

ZipReader::~ZipReader(void)
{
	this->Close();
}

void ZipReader::Close(void)
{
	this->Input.Close();
	free(this->pDirectory);
	free(this->pOffsets);
	free(this->pIn);
	free(this->pOut);
	this->pDirectory = NULL;
	this->pOffsets = NULL;
	this->pIn = NULL;
	this->pOut = NULL;
	this->uCount = 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint ZipReader::Open(const char *sPath)
{
	this->Close();

	SYSFILEINFO Info;
	if(!FileSystem::GetFileInfo(sPath, &Info) || !this->Input.Open(sPath, FILE_READ))
	{
		return this->Fail(ZIP_FILE_ERROR);
	}

	uint uError = ZIP_NO_MEMORY;
	this->pIn = (byte *)malloc(ZIP_IN_SIZE);
	this->pOut = (byte *)malloc(ZIP_OUT_SIZE);
	if(this->pIn && this->pOut)
	{
		uError = (Info.uSize > 0xFFFFFFFFull) ? ZIP_TOO_LARGE : this->ReadDirectory((uint)Info.uSize); //No Zip64.
	}
	if(uError != ZIP_OK)
	{
		this->Fail(uError);
		this->Close();
	}
	return uError;
}

//All of it, or an error.
uint ZipReader::ReadAt(uint uPosition, void *pTo, uint uBytes)
{
	if(!this->Input.Seek(uPosition))
	{
		return ZIP_FILE_ERROR;
	}
	uint uDone = 0;
	while(uDone < uBytes)
	{
		const uint uRead = this->Input.Read((byte *)pTo + uDone, uBytes - uDone);
		if(uRead == FILE_ERROR)
		{
			return ZIP_FILE_ERROR;
		}
		if(uRead == 0)
		{
			return ZIP_DAMAGED;
		}
		uDone += uRead;
	}
	return ZIP_OK;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Finds the end record, reads the directory, and finds its entries.
uint ZipReader::ReadDirectory(uint uFileSize)
{
	if(uFileSize < sizeof(ZIPEND))
	{
		return ZIP_NOT_ZIP;
	}

	//It is at the end, but a comment can come after it.
	const uint uTailSize = (uFileSize < sizeof(ZIPEND) + ZIP_MAX_COMMENT) ? uFileSize : sizeof(ZIPEND) + ZIP_MAX_COMMENT;
	const uint uTailStart = uFileSize - uTailSize;
	byte *pTail = (byte *)malloc(uTailSize);
	if(!pTail)
	{
		return ZIP_NO_MEMORY;
	}
	uint uError = this->ReadAt(uTailStart, pTail, uTailSize);
	if(uError != ZIP_OK)
	{
		free(pTail);
		return uError;
	}

	ZIPEND End;
	uint uEndPosition = 0;
	bool bFound = false;
	for(uint uPos = uTailSize - sizeof(ZIPEND) + 1; uPos-- > 0 && !bFound; )
	{
		memcpy(&End, pTail + uPos, sizeof(End));
		uEndPosition = uTailStart + uPos;
		bFound = (End.uSignature == ZIP_END_SIGNATURE && End.uCommentLength <= uTailSize - sizeof(ZIPEND) - uPos);
	}
	free(pTail);
	if(!bFound)
	{
		return ZIP_NOT_ZIP;
	}

	if(End.uEntries == 0xFFFF || End.uDirectorySize == ZIP_IS_ZIP64 || End.uDirectoryOffset == ZIP_IS_ZIP64
		|| End.uDisk != 0 || End.uDirectoryDisk != 0 || End.uDiskEntries != End.uEntries)
	{
		return ZIP_NOT_SUPPORTED; //Zip64, or in several parts.
	}
	if(End.uDirectorySize > uEndPosition || End.uDirectoryOffset > uEndPosition - End.uDirectorySize
		|| End.uDirectorySize / sizeof(ZIPDIRECTORYENTRY) < End.uEntries)
	{
		return ZIP_DAMAGED;
	}
	this->uDataEnd = uEndPosition - End.uDirectorySize;
	this->uStart = this->uDataEnd - End.uDirectoryOffset;
	if(End.uEntries == 0)
	{
		return ZIP_OK;
	}

	this->pDirectory = (byte *)malloc(End.uDirectorySize);
	this->pOffsets = (uint *)malloc(End.uEntries * sizeof(uint));
	if(!this->pDirectory || !this->pOffsets)
	{
		return ZIP_NO_MEMORY;
	}
	uError = this->ReadAt(this->uDataEnd, this->pDirectory, End.uDirectorySize);
	if(uError != ZIP_OK)
	{
		return uError;
	}

	uint uPos = 0;
	for(uint uIndex = 0; uIndex < End.uEntries; uIndex++)
	{
		if(End.uDirectorySize - uPos < sizeof(ZIPDIRECTORYENTRY))
		{
			return ZIP_DAMAGED;
		}
		ZIPDIRECTORYENTRY Entry;
		memcpy(&Entry, this->pDirectory + uPos, sizeof(Entry));
		const uint uSize = sizeof(Entry) + Entry.uNameLength + Entry.uExtraLength + Entry.uCommentLength;
		if(Entry.uSignature != ZIP_ENTRY_SIGNATURE || uSize > End.uDirectorySize - uPos)
		{
			return ZIP_DAMAGED;
		}
		this->pOffsets[uIndex] = uPos;
		uPos += uSize;
	}
	this->uCount = End.uEntries;
	return ZIP_OK;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint ZipReader::Count(void)
{
	return this->uCount;
}

//Copies a name from the zip file: with "\" between directories, and without what has no meaning, like "/" at the start and ".".
//	Returns false if a disk of TediOS can not have it.
static bool CopyName(const byte *pName, uint uLength, char *sOut, bool *pDirectory)
{
	bool bValid = true;
	uint uOut = 0;
	uint uPos = 0;

	*pDirectory = uLength > 0 && (pName[uLength - 1] == '/' || pName[uLength - 1] == '\\');
	while(uPos < uLength)
	{
		const uint uPart = uPos;
		while(uPos < uLength && pName[uPos] != '/' && pName[uPos] != '\\')
		{
			uPos++;
		}
		const uint uPartLength = uPos - uPart;
		uPos++;
		if(uPartLength == 0 || (uPartLength == 1 && pName[uPart] == '.'))
		{
			continue;
		}
		if((uPartLength == 2 && pName[uPart] == '.' && pName[uPart + 1] == '.') || uPartLength >= FILE_MAX_NAME)
		{
			bValid = false;
		}

		if(uOut > 0 && uOut < ZIP_MAX_NAME - 1)
		{
			sOut[uOut++] = '\\';
		}
		for(uint uChar = uPart; uChar < uPart + uPartLength; uChar++)
		{
			if(uOut >= ZIP_MAX_NAME - 1)
			{
				bValid = false;
				break;
			}
			const bool bAllowed = pName[uChar] >= ' ' && pName[uChar] != ':';
			bValid = bValid && bAllowed;
			sOut[uOut++] = bAllowed ? (char)pName[uChar] : '?';
		}
	}
	sOut[uOut] = '\0';
	return bValid && (uOut > 0 || *pDirectory); //The directory itself, like "./", is fine. A file needs a name.
}

bool ZipReader::GetEntry(uint uIndex, ZIPENTRY *pEntry)
{
	if(uIndex >= this->uCount)
	{
		return false;
	}

	ZIPDIRECTORYENTRY Entry;
	const byte *pSource = this->pDirectory + this->pOffsets[uIndex];
	memcpy(&Entry, pSource, sizeof(Entry));

	pEntry->bValidName = CopyName(pSource + sizeof(Entry), Entry.uNameLength, pEntry->sName, &pEntry->bDirectory);
	pEntry->bPassword = (Entry.uFlags & ZIP_FLAG_ENCRYPTED) != 0;
	pEntry->bSupported = (Entry.uMethod == ZIP_METHOD_STORED || Entry.uMethod == ZIP_METHOD_DEFLATED)
		&& Entry.uSize != ZIP_IS_ZIP64 && Entry.uPackedSize != ZIP_IS_ZIP64 && Entry.uLocalOffset != ZIP_IS_ZIP64;
	pEntry->uSize = Entry.uSize;
	pEntry->uPackedSize = Entry.uPackedSize;
	pEntry->uCrc = Entry.uCrc;
	ZipToFileTime(Entry.uDate, Entry.uTime, &pEntry->Modified);
	return true;
}

bool ZipReader::GetTarget(const ZIPENTRY *pEntry, const char *sDirectory, char *sOut)
{
	uint uLength = strlen(sDirectory);
	while(uLength > 0 && sDirectory[uLength - 1] == '\\')
	{
		uLength--;
	}
	if(!pEntry->bValidName || uLength + 1 + strlen(pEntry->sName) >= APPLICATION_MAX_PATH)
	{
		return false;
	}
	memcpy(sOut, sDirectory, uLength);
	sOut[uLength] = '\\';
	strcpy(sOut + uLength + 1, pEntry->sName);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Creates the directories in a complete path that do not exist, up to the last "\". The path only changes while it works.
uint ZipReader::MakeDirectories(char *sPath)
{
	for(uint uPos = 3; sPath[uPos]; uPos++) //After "C:\".
	{
		if(sPath[uPos] != '\\')
		{
			continue;
		}
		sPath[uPos] = '\0';
		SYSFILEINFO Info;
		//If it is a file, creating the directory fails, with an error that says so.
		const bool bReady = (FileSystem::GetFileInfo(sPath, &Info) && (Info.uAttributes & FILEATTRIB_DIRECTORY))
			|| FileSystem::CreateDirectory(sPath);
		sPath[uPos] = '\\';
		if(!bReady)
		{
			return this->Fail(ZIP_FILE_ERROR);
		}
	}
	return ZIP_OK;
}

uint ZipReader::Extract(uint uIndex, const char *sDirectory, ZIPPROGRESS Progress, void *pUser)
{
	ZIPENTRY Entry;
	if(!this->GetEntry(uIndex, &Entry))
	{
		return this->Fail(ZIP_DAMAGED);
	}
	if(!sDirectory)
	{
		return Entry.bDirectory ? ZIP_OK : this->Unpack(uIndex, &Entry, NULL, Progress, pUser);
	}

	char sTarget[APPLICATION_MAX_PATH + 1]; //One more for a "\" after a directory.
	if(!this->GetTarget(&Entry, sDirectory, sTarget))
	{
		return this->Fail(ZIP_BAD_NAME);
	}
	if(Entry.bDirectory)
	{
		const uint uLength = strlen(sTarget);
		strcpy(sTarget + uLength, Entry.sName[0] ? "\\" : "");
		const uint uError = this->MakeDirectories(sTarget);
		if(uError == ZIP_OK && Entry.sName[0])
		{
			sTarget[uLength] = '\0';
			FileSystem::SetFileTime(sTarget, &Entry.Modified); //Not worth an error, and not every entry has one.
		}
		return uError;
	}

	uint uError = this->MakeDirectories(sTarget);
	if(uError != ZIP_OK)
	{
		return uError;
	}
	char sTemporary[APPLICATION_MAX_PATH];
	if(!FileSystem::MakeTemporary(sTarget, sTemporary))
	{
		return this->Fail(ZIP_BAD_NAME);
	}
	File Output(sTemporary, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE);
	if(!Output.IsOpen())
	{
		return this->Fail(ZIP_FILE_ERROR);
	}
	uError = this->Unpack(uIndex, &Entry, &Output, Progress, pUser);
	Output.Close();
	if(uError == ZIP_OK)
	{
		FileSystem::SetFileTime(sTemporary, &Entry.Modified);
		if(!FileSystem::Replace(sTemporary, sTarget))
		{
			uError = this->Fail(ZIP_FILE_ERROR);
		}
	}
	if(uError != ZIP_OK)
	{
		FileSystem::DeleteFile(sTemporary);
	}
	return uError;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Reads the data of a file, and writes the result to pTarget, if that is not NULL.
uint ZipReader::Unpack(uint uIndex, const ZIPENTRY *pEntry, File *pTarget, ZIPPROGRESS Progress, void *pUser)
{
	if(pEntry->bPassword)
	{
		return this->Fail(ZIP_PASSWORD);
	}
	if(!pEntry->bSupported)
	{
		return this->Fail(ZIP_NOT_SUPPORTED);
	}
	ZIPDIRECTORYENTRY Entry;
	memcpy(&Entry, this->pDirectory + this->pOffsets[uIndex], sizeof(Entry));

	//The local header says where the data starts. The sizes in it can be missing, the directory always has them.
	const uint uAvailable = this->uDataEnd - this->uStart;
	ZIPLOCAL Local;
	if(uAvailable < sizeof(Local) || Entry.uLocalOffset > uAvailable - sizeof(Local))
	{
		return this->Fail(ZIP_DAMAGED);
	}
	uint uError = this->ReadAt(this->uStart + Entry.uLocalOffset, &Local, sizeof(Local));
	if(uError != ZIP_OK)
	{
		return this->Fail(uError);
	}
	const uint uBehind = uAvailable - Entry.uLocalOffset - sizeof(Local);
	const uint uNames = Local.uNameLength + Local.uExtraLength;
	const bool bStored = (Entry.uMethod == ZIP_METHOD_STORED);
	if(Local.uSignature != ZIP_LOCAL_SIGNATURE || uNames > uBehind || Entry.uPackedSize > uBehind - uNames
		|| (bStored && Entry.uPackedSize != Entry.uSize))
	{
		return this->Fail(ZIP_DAMAGED);
	}
	if(!this->Input.Seek(this->uStart + Entry.uLocalOffset + sizeof(Local) + uNames))
	{
		return this->Fail(ZIP_FILE_ERROR);
	}
	if(Progress && !Progress(pUser, pEntry->sName, 0, Entry.uSize))
	{
		return this->Fail(ZIP_CANCELLED);
	}

	z_stream Stream;
	memset(&Stream, 0, sizeof(Stream));
	Stream.zalloc = ZlibAlloc;
	Stream.zfree = ZlibFree;
	if(!bStored && inflateInit2(&Stream, -MAX_WBITS) != Z_OK) //Negative: without the header of zlib.
	{
		return this->Fail(ZIP_NO_MEMORY);
	}

	uint uLeft = Entry.uPackedSize;
	uint uDone = 0;
	uint uCrc = 0;
	bool bEnd = (bStored && uLeft == 0);
	bool bFull = false; //The output was full, so zlib can have more of it without needing input.
	while(!bEnd && uError == ZIP_OK)
	{
		uint uRead = 0;
		if(Stream.avail_in == 0 && uLeft > 0)
		{
			uRead = this->Input.Read(this->pIn, (uLeft < ZIP_IN_SIZE) ? uLeft : ZIP_IN_SIZE);
			if(uRead == 0 || uRead == FILE_ERROR)
			{
				uError = this->Fail(uRead == 0 ? ZIP_DAMAGED : ZIP_FILE_ERROR);
				break;
			}
			uLeft -= uRead;
		}
		else if(Stream.avail_in == 0 && !bFull)
		{
			uError = this->Fail(ZIP_DAMAGED); //The data ends too early.
			break;
		}

		const byte *pData = this->pIn;
		uint uData = uRead;
		if(bStored)
		{
			bEnd = (uLeft == 0);
		}
		else{
			if(uRead > 0)
			{
				Stream.next_in = this->pIn;
				Stream.avail_in = uRead;
			}
			Stream.next_out = this->pOut;
			Stream.avail_out = ZIP_OUT_SIZE;
			const int iResult = inflate(&Stream, Z_NO_FLUSH);
			if(iResult != Z_OK && iResult != Z_STREAM_END && iResult != Z_BUF_ERROR)
			{
				uError = this->Fail(iResult == Z_MEM_ERROR ? ZIP_NO_MEMORY : ZIP_DAMAGED);
				break;
			}
			bEnd = (iResult == Z_STREAM_END);
			bFull = (Stream.avail_out == 0);
			pData = this->pOut;
			uData = ZIP_OUT_SIZE - Stream.avail_out;
		}

		if(uData > Entry.uSize - uDone)
		{
			uError = this->Fail(ZIP_DAMAGED);
			break;
		}
		uCrc = Crc32(uCrc, pData, uData);
		uDone += uData;
		if(pTarget && uData > 0 && pTarget->Write(pData, uData) != uData)
		{
			uError = this->Fail(ZIP_FILE_ERROR);
		}
		else if(Progress && !Progress(pUser, pEntry->sName, uDone, Entry.uSize))
		{
			uError = this->Fail(ZIP_CANCELLED);
		}
	}
	if(!bStored)
	{
		inflateEnd(&Stream);
	}
	if(uError == ZIP_OK && (uDone != Entry.uSize || uCrc != Entry.uCrc))
	{
		uError = this->Fail(ZIP_DAMAGED);
	}
	return uError;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
