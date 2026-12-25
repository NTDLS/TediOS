////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_RDPFILESOUT_CPP_
#define _RDPSERV_RDPFILESOUT_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of RdpFilesOut.h. The names in quotes are those of the document MS-RDPECLIP.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Text/TextBuffer.h"
#include "RdpFilesOut.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CLIP_DATA			5				//"Format Data Response"
#define CLIP_FILE			9				//"File Contents Response"
#define ANSWER_GOOD			0x0001
#define ANSWER_FAILED		0x0002
#define GIVE_SIZE			1
#define GIVE_PART			2

#define ENTRY_BYTES			592				//"CLIPRDR_FILEDESCRIPTOR"
#define ENTRY_NAME			260				//Characters of a path, with the null.
#define ENTRY_FLAGS			0x4064			//Attributes, time and size are there, and Windows displays its progress.
#define WINDOWS_READONLY	0x01
#define WINDOWS_DIRECTORY	0x10
#define WINDOWS_NORMAL		0x80

#define MAX_ENTRIES			50000
#define MAX_PART			(4 * 1024 * 1024)	//Clients ask for 64 KB to 1 MB.
#define MOST_WAITING		(4 * 1024 * 1024)	//Bytes that were read, and that the client has not taken yet.
#define MOST_IN_CHANNEL		(512 * 1024)		//More would hold up the drives and the texts.
#define OPEN_TIME			1000			//Milliseconds without a request, then the last file is closed: others may want to write to it.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

RdpFilesOut::RdpFilesOut(RdpChannel *pNewChannel)
{
	this->pChannel = pNewChannel;
	this->pZone = NULL;
	this->uThread = 0;
	memset(&this->ListLock, 0, sizeof(this->ListLock));
	memset(&this->Wake, 0, sizeof(this->Wake));
	this->bStop = false;
	memset(this->Lists, 0, sizeof(this->Lists));
	this->uRequests = 0;
	this->pFirstAnswer = NULL;
	this->pLastAnswer = NULL;
	this->uAnswerBytes = 0;
	this->bWorking = false;
	this->sProblem = NULL;
	this->pOpenList = NULL;
	this->uOpenEntry = 0;
	this->uOpenAt = 0;
}

RdpFilesOut::~RdpFilesOut(void)
{
	this->Stop();
	for(uint uList = 0; uList < FILEOUT_LISTS; uList++)
	{
		FILELIST *pList = &this->Lists[uList];
		pList->uUsers = 0;
		pList->bCurrent = false;
		pList->bLocked = false;
		if(pList->bUsed)
		{
			this->Release(pList);
		}
	}
	while(this->pFirstAnswer)
	{
		FILEANSWER *pAnswer = this->pFirstAnswer;
		this->pFirstAnswer = pAnswer->pNext;
		free(pAnswer->pData);
		free(pAnswer);
	}
}

bool RdpFilesOut::Start(const RDPTIMEZONE *pNewZone)
{
	this->pZone = pNewZone;
	return CreateThread(&RdpFilesOut::ThreadProc, this, &this->uThread);
}

//Waits until the thread has read what it reads now.
void RdpFilesOut::Stop(void)
{
	if(this->uThread)
	{
		int iExitCode;
		this->bStop = true;
		this->Wake.Set();
		WaitThread(this->uThread, WAIT_FOREVER, &iExitCode);
		this->uThread = 0;
	}
}

const char *RdpFilesOut::TakeProblem(void)
{
	MutexGuard Guard(&this->ListLock);
	const char *sResult = this->sProblem;
	this->sProblem = NULL;
	return sResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void RdpFilesOut::Release(FILELIST *pList)
{
	if(pList->uUsers || pList->bCurrent || pList->bLocked)
	{
		return;
	}
	for(uint uEntry = 0; uEntry < pList->uEntries; uEntry++)
	{
		free(pList->pEntries[uEntry].sPath);
	}
	free(pList->pEntries);
	free(pList->sPaths);
	memset(pList, 0, sizeof(*pList));
}

bool RdpFilesOut::Offer(char **sPaths, uint uCount)
{
	MutexGuard Guard(&this->ListLock);
	FILELIST *pFree = NULL;
	for(uint uList = 0; uList < FILEOUT_LISTS; uList++)
	{
		FILELIST *pList = &this->Lists[uList];
		if(pList->bCurrent)
		{
			pList->bCurrent = false;
			this->Release(pList);
		}
		pFree = pList->bUsed ? pFree : pList;
	}
	for(uint uList = 0; uList < FILEOUT_LISTS && !pFree; uList++) //The client forgets to unlock.
	{
		FILELIST *pList = &this->Lists[uList];
		if(!pList->uUsers)
		{
			pList->bLocked = false;
			this->Release(pList);
			pFree = pList;
		}
	}
	if(!sPaths || !pFree)
	{
		free(sPaths);
		return false;
	}
	pFree->bUsed = true;
	pFree->bCurrent = true;
	pFree->sPaths = sPaths;
	pFree->uPaths = uCount;
	return true;
}

void RdpFilesOut::Lock(uint uNumber)
{
	MutexGuard Guard(&this->ListLock);
	for(uint uList = 0; uList < FILEOUT_LISTS; uList++)
	{
		FILELIST *pList = &this->Lists[uList];
		if(pList->bCurrent)
		{
			pList->bLocked = true; //A second lock takes the place of the first one. The clipboard still has the files then.
			pList->uLock = uNumber;
		}
	}
}

void RdpFilesOut::Unlock(uint uNumber)
{
	MutexGuard Guard(&this->ListLock);
	for(uint uList = 0; uList < FILEOUT_LISTS; uList++)
	{
		FILELIST *pList = &this->Lists[uList];
		if(pList->bLocked && pList->uLock == uNumber)
		{
			pList->bLocked = false;
			this->Release(pList);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void RdpFilesOut::AddRequest(const FILEREQUEST *pRequest)
{
	{
		MutexGuard Guard(&this->ListLock);
		if(pRequest->pList && this->uRequests < FILEOUT_REQUESTS)
		{
			this->Requests[this->uRequests++] = *pRequest;
			pRequest->pList->uUsers++;
			this->Wake.Set();
			return;
		}
	}
	this->Refuse(pRequest);
}

void RdpFilesOut::AskList(void)
{
	FILEREQUEST Request;
	memset(&Request, 0, sizeof(Request));
	Request.bWantsList = true;
	for(uint uList = 0; uList < FILEOUT_LISTS; uList++) //Only this thread changes bCurrent.
	{
		Request.pList = this->Lists[uList].bCurrent ? &this->Lists[uList] : Request.pList;
	}
	this->AddRequest(&Request);
}

void RdpFilesOut::AskFile(RdpReader *pIn)
{
	FILEREQUEST Request;
	memset(&Request, 0, sizeof(Request));
	Request.uStream = pIn->Dword();
	Request.uEntry = pIn->Dword();
	Request.bWantsSize = (pIn->Dword() & GIVE_SIZE) != 0;
	const uint uLow = pIn->Dword();
	Request.uPosition = ((ui64)pIn->Dword() << 32) | uLow;
	Request.uBytes = pIn->Dword();
	if(pIn->Failed())
	{
		return;
	}
	const bool bHasLock = pIn->Left() >= 4;
	const uint uLock = bHasLock ? pIn->Dword() : 0;
	for(uint uList = 0; uList < FILEOUT_LISTS; uList++) //The one with the lock, if there is one.
	{
		FILELIST *pList = &this->Lists[uList];
		if(bHasLock && pList->bLocked && pList->uLock == uLock)
		{
			Request.pList = pList;
			break;
		}
		Request.pList = pList->bCurrent ? pList : Request.pList;
	}
	this->AddRequest(&Request);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Takes the message, which is from malloc().
void RdpFilesOut::AddAnswer(byte *pMessage, uint uBytes)
{
	FILEANSWER *pAnswer = (FILEANSWER *)malloc(sizeof(FILEANSWER));
	if(!pMessage || !pAnswer)
	{
		free(pMessage);
		free(pAnswer);
		return;
	}
	pAnswer->pNext = NULL;
	pAnswer->pData = pMessage;
	pAnswer->uBytes = uBytes;
	MutexGuard Guard(&this->ListLock);
	if(this->pFirstAnswer)
	{
		this->pLastAnswer->pNext = pAnswer;
	}
	else{
		this->pFirstAnswer = pAnswer;
	}
	this->pLastAnswer = pAnswer;
	this->uAnswerBytes += uBytes;
}

void RdpFilesOut::Refuse(const FILEREQUEST *pRequest)
{
	byte *pMessage = (byte *)malloc(16);
	RdpWriter Writer(pMessage, pMessage ? 16 : 0);
	Writer.Word(pRequest->bWantsList ? CLIP_DATA : CLIP_FILE);
	Writer.Word(ANSWER_FAILED);
	Writer.Dword(pRequest->bWantsList ? 0 : 4);
	if(!pRequest->bWantsList)
	{
		Writer.Dword(pRequest->uStream);
	}
	this->AddAnswer(pMessage, Writer.Length());
}

void RdpFilesOut::Update(void)
{
	MutexGuard Guard(&this->ListLock);
	while(this->pFirstAnswer && this->pChannel->Waiting() < MOST_IN_CHANNEL)
	{
		FILEANSWER *pAnswer = this->pFirstAnswer;
		this->pFirstAnswer = pAnswer->pNext;
		this->uAnswerBytes -= pAnswer->uBytes;
		(void)this->pChannel->AddOwn(pAnswer->pData, pAnswer->uBytes);
		free(pAnswer);
		this->Wake.Set(); //There can be room for more.
	}
}

bool RdpFilesOut::IsBusy(void)
{
	MutexGuard Guard(&this->ListLock);
	return this->uRequests || this->bWorking || this->pFirstAnswer;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int RdpFilesOut::ThreadProc(void *pArgument)
{
	((RdpFilesOut *)pArgument)->Work();
	return 0;
}

void RdpFilesOut::Work(void)
{
	while(!this->bStop)
	{
		FILEREQUEST Request;
		bool bAny = false;
		{
			MutexGuard Guard(&this->ListLock);
			this->Wake.Reset();
			if(this->uRequests && this->uAnswerBytes < MOST_WAITING)
			{
				Request = this->Requests[0];
				this->uRequests--;
				memmove(&this->Requests[0], &this->Requests[1], this->uRequests * sizeof(FILEREQUEST));
				bAny = true;
			}
			this->bWorking = bAny;
		}
		if(!bAny)
		{
			if(!this->bStop && !this->Wake.Wait(this->Open.IsOpen() ? OPEN_TIME : WAIT_FOREVER))
			{
				this->Open.Close();
				Sleep(1); //CTRL+C ends the wait at once, until the server has seen it.
			}
			continue;
		}
		if(Request.bWantsList)
		{
			this->AnswerList(&Request);
		}
		else{
			this->AnswerFile(&Request);
		}
		MutexGuard Guard(&this->ListLock);
		Request.pList->uUsers--;
		const FILELIST *pWasList = Request.pList;
		this->Release(Request.pList);
		if(!pWasList->bUsed && this->pOpenList == pWasList) //Another one can take its place.
		{
			this->Open.Close();
			this->pOpenList = NULL;
		}
	}
	this->Open.Close();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool RdpFilesOut::AddEntry(FILELIST *pList, const char *sPath, uint uName, const SYSFILEINFO *pInfo)
{
	if(pList->uEntries == pList->uRoom)
	{
		const uint uNew = pList->uRoom ? pList->uRoom * 2 : 64;
		OUTENTRY *pNew = (pList->uEntries < MAX_ENTRIES) ? (OUTENTRY *)realloc(pList->pEntries, uNew * sizeof(OUTENTRY)) : NULL;
		if(!pNew)
		{
			return false;
		}
		pList->pEntries = pNew;
		pList->uRoom = uNew;
	}
	OUTENTRY *pEntry = &pList->pEntries[pList->uEntries];
	pEntry->sPath = CopyString(sPath);
	pEntry->uName = uName;
	pEntry->Info = *pInfo;
	pList->uEntries += pEntry->sPath ? 1 : 0;
	return pEntry->sPath != NULL;
}

//What is in the directory of an entry.
bool RdpFilesOut::AddDirectory(FILELIST *pList, uint uEntry)
{
	const uint uName = pList->pEntries[uEntry].uName;
	char sDirectory[APPLICATION_MAX_PATH];
	char sPath[APPLICATION_MAX_PATH + FILE_MAX_NAME + 1];
	SYSFILEINFO Infos[16];
	uint uPosition = 0;
	uint uCount;
	strcpy(sDirectory, pList->pEntries[uEntry].sPath); //The entries can move.
	while(!this->bStop && (uCount = FileSystem::ReadDirectory(sDirectory, &uPosition, Infos, 16)) > 0)
	{
		if(uCount == FILE_ERROR)
		{
			return false;
		}
		for(uint uInfo = 0; uInfo < uCount; uInfo++)
		{
			const uint uLength = snprintf(sPath, sizeof(sPath), "%s\\%s", sDirectory, Infos[uInfo].sName);
			if(uLength >= APPLICATION_MAX_PATH || uLength - uName >= ENTRY_NAME) //Windows could not have it either.
			{
				MutexGuard Guard(&this->ListLock);
				this->sProblem = "pastes files, some are left out: their paths are too long";
				continue;
			}
			if(!this->AddEntry(pList, sPath, uName, &Infos[uInfo]))
			{
				return false;
			}
		}
	}
	return true;
}

//Everything that was copied, each directory before what is in it.
bool RdpFilesOut::ReadList(FILELIST *pList)
{
	for(uint uPath = 0; uPath < pList->uPaths; uPath++)
	{
		const char *sPath = pList->sPaths[uPath];
		SYSFILEINFO Info;
		const uint uName = LastIndexOf(sPath, '\\') + 1;
		if(!sPath[uName] || !FileSystem::GetFileInfo(sPath, &Info))
		{
			continue; //Gone since then.
		}
		if(!this->AddEntry(pList, sPath, uName, &Info))
		{
			return false;
		}
	}
	for(uint uEntry = 0; uEntry < pList->uEntries && !this->bStop; uEntry++)
	{
		if((pList->pEntries[uEntry].Info.uAttributes & FILEATTRIB_DIRECTORY) && !this->AddDirectory(pList, uEntry))
		{
			return false;
		}
	}
	return pList->uEntries > 0;
}

void RdpFilesOut::AnswerList(const FILEREQUEST *pRequest)
{
	FILELIST *pList = pRequest->pList;
	if(!pList->bRead)
	{
		pList->bRead = this->ReadList(pList);
		if(!pList->bRead)
		{
			MutexGuard Guard(&this->ListLock);
			this->sProblem = pList->uEntries ? "can not paste these files: a directory can not be read, or they are too many" : "can not paste: the files are gone";
			for(uint uEntry = 0; uEntry < pList->uEntries; uEntry++)
			{
				free(pList->pEntries[uEntry].sPath);
			}
			pList->uEntries = 0;
		}
	}
	const uint uBytes = 8 + 4 + pList->uEntries * ENTRY_BYTES;
	byte *pMessage = pList->bRead ? (byte *)malloc(uBytes) : NULL;
	if(!pMessage)
	{
		this->Refuse(pRequest);
		return;
	}
	RdpWriter Writer(pMessage, uBytes);
	Writer.Word(CLIP_DATA);
	Writer.Word(ANSWER_GOOD);
	Writer.Dword(uBytes - 8);
	Writer.Dword(pList->uEntries);
	for(uint uEntry = 0; uEntry < pList->uEntries; uEntry++)
	{
		const OUTENTRY *pEntry = &pList->pEntries[uEntry];
		const uint uAttributes = pEntry->Info.uAttributes;
		Writer.Dword(ENTRY_FLAGS);
		Writer.Zeros(32);
		Writer.Dword((uAttributes & FILEATTRIB_DIRECTORY) ? WINDOWS_DIRECTORY : (uAttributes & FILEATTRIB_READONLY) ? WINDOWS_READONLY : WINDOWS_NORMAL);
		Writer.Zeros(16);
		Writer.Long(RdpTimes::ToWindows(&pEntry->Info.Modified, this->pZone));
		const ui64 uSize = (uAttributes & FILEATTRIB_DIRECTORY) ? 0 : pEntry->Info.uSize;
		Writer.Dword((uint)(uSize >> 32));
		Writer.Dword((uint)uSize);
		uint uChars = 0;
		for(const char *sChar = pEntry->sPath + pEntry->uName; *sChar; sChar++, uChars++)
		{
			Writer.Word(Charset::FromFont((byte)*sChar));
		}
		Writer.Zeros((ENTRY_NAME - uChars) * 2);
	}
	this->AddAnswer(pMessage, uBytes);
}

void RdpFilesOut::AnswerFile(const FILEREQUEST *pRequest)
{
	FILELIST *pList = pRequest->pList;
	if(!pList->bRead || pRequest->uEntry >= pList->uEntries || (!pRequest->bWantsSize && pRequest->uBytes > MAX_PART))
	{
		this->Refuse(pRequest);
		return;
	}
	const uint uRoom = 8 + 4 + (pRequest->bWantsSize ? 8 : pRequest->uBytes);
	byte *pMessage = (byte *)malloc(uRoom);
	if(!pMessage)
	{
		this->Refuse(pRequest);
		return;
	}
	const OUTENTRY *pEntry = &pList->pEntries[pRequest->uEntry];
	uint uGot = 8;
	if(!pRequest->bWantsSize)
	{
		if(!this->Open.IsOpen() || this->pOpenList != pList || this->uOpenEntry != pRequest->uEntry)
		{
			this->Open.Open(pEntry->sPath, FILE_READ);
			this->pOpenList = pList;
			this->uOpenEntry = pRequest->uEntry;
			this->uOpenAt = 0;
		}
		if(this->Open.IsOpen() && this->uOpenAt != pRequest->uPosition)
		{
			this->uOpenAt = (pRequest->uPosition < pEntry->Info.uSize) ? pRequest->uPosition : pEntry->Info.uSize;
			if(!this->Open.Seek(this->uOpenAt))
			{
				this->Open.Close();
			}
		}
		uGot = (this->Open.IsOpen() && this->uOpenAt == pRequest->uPosition) ? this->Open.Read(pMessage + 12, pRequest->uBytes)
			: this->Open.IsOpen() ? 0 : FILE_ERROR;
		if(uGot == FILE_ERROR)
		{
			this->Open.Close();
			free(pMessage);
			this->Refuse(pRequest);
			return;
		}
		this->uOpenAt += uGot;
	}
	RdpWriter Writer(pMessage, uRoom);
	Writer.Word(CLIP_FILE);
	Writer.Word(ANSWER_GOOD);
	Writer.Dword(4 + uGot);
	Writer.Dword(pRequest->uStream);
	if(pRequest->bWantsSize)
	{
		Writer.Long(pEntry->Info.uSize);
	}
	this->AddAnswer(pMessage, 12 + uGot);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
