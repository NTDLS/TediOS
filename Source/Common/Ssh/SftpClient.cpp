////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SSH_SFTPCLIENT_CPP_
#define _SSH_SFTPCLIENT_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of SftpClient.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../sprintf.H"
#include "SftpClient.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PART_SIZE			32768			//Of a file, in one request. All servers know that.
#define OUT_SIZE			(PART_SIZE + SFTP_PATH_SIZE)
#define IN_START			65536
#define MAX_ANSWER			(1024 * 1024)
#define SFTP_WINDOW			(4 * 1024 * 1024)	//More than all requests ask for.
#define ANSWER_TIMEOUT		60000

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

SftpClient::SftpClient(void) : Writer(NULL, 0)
{
	this->pClient = NULL;
	this->pOut = NULL;
	this->uNextId = 1;
	this->uStatus = SFTP_STATUS_OK;
	this->sError[0] = '\0';
	this->pIn = NULL;
	this->uInSize = 0;
	this->uInUsed = 0;
	this->uInDone = 0;
}

SftpClient::~SftpClient(void)
{
	free(this->pOut);
	free(this->pIn);
}

bool SftpClient::Fail(const char *sWhy)
{
	this->uStatus = SFTP_STATUS_FAILURE;
	strncpy(this->sError, sWhy, sizeof(this->sError) - 1);
	this->sError[sizeof(this->sError) - 1] = '\0';
	return false;
}

const char *SftpClient::Error(void)
{
	return this->pClient->HasEnded() ? this->pClient->Error() : this->sError;
}

bool SftpClient::Start(SshClient *pClient)
{
	uint uVersion;
	byte uType;
	this->pClient = pClient;
	this->pOut = (byte *)malloc(OUT_SIZE);
	this->pIn = (byte *)malloc(IN_START);
	this->uInSize = IN_START;
	if(!this->pOut || !this->pIn)
	{
		return this->Fail("There is not enough memory");
	}
	this->Writer = SshWriter(this->pOut, OUT_SIZE);
	if(!pClient->OpenChannel(this, SFTP_WINDOW) || !pClient->StartSubsystem("sftp"))
	{
		return this->Fail(pClient->Error());
	}
	this->uNextId = SFTP_VERSION; //It is in the place of the number.
	this->Begin(SFTP_INIT);
	if(!this->Send() || !this->ReadAnswer(&uVersion, &uType))
	{
		return false;
	}
	return uType == SFTP_ANSWER_VERSION ? true : this->Fail("The server does not know SFTP");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Messages:

//The data comes in any pieces, and is put together here.
void SftpClient::OnData(const byte *pData, uint uBytes, bool bErrors)
{
	if(bErrors)
	{
		return;
	}
	if(this->uInDone)
	{
		memmove(this->pIn, this->pIn + this->uInDone, this->uInUsed - this->uInDone);
		this->uInUsed -= this->uInDone;
		this->uInDone = 0;
	}
	if(this->uInUsed + uBytes > this->uInSize)
	{
		const uint uSize = (this->uInUsed + uBytes) * 2;
		byte *pMore = (byte *)realloc(this->pIn, uSize);
		if(!pMore)
		{
			this->Fail("There is not enough memory");
			this->pClient->Close();
			return;
		}
		this->pIn = pMore;
		this->uInSize = uSize;
	}
	memcpy(this->pIn + this->uInUsed, pData, uBytes);
	this->uInUsed += uBytes;
}

void SftpClient::Begin(byte uType)
{
	this->Writer.uUsed = 0;
	this->Writer.bFull = false;
	this->Writer.Number(0); //The length, when it is known.
	this->Writer.Byte(uType);
	this->Writer.Number(this->uNextId++);
}

bool SftpClient::Send(void)
{
	SshWriter Length(this->pOut, 4);
	Length.Number(this->Writer.uUsed - 4);
	if(this->Writer.bFull)
	{
		return this->Fail("The path is too long");
	}
	return this->pClient->Send(this->pOut, this->Writer.uUsed);
}

//What Reader has is valid until the next message is received.
bool SftpClient::ReadAnswer(uint *pId, byte *pType)
{
	const uint uStart = GetTickCount();
	for(;;)
	{
		this->Reader.Set(this->pIn + this->uInDone, this->uInUsed - this->uInDone);
		const uint uBytes = this->Reader.Number();
		if(!this->Reader.bBad)
		{
			if(uBytes < 5 || uBytes > MAX_ANSWER)
			{
				this->Fail("The server sent something else than SFTP");
				this->pClient->Close();
				return false;
			}
			if(this->Reader.uLeft >= uBytes)
			{
				this->Reader.Set(this->Reader.pData, uBytes);
				*pType = this->Reader.Byte();
				*pId = this->Reader.Number();
				this->uInDone += 4 + uBytes;
				return true;
			}
		}
		if(this->pClient->Process(ANSWER_TIMEOUT) == SSH_CLOSED && this->pClient->HasEnded())
		{
			return this->Fail(this->pClient->Error());
		}
		if(this->uInUsed == this->uInDone && GetTickCount() - uStart > 2 * ANSWER_TIMEOUT)
		{
			this->pClient->Close();
			return this->Fail("The server did not answer");
		}
	}
}

bool SftpClient::Ask(byte *pType)
{
	const uint uId = this->uNextId - 1;
	uint uGot;
	if(!this->Send() || !this->ReadAnswer(&uGot, pType))
	{
		return false;
	}
	return uGot == uId || this->Fail("The server answered something else");
}

bool SftpClient::TakeStatus(void)
{
	char sText[256];
	this->uStatus = this->Reader.Number();
	if(this->Reader.bBad)
	{
		return this->Fail("The server sent an answer that is not complete");
	}
	if(this->uStatus == SFTP_STATUS_OK)
	{
		return true;
	}
	this->Reader.Text(sText, sizeof(sText));
	SshTransport::MakePrintable(sText);
	const uint uKeep = this->uStatus;
	this->Fail(*sText ? sText : "The server could not do it");
	this->uStatus = uKeep;
	return false;
}

bool SftpClient::AskStatus(void)
{
	byte uType;
	if(!this->Ask(&uType))
	{
		return false;
	}
	return (uType == SFTP_STATUS) ? this->TakeStatus() : this->Fail("The server answered something else");
}

bool SftpClient::AskHandle(SFTPHANDLE *pOut)
{
	byte uType;
	if(!this->Ask(&uType))
	{
		return false;
	}
	if(uType == SFTP_HANDLE)
	{
		const byte *pHandle = this->Reader.String(&pOut->uBytes);
		if(!this->Reader.bBad && pOut->uBytes <= sizeof(pOut->Data))
		{
			memcpy(pOut->Data, pHandle, pOut->uBytes);
			return true;
		}
	}
	else if(uType == SFTP_STATUS && !this->TakeStatus())
	{
		return false;
	}
	return this->Fail("The server answered something else");
}

void SftpClient::TakeInfo(SFTPINFO *pOut)
{
	memset(pOut, 0, sizeof(SFTPINFO));
	const uint uWhat = this->Reader.Number();
	if(uWhat & SFTP_ATTR_SIZE)
	{
		pOut->bSize = true;
		pOut->uSize = this->Reader.Long();
	}
	if(uWhat & SFTP_ATTR_OWNER)
	{
		this->Reader.Long(); //The user and the group.
	}
	if(uWhat & SFTP_ATTR_MODE)
	{
		pOut->uMode = this->Reader.Number();
	}
	if(uWhat & SFTP_ATTR_TIME)
	{
		this->Reader.Number(); //When it was read.
		pOut->uModified = this->Reader.Number();
	}
	if(uWhat & SFTP_ATTR_EXTENDED)
	{
		uint uSkipped;
		for(uint uCount = this->Reader.Number(); uCount > 0 && !this->Reader.bBad; uCount--)
		{
			this->Reader.String(&uSkipped);
			this->Reader.String(&uSkipped);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Files and directories:

bool SftpClient::GetRealPath(const char *sPath, char *sOut)
{
	byte uType;
	this->Begin(SFTP_REALPATH);
	this->Writer.Text(sPath);
	if(!this->Ask(&uType))
	{
		return false;
	}
	if(uType == SFTP_NAME)
	{
		this->Reader.Number(); //It is one.
		return this->Reader.Text(sOut, SFTP_PATH_SIZE) || this->Fail("The path is too long");
	}
	return uType == SFTP_STATUS && !this->TakeStatus() ? false : this->Fail("The server answered something else");
}

bool SftpClient::GetInfo(const char *sPath, SFTPINFO *pOut, bool bLink)
{
	byte uType;
	this->Begin(bLink ? SFTP_LSTAT : SFTP_STAT);
	this->Writer.Text(sPath);
	if(!this->Ask(&uType))
	{
		return false;
	}
	if(uType == SFTP_ATTRS)
	{
		this->TakeInfo(pOut);
		return !this->Reader.bBad || this->Fail("The server sent an answer that is not complete");
	}
	return uType == SFTP_STATUS && !this->TakeStatus() ? false : this->Fail("The server answered something else");
}

bool SftpClient::ListDirectory(const char *sPath, SFTPENTRY pOnEntry, void *pUserData)
{
	SFTPHANDLE Handle;
	bool bGood = true;
	bool bMore = true;
	this->Begin(SFTP_OPENDIR);
	this->Writer.Text(sPath);
	if(!this->AskHandle(&Handle))
	{
		return false;
	}
	while(bMore && bGood)
	{
		byte uType;
		this->Begin(SFTP_READDIR);
		this->Writer.String(Handle.Data, Handle.uBytes);
		if(!this->Ask(&uType))
		{
			return false;
		}
		if(uType != SFTP_NAME)
		{
			bGood = uType == SFTP_STATUS && !this->TakeStatus() && this->uStatus == SFTP_STATUS_EOF; //That is the end.
			break;
		}
		for(uint uCount = this->Reader.Number(); uCount > 0 && bMore && !this->Reader.bBad; uCount--)
		{
			char sName[SFTP_HANDLE_SIZE * 2];
			uint uSkipped;
			SFTPINFO Info;
			const bool bName = this->Reader.Text(sName, sizeof(sName));
			this->Reader.String(&uSkipped); //The line that "ls -l" displays.
			this->TakeInfo(&Info);
			if(bName && !this->Reader.bBad && strcmp(sName, ".") != 0 && strcmp(sName, "..") != 0)
			{
				bMore = pOnEntry(pUserData, sName, &Info);
			}
		}
		bGood = !this->Reader.bBad || this->Fail("The server sent an answer that is not complete");
	}
	char sKeep[sizeof(this->sError)];
	strcpy(sKeep, this->sError);
	(void)this->CloseHandle(&Handle);
	return bGood || this->Fail(sKeep);
}

bool SftpClient::MakeDirectory(const char *sPath)
{
	this->Begin(SFTP_MKDIR);
	this->Writer.Text(sPath);
	this->Writer.Number(0); //The server chooses the permissions.
	return this->AskStatus();
}

bool SftpClient::SetTime(const char *sPath, uint uModified)
{
	this->Begin(SFTP_SETSTAT);
	this->Writer.Text(sPath);
	this->Writer.Number(SFTP_ATTR_TIME);
	this->Writer.Number(uModified);
	this->Writer.Number(uModified);
	return this->AskStatus();
}

bool SftpClient::Open(const char *sPath, uint uHow, SFTPHANDLE *pOut)
{
	this->Begin(SFTP_OPEN);
	this->Writer.Text(sPath);
	this->Writer.Number(uHow);
	this->Writer.Number(0); //The server chooses the permissions of a new one.
	return this->AskHandle(pOut);
}

bool SftpClient::CloseHandle(const SFTPHANDLE *pHandle)
{
	this->Begin(SFTP_CLOSE);
	this->Writer.String(pHandle->Data, pHandle->uBytes);
	return this->AskStatus();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Copying. The requests that are on their way are in a ring, in the order of the file.

bool SftpClient::AskPart(const SFTPHANDLE *pHandle, REQUEST *pRequest)
{
	pRequest->uId = this->uNextId;
	pRequest->bAnswered = false;
	pRequest->bEnd = false;
	this->Begin(SFTP_READ);
	this->Writer.String(pHandle->Data, pHandle->uBytes);
	this->Writer.Long(pRequest->uPosition);
	this->Writer.Number(pRequest->uBytes);
	return this->Send();
}

//The answers can come in another order, and with less than was asked for: then the rest of that part is asked for again. The file is written from its
//	start to its end. It goes on until the server says that there is no more, whatever size it had said before.
bool SftpClient::Download(const char *sFrom, File *pTo, SFTPPROGRESS pProgress, void *pUserData)
{
	SFTPHANDLE Handle;
	if(!this->Open(sFrom, SFTP_OPEN_READ, &Handle))
	{
		return false;
	}
	REQUEST *pRequests = (REQUEST *)calloc(SFTP_REQUESTS, sizeof(REQUEST));
	ui64 uAsked = 0;		//The position of the next request.
	ui64 uWritten = 0;
	uint uFirst = 0;
	uint uCount = 0;
	uint uLimit = 2;		//It grows, so that a small file does not ask for many parts after its end.
	bool bEnd = false;		//Nothing more is asked for.
	bool bGood = pRequests || this->Fail("There is not enough memory");
	while(!this->pClient->HasEnded())
	{
		while(bGood && !bEnd && uCount < uLimit)
		{
			REQUEST *pNew = &pRequests[(uFirst + uCount) % SFTP_REQUESTS];
			pNew->uPosition = uAsked;
			pNew->uBytes = PART_SIZE;
			pNew->pData = NULL;
			uAsked += PART_SIZE;
			uCount++;
			bGood = this->AskPart(&Handle, pNew);
		}
		if(uCount == 0)
		{
			break;
		}

		//After a failure the answers still come, and have to be taken before the next file.
		uint uId;
		byte uType;
		if(!this->ReadAnswer(&uId, &uType))
		{
			bGood = false;
			break;
		}
		REQUEST *pFound = NULL;
		for(uint uAt = 0; uAt < uCount && !pFound; uAt++)
		{
			REQUEST *pRequest = &pRequests[(uFirst + uAt) % SFTP_REQUESTS];
			pFound = (pRequest->uId == uId && !pRequest->bAnswered) ? pRequest : NULL;
		}
		if(!pFound)
		{
			bGood = this->Fail("The server answered something else");
			this->pClient->Close();
			break;
		}
		const byte *pData = NULL;
		if(uType == SFTP_DATA)
		{
			uint uBytes;
			pData = this->Reader.String(&uBytes);
			if(this->Reader.bBad || uBytes == 0 || uBytes > pFound->uBytes)
			{
				bGood = bGood && this->Fail("The server sent an answer that is not valid");
				uBytes = 0;
			}
			pFound->bAnswered = true;
			pFound->uBytes = uBytes;
		}
		else{
			char sKeep[sizeof(this->sError)];
			strcpy(sKeep, this->sError);
			const bool bNoMore = uType == SFTP_STATUS && !this->TakeStatus() && this->uStatus == SFTP_STATUS_EOF;
			if(!bGood)
			{
				this->Fail(sKeep); //The first one is the reason.
			}
			bGood = bGood && bNoMore;
			pFound->bAnswered = true;
			pFound->bEnd = true;
			pFound->uBytes = 0;
			bEnd = true;
		}
		if(bGood && pData && pFound != &pRequests[uFirst])
		{
			pFound->pData = (byte *)malloc(pFound->uBytes);
			bGood = pFound->pData || this->Fail("There is not enough memory");
			if(bGood)
			{
				memcpy(pFound->pData, pData, pFound->uBytes);
			}
			pData = NULL;
		}

		//All that are next in the file.
		while(uCount > 0 && pRequests[uFirst].bAnswered)
		{
			REQUEST *pNext = &pRequests[uFirst];
			const byte *pPart = pNext->pData ? pNext->pData : pData;
			if(bGood && !pNext->bEnd)
			{
				bGood = pTo->Write(pPart, pNext->uBytes) == pNext->uBytes || this->Fail(FileSystem::LastErrorText());
				uWritten += pNext->uBytes;
			}
			free(pNext->pData);
			pNext->pData = NULL;
			pData = NULL;
			const ui64 uPartEnd = (uCount > 1) ? pRequests[(uFirst + 1) % SFTP_REQUESTS].uPosition : uAsked;
			if(bGood && !pNext->bEnd && pNext->uPosition + pNext->uBytes < uPartEnd)
			{
				pNext->uPosition += pNext->uBytes;
				pNext->uBytes = (uint)(uPartEnd - pNext->uPosition);
				bGood = this->AskPart(&Handle, pNext);
				if(bGood)
				{
					break; //It stays the first one.
				}
			}
			uFirst = (uFirst + 1) % SFTP_REQUESTS;
			uCount--;
		}
		uLimit = (uLimit < SFTP_REQUESTS) ? uLimit + 1 : uLimit;
		if(bGood && pProgress && !pProgress(pUserData, uWritten))
		{
			bGood = this->Fail("It was stopped");
			bEnd = true;
		}
	}
	for(uint uAt = 0; pRequests && uAt < SFTP_REQUESTS; uAt++)
	{
		free(pRequests[uAt].pData);
	}
	free(pRequests);
	char sKeep[sizeof(this->sError)];
	strcpy(sKeep, this->sError);
	if(this->pClient->HasEnded())
	{
		return this->Fail(this->Error());
	}
	(void)this->CloseHandle(&Handle);
	return bGood || this->Fail(sKeep);
}

bool SftpClient::Upload(File *pFrom, const char *sTo, SFTPPROGRESS pProgress, void *pUserData)
{
	SFTPHANDLE Handle;
	if(!this->Open(sTo, SFTP_OPEN_WRITE | SFTP_OPEN_CREATE | SFTP_OPEN_TRUNCATE, &Handle))
	{
		return false;
	}
	byte *pPart = (byte *)malloc(PART_SIZE);
	ui64 uPosition = 0;
	ui64 uDone = 0;
	uint uCount = 0;
	uint uSizes[SFTP_REQUESTS]; //Of the parts that are on their way. All answers look the same, so their order does not matter.
	uint uFirst = 0;
	bool bEnd = false;
	bool bGood = pPart || this->Fail("There is not enough memory");
	while(!this->pClient->HasEnded())
	{
		while(bGood && !bEnd && uCount < SFTP_REQUESTS)
		{
			const uint uBytes = pFrom->Read(pPart, PART_SIZE);
			if(uBytes == FILE_ERROR)
			{
				bGood = this->Fail(FileSystem::LastErrorText());
				break;
			}
			if(uBytes == 0)
			{
				bEnd = true;
				break;
			}
			this->Begin(SFTP_WRITE);
			this->Writer.String(Handle.Data, Handle.uBytes);
			this->Writer.Long(uPosition);
			this->Writer.String(pPart, uBytes);
			uPosition += uBytes;
			uSizes[(uFirst + uCount) % SFTP_REQUESTS] = uBytes;
			uCount++;
			bGood = this->Send();
		}
		if(uCount == 0)
		{
			break;
		}
		uint uId;
		byte uType;
		char sKeep[sizeof(this->sError)];
		strcpy(sKeep, this->sError);
		if(!this->ReadAnswer(&uId, &uType))
		{
			bGood = false;
			break;
		}
		const bool bWritten = (uType == SFTP_STATUS) ? this->TakeStatus() : this->Fail("The server answered something else");
		if(!bGood)
		{
			this->Fail(sKeep);
		}
		bGood = bGood && bWritten;
		uDone += uSizes[uFirst];
		uFirst = (uFirst + 1) % SFTP_REQUESTS;
		uCount--;
		if(bGood && pProgress && !pProgress(pUserData, uDone))
		{
			bGood = this->Fail("It was stopped");
		}
	}
	free(pPart);
	if(this->pClient->HasEnded())
	{
		return this->Fail(this->Error());
	}
	char sKeep[sizeof(this->sError)];
	strcpy(sKeep, this->sError);
	const bool bClosed = this->CloseHandle(&Handle); //Some servers only say here that the disk is full.
	return bGood ? bClosed : this->Fail(sKeep);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
