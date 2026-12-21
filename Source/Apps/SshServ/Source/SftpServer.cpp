////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SSHSERV_SFTPSERVER_CPP_
#define _SSHSERV_SFTPSERVER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of SftpServer.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"
#include "SftpServer.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SFTP_VERSION		3

//Requests:
#define SFTP_INIT			1
#define SFTP_OPEN			3
#define SFTP_CLOSE			4
#define SFTP_READ			5
#define SFTP_WRITE			6
#define SFTP_LSTAT			7
#define SFTP_FSTAT			8
#define SFTP_SETSTAT		9
#define SFTP_FSETSTAT		10
#define SFTP_OPENDIR		11
#define SFTP_READDIR		12
#define SFTP_REMOVE			13
#define SFTP_MKDIR			14
#define SFTP_RMDIR			15
#define SFTP_REALPATH		16
#define SFTP_STAT			17
#define SFTP_RENAME			18
#define SFTP_EXTENDED		200

//Answers:
#define SFTP_ANSWER_VERSION	2
#define SFTP_STATUS			101
#define SFTP_HANDLE			102
#define SFTP_DATA			103
#define SFTP_NAME			104
#define SFTP_ATTRS			105
#define SFTP_EXTENDED_REPLY	201

//Of SFTP_STATUS:
#define STATUS_OK			0
#define STATUS_EOF			1
#define STATUS_NO_FILE		2
#define STATUS_DENIED		3
#define STATUS_FAILURE		4
#define STATUS_BAD_MESSAGE	5
#define STATUS_UNSUPPORTED	8

//How to open a file:
#define OPEN_READ			0x01
#define OPEN_WRITE			0x02
#define OPEN_APPEND			0x04
#define OPEN_CREATE			0x08
#define OPEN_TRUNCATE		0x10
#define OPEN_NEW			0x20	//Fails if it exists.

//Which attributes there are:
#define ATTR_SIZE			0x01
#define ATTR_OWNER			0x02
#define ATTR_MODE			0x04
#define ATTR_TIME			0x08

//Files of TediOS have no owner or rights, but clients display them. This is how Unix says it: directory or file, and what each kind of
//	user can do.
#define MODE_DIRECTORY		040755
#define MODE_FILE			0100644
#define MODE_READONLY		0100444

#define ROOT_LENGTH			3		//Of "C:\". The disks and what is above them can not be changed.
#define UNKNOWN_POSITION	0xFFFFFFFFFFFFFFFFull
#define HANDLE_SIZE			8		//Of a handle: which entry it is, and the number of that.
#define OPEN_STEP			16		//Entries for open files that are added at once.
#define READDIR_COUNT		32		//Names in one answer.
#define BLOCK_SIZE			4096	//What free space is counted in, for the client.
#define MAX_DISKS			26
#define MINUTES				60
#define DAY_SECONDS			86400

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

SftpServer::SftpServer(SftpStream *pStream) : Writer(NULL, 0)
{
	this->pStream = pStream;
	this->pIn = (byte *)malloc(SFTP_MAX_MESSAGE);
	this->pOut = (byte *)malloc(SFTP_MAX_MESSAGE);
	this->pOpen = NULL;
	this->uOpenCount = 0;
	this->Writer = SshWriter(this->pOut, SFTP_MAX_MESSAGE);
	this->uId = 0;
	this->uNextNumber = 1;
	this->bGood = this->pIn && this->pOut;
}

SftpServer::~SftpServer(void)
{
	for(uint uOpen = 0; uOpen < this->uOpenCount; uOpen++)
	{
		this->FreeHandle(&this->pOpen[uOpen]);
	}
	free(this->pOpen);
	free(this->pIn);
	free(this->pOut);
}

//A message is its length, its type, and what belongs to that.
void SftpServer::Run(void)
{
	while(this->bGood)
	{
		byte Length[4];
		if(!this->pStream->ReadInput(Length, sizeof(Length)))
		{
			return;
		}
		this->Reader.Set(Length, sizeof(Length));
		const uint uBytes = this->Reader.Number();
		if(uBytes == 0 || uBytes > SFTP_MAX_MESSAGE || !this->pStream->ReadInput(this->pIn, uBytes))
		{
			return;
		}
		this->Reader.Set(this->pIn, uBytes);
		const byte uType = this->Reader.Byte();
		this->uId = this->Reader.Number(); //For SFTP_INIT it is the version.
		this->Handle(uType);
	}
}

void SftpServer::Handle(byte uType)
{
	switch(uType)
	{
		case SFTP_INIT:		this->OnInit(); break;
		case SFTP_OPEN:		this->OnOpen(); break;
		case SFTP_CLOSE:	this->OnClose(); break;
		case SFTP_READ:		this->OnRead(); break;
		case SFTP_WRITE:	this->OnWrite(); break;
		case SFTP_STAT:
		case SFTP_LSTAT:	this->OnStat(false); break; //There are no links.
		case SFTP_FSTAT:	this->OnStat(true); break;
		case SFTP_SETSTAT:	this->OnSetStat(false); break;
		case SFTP_FSETSTAT:	this->OnSetStat(true); break;
		case SFTP_OPENDIR:	this->OnOpenDirectory(); break;
		case SFTP_READDIR:	this->OnReadDirectory(); break;
		case SFTP_REMOVE:	this->OnRemove(false); break;
		case SFTP_RMDIR:	this->OnRemove(true); break;
		case SFTP_MKDIR:	this->OnMakeDirectory(); break;
		case SFTP_REALPATH:	this->OnRealPath(); break;
		case SFTP_RENAME:	this->OnRename(false); break;
		case SFTP_EXTENDED:	this->OnExtended(); break;
		default:
			this->SendStatus(STATUS_UNSUPPORTED, "TediOS can not do that");
			break;
	}
}

//Which version this is, and the extensions with their versions.
void SftpServer::OnInit(void)
{
	static const char *const Extensions[][2] = { { "posix-rename@openssh.com", "1" }, { "statvfs@openssh.com", "2" },
		{ "limits@openssh.com", "1" }, { "copy-data", "1" } };
	this->uId = SFTP_VERSION; //In the place of the number.
	this->Begin(SFTP_ANSWER_VERSION);
	for(uint uNext = 0; uNext < sizeof(Extensions) / sizeof(Extensions[0]); uNext++)
	{
		this->Writer.Text(Extensions[uNext][0]);
		this->Writer.Text(Extensions[uNext][1]);
	}
	this->Send();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Answers:

void SftpServer::Begin(byte uType)
{
	this->Writer.uUsed = 0;
	this->Writer.bFull = false;
	this->Writer.Number(0); //The length, when it is known.
	this->Writer.Byte(uType);
	this->Writer.Number(this->uId);
}

void SftpServer::Send(void)
{
	SshWriter Length(this->pOut, 4);
	Length.Number(this->Writer.uUsed - 4);
	this->bGood = !this->Writer.bFull && this->pStream->SendOutput((const char *)this->pOut, this->Writer.uUsed);
}

void SftpServer::SendStatus(uint uStatus, const char *sText)
{
	this->Begin(SFTP_STATUS);
	this->Writer.Number(uStatus);
	this->Writer.Text(sText);
	this->Writer.Text("en"); //The language.
	this->Send();
}

void SftpServer::SendResult(bool bGood)
{
	if(bGood)
	{
		this->SendStatus(STATUS_OK, "Done");
		return;
	}
	this->SendError(FileSystem::LastError());
}

void SftpServer::SendError(uint uError)
{
	uint uStatus = STATUS_FAILURE;
	switch(uError)
	{
		case SFSERROR_NOT_FOUND:
		case SFSERROR_PATH_NOT_FOUND:
		case SFSERROR_NO_DISK:
		case SFSERROR_NO_DISC:
			uStatus = STATUS_NO_FILE;
			break;
		case SFSERROR_READ_ONLY:
		case SFSERROR_IN_USE:
			uStatus = STATUS_DENIED;
			break;
	}
	this->SendStatus(uStatus, (uError == SFSERROR_NONE) ? "That is not possible" : FileSystem::ErrorText(uError));
}

void SftpServer::SendHandle(const OPEN *pOpen)
{
	this->Begin(SFTP_HANDLE);
	this->Writer.Number(HANDLE_SIZE); //It is a string.
	this->Writer.Number((uint)(pOpen - this->pOpen));
	this->Writer.Number(pOpen->uNumber);
	this->Send();
}

void SftpServer::PutLong(ui64 uValue)
{
	this->Writer.Number((uint)(uValue >> 32));
	this->Writer.Number((uint)uValue);
}

void SftpServer::PutAttributes(const SYSFILEINFO *pInfo)
{
	const bool bDirectory = (pInfo->uAttributes & FILEATTRIB_DIRECTORY) != 0;
	const uint uTime = this->ToUnix(&pInfo->Modified);
	this->Writer.Number(ATTR_SIZE | ATTR_OWNER | ATTR_MODE | (uTime ? ATTR_TIME : 0));
	this->PutLong(pInfo->uSize);
	this->Writer.Number(0); //The user and the group.
	this->Writer.Number(0);
	this->Writer.Number(bDirectory ? MODE_DIRECTORY : (pInfo->uAttributes & FILEATTRIB_READONLY) ? MODE_READONLY : MODE_FILE);
	if(uTime)
	{
		this->Writer.Number(uTime); //When it was read, which TediOS does not know.
		this->Writer.Number(uTime);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//What is in a request:

ui64 SftpServer::GetLong(void)
{
	const ui64 uHigh = this->Reader.Number();
	const uint uLow = this->Reader.Number();
	return (uHigh << 32) | uLow;
}

static bool IsSlash(char cIn)
{
	return cIn == '/' || cIn == '\\';
}

static bool IsDiskName(const char *sName)
{
	const char cLetter = ToUpper(sName[0]);
	return cLetter >= 'A' && cLetter <= 'Z' && sName[1] == ':' && sName[2] == '\0';
}

//From a path of SFTP to one of TediOS. "." and ".." are worked out here, and never get to the file system.
static bool MakePath(const char *sIn, char *sOut)
{
	char sFull[APPLICATION_MAX_PATH + 8];
	const bool bDisk = sIn[0] && sIn[1] == ':' && (IsSlash(sIn[2]) || !sIn[2]);
	snprintf(sFull, sizeof(sFull), "%s/%s", (IsSlash(sIn[0]) || bDisk) ? "" : SFTP_START, sIn);

	uint uLength = 0; //Of sOut, which has no backslash at the end in here.
	sOut[0] = '\0';
	char *sPart = sFull;
	while(*sPart)
	{
		char *sEnd = sPart;
		while(*sEnd && !IsSlash(*sEnd))
		{
			sEnd++;
		}
		const bool bMore = *sEnd != '\0';
		*sEnd = '\0';
		if(strcmp(sPart, "..") == 0)
		{
			while(uLength > 0 && sOut[--uLength] != '\\');
			sOut[uLength] = '\0';
		}
		else if(*sPart && strcmp(sPart, ".") != 0)
		{
			const uint uPart = strlen(sPart);
			if((uLength == 0 && !IsDiskName(sPart)) || uLength + uPart + 2 > APPLICATION_MAX_PATH)
			{
				return false;
			}
			if(uLength)
			{
				sOut[uLength++] = '\\';
			}
			strcpy(sOut + uLength, sPart);
			uLength += uPart;
		}
		sPart = bMore ? sEnd + 1 : sEnd;
	}
	if(uLength == ROOT_LENGTH - 1)
	{
		strcpy(sOut + uLength, "\\"); //Only a disk has one.
	}
	sOut[0] = ToUpper(sOut[0]);
	return true;
}

bool SftpServer::GetPath(char *sOut)
{
	char sText[APPLICATION_MAX_PATH];
	const bool bText = this->Reader.Text(sText, sizeof(sText));
	if(this->Reader.bBad)
	{
		this->SendStatus(STATUS_BAD_MESSAGE, "The request is not complete");
		return false;
	}
	if(!bText || !MakePath(sText, sOut))
	{
		this->SendStatus(STATUS_NO_FILE, "There is no such path. It starts with a disk, like /C:/Apps");
		return false;
	}
	return true;
}

SftpServer::OPEN *SftpServer::GetHandle(bool bFile)
{
	uint uBytes;
	SshReader Handle;
	const byte *pHandle = this->Reader.String(&uBytes);
	Handle.Set(pHandle, uBytes);
	const uint uOpen = Handle.Number();
	const uint uNumber = Handle.Number();
	OPEN *pFound = (uBytes == HANDLE_SIZE && uOpen < this->uOpenCount) ? &this->pOpen[uOpen] : NULL;
	if(!pFound || !pFound->bUsed || pFound->uNumber != uNumber || (bFile && !pFound->pFile))
	{
		this->SendStatus(STATUS_FAILURE, "This handle is not open");
		return NULL;
	}
	return pFound;
}

SftpServer::OPEN *SftpServer::FindWritten(const char *sPath)
{
	for(uint uOpen = 0; uOpen < this->uOpenCount; uOpen++)
	{
		OPEN *pFound = &this->pOpen[uOpen];
		if(pFound->bUsed && pFound->bWrite && strcmpi(pFound->sPath, sPath) == 0)
		{
			return pFound;
		}
	}
	return NULL;
}

SftpServer::OPEN *SftpServer::NewHandle(const char *sPath)
{
	uint uOpen = 0;
	while(uOpen < this->uOpenCount && this->pOpen[uOpen].bUsed)
	{
		uOpen++;
	}
	if(uOpen == this->uOpenCount)
	{
		OPEN *pMore = (OPEN *)realloc(this->pOpen, (this->uOpenCount + OPEN_STEP) * sizeof(OPEN));
		if(!pMore)
		{
			this->SendError(SFSERROR_NO_MEMORY);
			return NULL;
		}
		memset(pMore + this->uOpenCount, 0, OPEN_STEP * sizeof(OPEN));
		this->pOpen = pMore;
		this->uOpenCount += OPEN_STEP;
	}
	OPEN *pNew = &this->pOpen[uOpen];
	memset(pNew, 0, sizeof(OPEN));
	pNew->bUsed = true;
	pNew->uNumber = this->uNextNumber++;
	strcpy(pNew->sPath, sPath);
	return pNew;
}

void SftpServer::FreeHandle(OPEN *pOpen)
{
	if(pOpen->bUsed && pOpen->pFile)
	{
		delete pOpen->pFile;
		if(pOpen->bSetTime)
		{
			FileSystem::SetFileTime(pOpen->sPath, &pOpen->Modified);
		}
	}
	pOpen->bUsed = false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Times:

uint SftpServer::ToUnix(const SYSFILETIME *pTime)
{
	const int iDays = pTime->uYear ? DayNumber(pTime->uYear, pTime->uMonth, pTime->uDay) : 0;
	if(iDays <= 0)
	{
		return 0;
	}
	const uint uLocal = (uint)iDays * DAY_SECONDS + (pTime->uHour * 60 + pTime->uMinute) * MINUTES + pTime->uSecond;
	//The offset depends on the time in UTC, so the first one can be wrong in the hours around the start or end of summer time.
	const uint uAbout = uLocal - this->Prefs.UtcOffset(uLocal) * MINUTES;
	return uLocal - this->Prefs.UtcOffset(uAbout) * MINUTES;
}

void SftpServer::FromUnix(uint uTime, SYSFILETIME *pOut)
{
	const uint uLocal = uTime + this->Prefs.UtcOffset(uTime) * MINUTES;
	const uint uSeconds = uLocal % DAY_SECONDS;
	SystemDate Date;
	DateOfDay(uLocal / DAY_SECONDS, &Date);
	memset(pOut, 0, sizeof(SYSFILETIME));
	pOut->uYear = (ushort)Date.Year;
	pOut->uMonth = (byte)Date.Month;
	pOut->uDay = (byte)Date.Date;
	pOut->uHour = (byte)(uSeconds / 3600);
	pOut->uMinute = (byte)(uSeconds / 60 % 60);
	pOut->uSecond = (byte)(uSeconds % 60);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Files:

//The root and the disks are not entries of a file system, so they are directories if they can be read.
static bool GetInfo(const char *sPath, SYSFILEINFO *pOut)
{
	if(strlen(sPath) > ROOT_LENGTH)
	{
		return FileSystem::GetFileInfo(sPath, pOut);
	}
	uint uPosition = 0;
	const bool bFound = !*sPath || FileSystem::ReadDirectory(sPath, &uPosition, pOut, 1) != FILE_ERROR;
	memset(pOut, 0, sizeof(SYSFILEINFO));
	pOut->uAttributes = FILEATTRIB_USED | FILEATTRIB_DIRECTORY;
	return bFound;
}

void SftpServer::OnOpen(void)
{
	char sPath[APPLICATION_MAX_PATH];
	if(!this->GetPath(sPath))
	{
		return;
	}
	const uint uHow = this->Reader.Number();
	const bool bWrite = (uHow & OPEN_WRITE) != 0;
	SYSFILEINFO Info;
	const bool bExists = GetInfo(sPath, &Info);
	if(bExists && ((Info.uAttributes & FILEATTRIB_DIRECTORY) || ((uHow & OPEN_CREATE) && (uHow & OPEN_NEW))))
	{
		this->SendError((Info.uAttributes & FILEATTRIB_DIRECTORY) ? SFSERROR_IS_DIRECTORY : SFSERROR_EXISTS);
		return;
	}

	OPEN *pNew = this->NewHandle(sPath);
	if(!pNew)
	{
		return;
	}
	uint uMode = (uHow & OPEN_READ) ? FILE_READ : 0;
	if(bWrite)
	{
		uMode |= FILE_WRITE | ((uHow & OPEN_CREATE) ? FILE_CREATE : 0) | ((uHow & OPEN_TRUNCATE) ? FILE_TRUNCATE : 0);
	}
	pNew->pFile = new File();
	if(!pNew->pFile->Open(sPath, uMode))
	{
		this->SendResult(false);
		this->FreeHandle(pNew);
		return;
	}
	pNew->bWrite = bWrite;
	pNew->bAppend = (uHow & OPEN_APPEND) != 0;
	pNew->uSize = (bExists && !(uMode & FILE_TRUNCATE)) ? Info.uSize : 0;
	if(bWrite)
	{
		this->pStream->LogChange("writes", sPath);
	}
	this->SendHandle(pNew);
}

void SftpServer::OnClose(void)
{
	OPEN *pOld = this->GetHandle(false);
	if(pOld)
	{
		this->FreeHandle(pOld);
		this->SendStatus(STATUS_OK, "Done");
	}
}

void SftpServer::OnRead(void)
{
	OPEN *pFrom = this->GetHandle(true);
	if(!pFrom)
	{
		return;
	}
	const ui64 uPosition = this->GetLong();
	uint uBytes = this->Reader.Number();
	uBytes = (uBytes < SFTP_MAX_DATA) ? uBytes : SFTP_MAX_DATA;
	if(uPosition >= pFrom->uSize || uBytes == 0)
	{
		this->SendStatus(STATUS_EOF, "The end of the file");
		return;
	}

	//Straight into the answer, after the number of bytes.
	this->Begin(SFTP_DATA);
	const bool bThere = uPosition == pFrom->uPosition || pFrom->pFile->Seek(uPosition);
	const uint uRead = bThere ? pFrom->pFile->Read(this->pOut + this->Writer.uUsed + 4, uBytes) : FILE_ERROR;
	if(uRead == FILE_ERROR || uRead == 0)
	{
		pFrom->uPosition = UNKNOWN_POSITION;
		this->SendResult(false);
		return;
	}
	pFrom->uPosition = uPosition + uRead;
	this->Writer.Number(uRead);
	this->Writer.uUsed += uRead;
	this->Send();
}

//Beyond the end of the file, what is between becomes zeros: a file of TediOS has no holes.
bool SftpServer::WriteAt(OPEN *pTo, ui64 uPosition, const void *pData, uint uBytes)
{
	static const byte Zeros[512] = { 0 };
	if(uPosition > 0xFFFFFFFFFFFFFFFFull - uBytes)
	{
		return false;
	}
	const ui64 uStart = (uPosition < pTo->uSize) ? uPosition : pTo->uSize;
	if(uStart != pTo->uPosition && !pTo->pFile->Seek(uStart))
	{
		pTo->uPosition = UNKNOWN_POSITION;
		return false;
	}
	ui64 uAt = uStart;
	pTo->uPosition = UNKNOWN_POSITION; //Until all of it has worked.
	while(uAt < uPosition)
	{
		const uint uPart = (uPosition - uAt < sizeof(Zeros)) ? (uint)(uPosition - uAt) : sizeof(Zeros);
		if(this->pStream->IsGone() || pTo->pFile->Write(Zeros, uPart) != uPart)
		{
			return false;
		}
		uAt += uPart;
		pTo->uSize = uAt;
	}
	if(uBytes && pTo->pFile->Write(pData, uBytes) != uBytes)
	{
		return false;
	}
	uAt += uBytes;
	pTo->uPosition = uAt;
	pTo->uSize = (uAt > pTo->uSize) ? uAt : pTo->uSize;
	return true;
}

bool SftpServer::SetSize(OPEN *pTo, ui64 uSize)
{
	if(uSize >= pTo->uSize)
	{
		return this->WriteAt(pTo, uSize, NULL, 0);
	}
	pTo->uPosition = UNKNOWN_POSITION;
	if(!pTo->pFile->SetSize(uSize))
	{
		return false;
	}
	pTo->uSize = uSize;
	return true;
}

void SftpServer::OnWrite(void)
{
	OPEN *pTo = this->GetHandle(true);
	if(!pTo)
	{
		return;
	}
	uint uBytes;
	const ui64 uPosition = this->GetLong();
	const byte *pData = this->Reader.String(&uBytes);
	if(this->Reader.bBad)
	{
		this->SendStatus(STATUS_BAD_MESSAGE, "The request is not complete");
		return;
	}
	if(!pTo->bWrite)
	{
		this->SendStatus(STATUS_DENIED, "It was opened for reading");
		return;
	}
	this->SendResult(this->WriteAt(pTo, pTo->bAppend ? pTo->uSize : uPosition, pData, uBytes));
}

//For "cp" of sftp: from one open file to another one, so that it does not go over the network twice.
void SftpServer::OnCopyData(void)
{
	OPEN *pFrom = this->GetHandle(true);
	if(!pFrom)
	{
		return;
	}
	ui64 uFrom = this->GetLong();
	ui64 uLeft = this->GetLong();
	uLeft = uLeft ? uLeft : 0xFFFFFFFFFFFFFFFFull; //0 is until the end.
	OPEN *pTo = this->GetHandle(true);
	if(!pTo)
	{
		return;
	}
	ui64 uTo = this->GetLong();
	if(!pTo->bWrite || pFrom == pTo || this->Reader.bBad)
	{
		this->SendError(SFSERROR_INVALID_PARAMETER);
		return;
	}
	bool bCopied = uFrom >= pFrom->uSize || pFrom->pFile->Seek(uFrom);
	pFrom->uPosition = UNKNOWN_POSITION;
	while(bCopied && uLeft > 0 && uFrom < pFrom->uSize && !this->pStream->IsGone())
	{
		//pOut is free until the answer.
		const uint uRead = pFrom->pFile->Read(this->pOut, (uLeft < SFTP_MAX_DATA) ? (uint)uLeft : SFTP_MAX_DATA);
		bCopied = uRead != FILE_ERROR && uRead > 0 && this->WriteAt(pTo, uTo, this->pOut, uRead);
		uFrom += uRead;
		uTo += uRead;
		uLeft -= uRead;
	}
	this->SendResult(bCopied);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Attributes:

void SftpServer::OnStat(bool bHandle)
{
	char sPath[APPLICATION_MAX_PATH];
	OPEN *pFile = bHandle ? this->GetHandle(false) : NULL;
	if(bHandle ? !pFile : !this->GetPath(sPath))
	{
		return;
	}
	SYSFILEINFO Info;
	if(!GetInfo(pFile ? pFile->sPath : sPath, &Info))
	{
		this->SendResult(false);
		return;
	}
	if(pFile && pFile->pFile)
	{
		Info.uSize = pFile->uSize;
	}
	this->Begin(SFTP_ATTRS);
	this->PutAttributes(&Info);
	this->Send();
}

//The time and the size. Scp sets the size after it has written over a larger file. Owners and rights are accepted and forgotten,
//	because clients always send them for what they upload.
void SftpServer::OnSetStat(bool bHandle)
{
	char sPath[APPLICATION_MAX_PATH];
	OPEN *pFile = bHandle ? this->GetHandle(true) : NULL;
	if(bHandle ? !pFile : !this->GetPath(sPath))
	{
		return;
	}
	//WinSCP says the path of a file that it still has open, which TediOS does not change by its path.
	pFile = bHandle ? pFile : this->FindWritten(sPath);
	const uint uWhich = this->Reader.Number();
	const ui64 uSize = (uWhich & ATTR_SIZE) ? this->GetLong() : 0;
	this->Reader.Bytes(((uWhich & ATTR_OWNER) ? 8 : 0) + ((uWhich & ATTR_MODE) ? 4 : 0) + ((uWhich & ATTR_TIME) ? 4 : 0));
	const uint uTime = (uWhich & ATTR_TIME) ? this->Reader.Number() : 0; //After the one when it was read, which is skipped.
	if(this->Reader.bBad)
	{
		this->SendStatus(STATUS_BAD_MESSAGE, "The request is not complete");
		return;
	}

	if(uWhich & ATTR_SIZE)
	{
		OPEN *pChange = pFile;
		if(!pFile)
		{
			//Of a path: the same on a file that is only open for this.
			SYSFILEINFO Info;
			const bool bFound = GetInfo(sPath, &Info);
			pChange = bFound ? this->NewHandle(sPath) : NULL;
			if(!pChange)
			{
				if(!bFound)
				{
					this->SendResult(false);
				}
				return;
			}
			pChange->uSize = Info.uSize;
			pChange->pFile = new File();
			pChange->bWrite = pChange->pFile->Open(sPath, FILE_WRITE);
		}
		const bool bChanged = pChange->bWrite && this->SetSize(pChange, uSize);
		const uint uError = bChanged ? SFSERROR_NONE : FileSystem::LastError();
		if(!pFile)
		{
			this->FreeHandle(pChange);
		}
		if(!bChanged)
		{
			this->SendError(uError);
			return;
		}
	}
	bool bSet = true;
	if(uWhich & ATTR_TIME)
	{
		SYSFILETIME Modified;
		this->FromUnix(uTime, &Modified);
		if(pFile)
		{
			pFile->Modified = Modified;
			pFile->bSetTime = true;
		}
		else{
			bSet = FileSystem::SetFileTime(sPath, &Modified);
		}
	}
	this->SendResult(bSet);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Directories:

void SftpServer::OnOpenDirectory(void)
{
	char sPath[APPLICATION_MAX_PATH];
	SYSFILEINFO Info;
	if(!this->GetPath(sPath))
	{
		return;
	}
	if(!GetInfo(sPath, &Info))
	{
		this->SendResult(false);
		return;
	}
	if(!(Info.uAttributes & FILEATTRIB_DIRECTORY))
	{
		this->SendError(SFSERROR_NOT_DIRECTORY);
		return;
	}
	OPEN *pNew = this->NewHandle(sPath);
	if(pNew)
	{
		this->SendHandle(pNew);
	}
}

//The disks are the directories of the root.
static uint ReadDisks(uint *uPosition, SYSFILEINFO *pOut, uint uMaxCount)
{
	SYSDISKINFO Disks[MAX_DISKS];
	const uint uDisks = FileSystem::ListDisks(Disks, MAX_DISKS);
	uint uCount = 0;
	while(uCount < uMaxCount && *uPosition < uDisks && *uPosition < MAX_DISKS)
	{
		memset(&pOut[uCount], 0, sizeof(SYSFILEINFO));
		snprintf(pOut[uCount].sName, FILE_MAX_NAME, "%c:", Disks[*uPosition].cLetter);
		pOut[uCount].uAttributes = FILEATTRIB_USED | FILEATTRIB_DIRECTORY;
		uCount++;
		(*uPosition)++;
	}
	return uCount;
}

//A line like that of "ls -l". Some clients display it as it is.
static void MakeLine(const SYSFILEINFO *pInfo, char *sOut, uint uSize)
{
	const SYSFILETIME *pTime = &pInfo->Modified;
	const char *sMode = (pInfo->uAttributes & FILEATTRIB_DIRECTORY) ? "drwxr-xr-x"
		: (pInfo->uAttributes & FILEATTRIB_READONLY) ? "-r--r--r--" : "-rw-r--r--";
	char sSize[24];
	char sSpaces[16];
	snprintf(sSize, sizeof(sSize), "%llu", pInfo->uSize);
	strcpy(sSpaces, "          ");
	const uint uDigits = strlen(sSize);
	sSpaces[(uDigits < 10) ? 10 - uDigits : 0] = '\0'; //Sizes line up up to 10 digits.
	snprintf(sOut, uSize, "%s    1 tedios   tedios   %s%s %04u-%02u-%02u %02u:%02u %s", sMode, sSpaces, sSize, pTime->uYear,
		pTime->uMonth, pTime->uDay, pTime->uHour, pTime->uMinute, pInfo->sName);
}

void SftpServer::OnReadDirectory(void)
{
	OPEN *pDirectory = this->GetHandle(false);
	if(!pDirectory)
	{
		return;
	}
	SYSFILEINFO *pInfo = (SYSFILEINFO *)calloc(READDIR_COUNT, sizeof(SYSFILEINFO));
	if(pDirectory->pFile || !pInfo)
	{
		this->SendError(pDirectory->pFile ? SFSERROR_NOT_DIRECTORY : SFSERROR_NO_MEMORY);
		free(pInfo);
		return;
	}
	const uint uCount = pDirectory->sPath[0] ? FileSystem::ReadDirectory(pDirectory->sPath, &pDirectory->uEntry, pInfo, READDIR_COUNT)
		: ReadDisks(&pDirectory->uEntry, pInfo, READDIR_COUNT);
	if(uCount == FILE_ERROR)
	{
		this->SendResult(false);
	}
	else if(uCount == 0)
	{
		this->SendStatus(STATUS_EOF, "The end of the directory");
	}
	else{
		this->Begin(SFTP_NAME);
		this->Writer.Number(uCount);
		for(uint uItem = 0; uItem < uCount; uItem++)
		{
			char sLine[FILE_MAX_NAME + 80];
			MakeLine(&pInfo[uItem], sLine, sizeof(sLine));
			this->Writer.Text(pInfo[uItem].sName);
			this->Writer.Text(sLine);
			this->PutAttributes(&pInfo[uItem]);
		}
		this->Send();
	}
	free(pInfo);
}

void SftpServer::OnMakeDirectory(void)
{
	char sPath[APPLICATION_MAX_PATH];
	if(!this->GetPath(sPath))
	{
		return;
	}
	if(strlen(sPath) <= ROOT_LENGTH)
	{
		this->SendStatus(STATUS_FAILURE, "Only disks can be there");
		return;
	}
	const bool bMade = FileSystem::CreateDirectory(sPath);
	if(bMade)
	{
		this->pStream->LogChange("makes the directory", sPath);
	}
	this->SendResult(bMade);
}

//A directory has to be empty. Clients delete what is in it first.
void SftpServer::OnRemove(bool bDirectory)
{
	char sPath[APPLICATION_MAX_PATH];
	if(!this->GetPath(sPath))
	{
		return;
	}
	if(strlen(sPath) <= ROOT_LENGTH)
	{
		this->SendStatus(STATUS_DENIED, "A disk can not be deleted");
		return;
	}
	const bool bGone = bDirectory ? FileSystem::DeleteDirectory(sPath) : FileSystem::DeleteFile(sPath);
	if(bGone)
	{
		this->pStream->LogChange("deletes", sPath);
	}
	this->SendResult(bGone);
}

//The complete path, in the way of SFTP: "C:\Apps" is "/C:/Apps". A client asks for "." to know where it starts.
void SftpServer::OnRealPath(void)
{
	char sPath[APPLICATION_MAX_PATH];
	char sOut[APPLICATION_MAX_PATH + 1];
	if(!this->GetPath(sPath))
	{
		return;
	}
	snprintf(sOut, sizeof(sOut), "/%s", sPath);
	for(char *sChar = sOut; *sChar; sChar++)
	{
		*sChar = (*sChar == '\\') ? '/' : *sChar;
	}
	if(strlen(sPath) == ROOT_LENGTH)
	{
		sOut[ROOT_LENGTH] = '\0'; //"/C:"
	}
	this->Begin(SFTP_NAME);
	this->Writer.Number(1);
	this->Writer.Text(sOut);
	this->Writer.Text(sOut);
	this->Writer.Number(0); //No attributes.
	this->Send();
}

//For copying to another disk.
bool SftpServer::OnProgress(FILEOPERATION *pOperation)
{
	return !((SftpServer *)pOperation->pUserData)->pStream->IsGone();
}

//bReplace: instead of a file that has the name already. Without it, that is an error. A directory is never replaced.
void SftpServer::OnRename(bool bReplace)
{
	char sFrom[APPLICATION_MAX_PATH];
	char sTo[APPLICATION_MAX_PATH];
	if(!this->GetPath(sFrom) || !this->GetPath(sTo))
	{
		return;
	}
	if(strlen(sFrom) <= ROOT_LENGTH || strlen(sTo) <= ROOT_LENGTH)
	{
		this->SendStatus(STATUS_DENIED, "A disk can not be renamed");
		return;
	}
	SYSFILEINFO From, To;
	FILEOPERATION Operation;
	memset(&Operation, 0, sizeof(Operation));
	Operation.OnProgress = &SftpServer::OnProgress;
	Operation.pUserData = this;
	const bool bFileOverFile = bReplace && strcmpi(sFrom, sTo) != 0 && GetInfo(sFrom, &From) && GetInfo(sTo, &To)
		&& !((From.uAttributes | To.uAttributes) & FILEATTRIB_DIRECTORY);
	bool bMoved;
	if(!bFileOverFile)
	{
		bMoved = FileSystem::Move(sFrom, sTo, &Operation);
	}
	else if(sFrom[0] == sTo[0])
	{
		bMoved = FileSystem::Replace(sFrom, sTo);
		Operation.uError = bMoved ? SFSERROR_NONE : FileSystem::LastError();
	}
	else{
		//To another disk: the old file stays until the copy is complete.
		bMoved = FileSystem::CopyFile(sFrom, sTo, &Operation) && FileSystem::DeleteTree(sFrom, &Operation);
	}
	if(!bMoved)
	{
		this->SendError(Operation.uError);
		return;
	}
	this->pStream->LogChange("renames", sFrom);
	this->pStream->LogChange("...to", sTo);
	this->SendResult(true);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The extensions:

void SftpServer::OnExtended(void)
{
	char sName[64];
	this->Reader.Text(sName, sizeof(sName));
	if(strcmp(sName, "posix-rename@openssh.com") == 0)
	{
		this->OnRename(true);
	}
	else if(strcmp(sName, "statvfs@openssh.com") == 0)
	{
		this->OnFreeSpace();
	}
	else if(strcmp(sName, "copy-data") == 0)
	{
		this->OnCopyData();
	}
	else if(strcmp(sName, "limits@openssh.com") == 0)
	{
		this->OnLimits();
	}
	else{
		this->SendStatus(STATUS_UNSUPPORTED, "TediOS can not do that");
	}
}

//How much a client can ask for at once. Without it, OpenSSH uses 32 KB.
void SftpServer::OnLimits(void)
{
	this->Begin(SFTP_EXTENDED_REPLY);
	this->PutLong(SFTP_MAX_MESSAGE);
	this->PutLong(SFTP_MAX_DATA); //To read.
	this->PutLong(SFTP_MAX_DATA); //To write.
	this->PutLong(0); //There is no limit to how many files are open.
	this->Send();
}

//For "df" of sftp.
void SftpServer::OnFreeSpace(void)
{
	char sPath[APPLICATION_MAX_PATH];
	if(!this->GetPath(sPath))
	{
		return;
	}
	SYSDISKINFO Disks[MAX_DISKS];
	const uint uDisks = FileSystem::ListDisks(Disks, MAX_DISKS);
	uint uDisk = 0;
	while(uDisk < uDisks && uDisk < MAX_DISKS && Disks[uDisk].cLetter != sPath[0])
	{
		uDisk++;
	}
	if(uDisk == uDisks || uDisk == MAX_DISKS)
	{
		this->SendError(SFSERROR_NO_DISK);
		return;
	}
	this->Begin(SFTP_EXTENDED_REPLY);
	this->PutLong(BLOCK_SIZE);
	this->PutLong(BLOCK_SIZE);
	this->PutLong(Disks[uDisk].uCapacity / BLOCK_SIZE);
	this->PutLong(Disks[uDisk].uFree / BLOCK_SIZE);
	this->PutLong(Disks[uDisk].uFree / BLOCK_SIZE); //For somebody who is not an administrator.
	this->PutLong(0); //How many files there can be, and two times how many more. There is no limit.
	this->PutLong(0);
	this->PutLong(0);
	this->PutLong(Disks[uDisk].cLetter); //A number that only this disk has.
	this->PutLong(Disks[uDisk].bReadOnly ? 1 : 0);
	this->PutLong(FILE_MAX_NAME - 1);
	this->Send();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
