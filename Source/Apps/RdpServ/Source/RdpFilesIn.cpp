////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_RDPFILESIN_CPP_
#define _RDPSERV_RDPFILESIN_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of RdpFilesIn.h. The names in quotes are those of the document MS-RDPECLIP.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Text/TextBuffer.h"
#include "RdpFilesIn.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CLIP_GIVE_FILE		8				//"File Contents Request"
#define GIVE_SIZE			1
#define GIVE_PART			2

#define ENTRY_HAS_ATTRIBUTES	0x0004
#define ENTRY_HAS_TIME		0x0020
#define ENTRY_HAS_SIZE		0x0040
#define WINDOWS_DIRECTORY	0x10

#define NOT_LISTED			0xFFFFFFFF
#define PART_BYTES			(64 * 1024)
#define CLIENT_TIME			45000			//Milliseconds until a request has failed.

//The number of a request, "streamId".
#define SLOT_BITS			1
#define JOB_BITS			5
#define PART_BITS			2

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

RdpFilesIn::RdpFilesIn(RdpChannel *pNewChannel, uint uNewSlot, uint uNewLock)
{
	this->pChannel = pNewChannel;
	this->uSlot = uNewSlot;
	this->uLock = uNewLock;
	this->pEntries = NULL;
	this->uEntries = 0;
	this->uRoom = 0;
	this->pJobs = NULL;
	this->uJobs = 0;
	this->uGeneration = 0;
}

RdpFilesIn::~RdpFilesIn(void)
{
	this->Server.Remove(); //Everybody who waits gets an error.
	for(uint uJob = 0; this->pJobs && uJob < FILEIN_JOBS; uJob++)
	{
		free(this->pJobs[uJob].pData);
	}
	free(this->pJobs);
	for(uint uEntry = 0; uEntry < this->uEntries; uEntry++)
	{
		free(this->pEntries[uEntry].sPath);
	}
	free(this->pEntries);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool RdpFilesIn::Create(const byte *pList, uint uBytes, const RDPTIMEZONE *pZone, const char **sError)
{
	RdpReader Reader(pList, uBytes);
	const uint uCount = Reader.Dword();
	*sError = "copied files, but there is not enough memory for the list";
	this->pJobs = (JOB *)calloc(FILEIN_JOBS, sizeof(JOB));
	if(!this->pJobs)
	{
		return false;
	}
	for(uint uIndex = 0; uIndex < uCount; uIndex++)
	{
		RdpReader Entry = Reader.Part(FILE_ENTRY);
		if(Reader.Failed())
		{
			*sError = "copied files, but the list is damaged";
			return false;
		}
		if(!this->AddEntry(&Entry, uIndex, pZone))
		{
			return false;
		}
	}
	if(!this->uEntries)
	{
		*sError = NULL; //Nothing that TediOS could use, or nothing at all.
		return false;
	}
	this->Sort();
	*sError = "copied files, but there is no drive for them";
	return this->Server.Create("Remote clipboard", 0, true, true);
}

//False without memory. A name that is not one inside the list is left out.
bool RdpFilesIn::AddEntry(RdpReader *pIn, uint uIndex, const RDPTIMEZONE *pZone)
{
	SYSFILEINFO Info;
	char sPath[APPLICATION_MAX_PATH];
	uint uPath = 0;
	memset(&Info, 0, sizeof(Info));
	const uint uHas = pIn->Dword();
	pIn->Skip(32);
	const uint uAttributes = pIn->Dword();
	pIn->Skip(16);
	RdpTimes::FromWindows((uHas & ENTRY_HAS_TIME) ? pIn->Long() : (pIn->Skip(8), 0), pZone, &Info.Modified);
	Info.Created = Info.Modified;
	const bool bDirectory = (uHas & ENTRY_HAS_ATTRIBUTES) && (uAttributes & WINDOWS_DIRECTORY);
	Info.uAttributes = FILEATTRIB_USED | (bDirectory ? FILEATTRIB_DIRECTORY : 0);
	const uint uHigh = pIn->Dword();
	const uint uLow = pIn->Dword();
	Info.uSize = (!bDirectory && (uHas & ENTRY_HAS_SIZE)) ? ((ui64)uHigh << 32) | uLow : 0;
	const byte *pName = pIn->Bytes(FILE_ENTRY_NAME);
	if(!pName)
	{
		return true;
	}

	//Each part of the path, up to a null.
	sPath[0] = '\\';
	sPath[1] = '\0';
	uint uStart = 0;
	for(uint uUnit = 0; ; uUnit++)
	{
		const uint uCode = (uUnit < FILE_ENTRY_NAME / 2) ? pName[uUnit * 2] | (pName[uUnit * 2 + 1] << 8) : 0;
		if(uCode && uCode != '\\' && uCode != '/')
		{
			continue;
		}
		char sPart[FILE_MAX_NAME];
		if(!this->Names.FromWindows(sPath, pName + uStart * 2, uUnit - uStart, sPart) || uPath + 1 + strlen(sPart) >= APPLICATION_MAX_PATH - 2)
		{
			return true; //Also "C:" and "..". The two characters less are for the letter of the drive.
		}
		uPath += snprintf(sPath + uPath, sizeof(sPath) - uPath, "\\%s", sPart);
		uStart = uUnit + 1;
		if(!uCode)
		{
			break;
		}

		//A directory that holds it. It can be missing in the list. The files of one follow each other, so this adds few of them twice.
		SYSFILEINFO Parent = Info;
		Parent.uAttributes = FILEATTRIB_USED | FILEATTRIB_DIRECTORY;
		Parent.uSize = 0;
		const CLIENTENTRY *pLast = this->uEntries ? &this->pEntries[this->uEntries - 1] : NULL;
		const bool bSame = pLast && strnicmp(pLast->sPath, sPath, uPath) == 0 && (pLast->sPath[uPath] == '\\'
			|| (!pLast->sPath[uPath] && (pLast->Info.uAttributes & FILEATTRIB_DIRECTORY)));
		if(!bSame && !this->AddPath(sPath, NOT_LISTED, &Parent, true))
		{
			return false;
		}
	}
	return this->AddPath(sPath, uIndex, &Info, bDirectory || (uHas & ENTRY_HAS_SIZE));
}

bool RdpFilesIn::AddPath(const char *sPath, uint uIndex, const SYSFILEINFO *pInfo, bool bHasSize)
{
	if(this->uEntries == this->uRoom)
	{
		const uint uNew = this->uRoom ? this->uRoom * 2 : 64;
		CLIENTENTRY *pNew = (CLIENTENTRY *)realloc(this->pEntries, uNew * sizeof(CLIENTENTRY));
		if(!pNew)
		{
			return false;
		}
		this->pEntries = pNew;
		this->uRoom = uNew;
	}
	CLIENTENTRY *pEntry = &this->pEntries[this->uEntries];
	pEntry->sPath = CopyString(sPath);
	if(!pEntry->sPath)
	{
		return false;
	}
	pEntry->uName = LastIndexOf(sPath, '\\') + 1;
	pEntry->uIndex = uIndex;
	pEntry->bHasSize = bHasSize;
	pEntry->Info = *pInfo;
	strcpy(pEntry->Info.sName, sPath + pEntry->uName);
	this->uEntries++;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The files of a directory are next to each other, so reading one is quick.
int RdpFilesIn::Compare(const CLIENTENTRY *pLeft, const CLIENTENTRY *pRight)
{
	const uint uShorter = (pLeft->uName < pRight->uName) ? pLeft->uName : pRight->uName;
	int iResult = strnicmp(pLeft->sPath, pRight->sPath, uShorter);
	if(!iResult)
	{
		iResult = (int)pLeft->uName - (int)pRight->uName;
	}
	return iResult ? iResult : strcmpi(pLeft->sPath + pLeft->uName, pRight->sPath + pRight->uName);
}

void RdpFilesIn::Sift(uint uAt, uint uCount)
{
	for(;;)
	{
		uint uLargest = uAt;
		for(uint uChild = 2 * uAt + 1; uChild <= 2 * uAt + 2 && uChild < uCount; uChild++)
		{
			uLargest = (Compare(&this->pEntries[uChild], &this->pEntries[uLargest]) > 0) ? uChild : uLargest;
		}
		if(uLargest == uAt)
		{
			return;
		}
		const CLIENTENTRY Swap = this->pEntries[uAt];
		this->pEntries[uAt] = this->pEntries[uLargest];
		this->pEntries[uLargest] = Swap;
		uAt = uLargest;
	}
}

//A heap sort, and then what is there twice becomes one: the one that the client has in its list.
void RdpFilesIn::Sort(void)
{
	for(uint uAt = this->uEntries / 2; uAt-- > 0; )
	{
		this->Sift(uAt, this->uEntries);
	}
	for(uint uLast = this->uEntries; uLast-- > 1; )
	{
		const CLIENTENTRY Swap = this->pEntries[0];
		this->pEntries[0] = this->pEntries[uLast];
		this->pEntries[uLast] = Swap;
		this->Sift(0, uLast);
	}
	uint uKept = 0;
	for(uint uEntry = 1; uEntry < this->uEntries; uEntry++)
	{
		CLIENTENTRY *pKept = &this->pEntries[uKept];
		CLIENTENTRY *pEntry = &this->pEntries[uEntry];
		if(Compare(pKept, pEntry) != 0)
		{
			this->pEntries[++uKept] = *pEntry;
			continue;
		}
		CLIENTENTRY *pDrop = (pKept->uIndex == NOT_LISTED) ? pKept : pEntry;
		free(pDrop->sPath);
		*pKept = (pDrop == pKept) ? *pEntry : *pKept;
	}
	this->uEntries = uKept + 1;
}

RdpFilesIn::CLIENTENTRY *RdpFilesIn::Find(const char *sPath) const
{
	CLIENTENTRY Wanted;
	Wanted.sPath = (char *)sPath;
	Wanted.uName = LastIndexOf(sPath, '\\') + 1;
	uint uFirst = 0;
	uint uEnd = this->uEntries;
	while(uFirst < uEnd)
	{
		const uint uMiddle = (uFirst + uEnd) / 2;
		const int iCompare = Compare(&this->pEntries[uMiddle], &Wanted);
		if(!iCompare)
		{
			return &this->pEntries[uMiddle];
		}
		if(iCompare < 0)
		{
			uFirst = uMiddle + 1;
		}
		else{
			uEnd = uMiddle;
		}
	}
	return NULL;
}

//Those that are in no directory: what was selected at the client. What is in the directories comes with them.
bool RdpFilesIn::ToClipboard(uint *pChange)
{
	uint uCount = 0;
	while(uCount < this->uEntries && this->pEntries[uCount].uName == 1) //They are the first ones, their directory has the shortest path.
	{
		uCount++;
	}
	const uint uPath = 2 + 1 + FILE_MAX_NAME;
	const char **sPaths = (const char **)malloc(uCount * (sizeof(char *) + uPath));
	if(!sPaths)
	{
		return false;
	}
	char *sText = (char *)(sPaths + uCount);
	for(uint uEntry = 0; uEntry < uCount; uEntry++)
	{
		sPaths[uEntry] = sText + uEntry * uPath;
		snprintf(sText + uEntry * uPath, uPath, "%c:%s", this->Server.Letter(), this->pEntries[uEntry].sPath);
	}
	const bool bResult = Clipboard::SetFiles(sPaths, uCount, false, pChange);
	free(sPaths);
	return bResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

RdpFilesIn::JOB *RdpFilesIn::NewJob(void)
{
	for(uint uJob = 0; uJob < FILEIN_JOBS; uJob++)
	{
		JOB *pJob = &this->pJobs[uJob];
		if(!pJob->bUsed)
		{
			memset(pJob, 0, sizeof(*pJob));
			pJob->uGeneration = ++this->uGeneration & (0xFFFFFFFFu >> (SLOT_BITS + JOB_BITS + PART_BITS));
			pJob->uSince = GetTickCount();
			return pJob;
		}
	}
	return NULL;
}

void RdpFilesIn::Update(byte *pBuffer)
{
	const uint uNow = GetTickCount();
	for(uint uJob = 0; this->uJobs && uJob < FILEIN_JOBS; uJob++)
	{
		JOB *pJob = &this->pJobs[uJob];
		if(pJob->bUsed && uNow - pJob->uSince > CLIENT_TIME)
		{
			this->Fail(pJob, SFSERROR_DISK_ERROR); //An answer that comes later has an old number.
		}
	}
	JOB *pJob;
	while((pJob = this->NewJob()) != NULL && this->Server.Next(&pJob->Request, pBuffer, 0))
	{
		pJob->bUsed = true;
		this->uJobs++;
		this->Start(pJob);
	}
}

void RdpFilesIn::Fail(JOB *pJob, uint uError)
{
	this->Server.Fail(pJob->Request.uId, uError);
	pJob->bAnswered = true;
	pJob->uWaiting = 0;
	this->Finish(pJob);
}

void RdpFilesIn::Start(JOB *pJob)
{
	const DRIVEREQUEST *pRequest = &pJob->Request;
	CLIENTENTRY *pEntry = NULL;
	switch(pRequest->uType)
	{
		case DRIVE_OPEN:
		case DRIVE_GETINFO:
			pEntry = this->Find(pRequest->sPath);
			if(!pEntry)
			{
				this->Fail(pJob, SFSERROR_NOT_FOUND);
				return;
			}
			if(pRequest->uType == DRIVE_OPEN && (pEntry->Info.uAttributes & FILEATTRIB_DIRECTORY))
			{
				this->Fail(pJob, SFSERROR_IS_DIRECTORY);
				return;
			}
			break;
		case DRIVE_READDIRECTORY:
			this->ListDirectory(pJob);
			return;
		case DRIVE_READ:
		case DRIVE_GETSIZE:
			pEntry = (pRequest->uFile && pRequest->uFile <= this->uEntries) ? &this->pEntries[pRequest->uFile - 1] : NULL;
			if(!pEntry)
			{
				this->Fail(pJob, SFSERROR_INVALID_PARAMETER);
				return;
			}
			break;
		case DRIVE_CLOSE:
		case DRIVE_SYNC:
		case DRIVE_GETFREE:
			this->Server.Answer(pRequest->uId);
			pJob->bAnswered = true;
			this->Finish(pJob);
			return;
		default:
			this->Fail(pJob, SFSERROR_READ_ONLY);
			return;
	}

	pJob->uEntry = (uint)(pEntry - this->pEntries);
	if(pRequest->uType != DRIVE_READ)
	{
		if(pEntry->bHasSize)
		{
			this->AnswerInfo(pJob);
		}
		else if(!this->Ask(pJob, 0, GIVE_SIZE, 0, 8))
		{
			this->Fail(pJob, SFSERROR_NO_MEMORY);
		}
		return;
	}
	pJob->pData = (byte *)malloc(pRequest->uBytes);
	pJob->bFailed = !pJob->pData;
	for(uint uAt = 0, uPart = 0; uAt < pRequest->uBytes && !pJob->bFailed; uAt += PART_BYTES, uPart++)
	{
		const uint uBytes = (pRequest->uBytes - uAt < PART_BYTES) ? pRequest->uBytes - uAt : PART_BYTES;
		pJob->bFailed = !this->Ask(pJob, uPart, GIVE_PART, pRequest->uPosition + uAt, uBytes);
	}
	if(!pJob->uWaiting)
	{
		this->Finish(pJob);
	}
}

void RdpFilesIn::ListDirectory(JOB *pJob)
{
	const DRIVEREQUEST *pRequest = &pJob->Request;
	char sFirst[APPLICATION_MAX_PATH + 1];
	const uint uLength = snprintf(sFirst, sizeof(sFirst), "%s%s", pRequest->sPath, pRequest->sPath[1] ? "\\" : "");
	CLIENTENTRY *pDirectory = pRequest->sPath[1] ? this->Find(pRequest->sPath) : NULL;
	if(pRequest->sPath[1] && (!pDirectory || !(pDirectory->Info.uAttributes & FILEATTRIB_DIRECTORY)))
	{
		this->Fail(pJob, pDirectory ? SFSERROR_NOT_DIRECTORY : SFSERROR_NOT_FOUND);
		return;
	}
	const uint uRoomBytes = pRequest->uBytes;
	pJob->pData = (byte *)malloc(uRoomBytes);
	if(!pJob->pData)
	{
		this->Fail(pJob, SFSERROR_NO_MEMORY);
		return;
	}

	//The place of the first one, with a name before all names.
	CLIENTENTRY Wanted;
	Wanted.sPath = sFirst;
	Wanted.uName = uLength;
	uint uFirst = 0;
	uint uEnd = this->uEntries;
	while(uFirst < uEnd)
	{
		const uint uMiddle = (uFirst + uEnd) / 2;
		if(Compare(&this->pEntries[uMiddle], &Wanted) < 0)
		{
			uFirst = uMiddle + 1;
		}
		else{
			uEnd = uMiddle;
		}
	}
	SYSFILEINFO *pInfos = (SYSFILEINFO *)pJob->pData;
	uint uCount = 0;
	uint uPosition = (pRequest->uPosition < this->uEntries) ? (uint)pRequest->uPosition : this->uEntries;
	for(uint uEntry = uFirst + uPosition; uEntry < this->uEntries && (uCount + 1) * sizeof(SYSFILEINFO) <= uRoomBytes; uEntry++)
	{
		const CLIENTENTRY *pEntry = &this->pEntries[uEntry];
		if(pEntry->uName != uLength || strnicmp(pEntry->sPath, sFirst, uLength) != 0)
		{
			break;
		}
		pInfos[uCount++] = pEntry->Info;
		uPosition++;
	}
	this->Server.Answer(pRequest->uId, 0, uPosition, pJob->pData, uCount * sizeof(SYSFILEINFO));
	pJob->bAnswered = true;
	this->Finish(pJob);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool RdpFilesIn::Ask(JOB *pJob, uint uPart, uint uFlags, ui64 uPosition, uint uBytes)
{
	byte Message[40];
	RdpWriter Writer(Message, sizeof(Message));
	Writer.Word(CLIP_GIVE_FILE);
	Writer.Word(0);
	Writer.Dword((this->uLock != NO_LOCK) ? 28 : 24);
	Writer.Dword((((((pJob->uGeneration << PART_BITS) | uPart) << JOB_BITS) | (uint)(pJob - this->pJobs)) << SLOT_BITS) | this->uSlot);
	Writer.Dword(this->pEntries[pJob->uEntry].uIndex);
	Writer.Dword(uFlags);
	Writer.Dword((uint)uPosition);
	Writer.Dword((uint)(uPosition >> 32));
	Writer.Dword(uBytes);
	if(this->uLock != NO_LOCK)
	{
		Writer.Dword(this->uLock);
	}
	if(!this->pChannel->Add(&Writer))
	{
		return false;
	}
	pJob->uWaiting++;
	pJob->uSince = GetTickCount();
	return true;
}

void RdpFilesIn::Complete(uint uNumber, bool bGood, RdpReader *pIn)
{
	uNumber >>= SLOT_BITS;
	JOB *pJob = &this->pJobs[uNumber & (FILEIN_JOBS - 1)];
	const uint uPart = (uNumber >> JOB_BITS) & ((1 << PART_BITS) - 1);
	if(!pJob->bUsed || !pJob->uWaiting || pJob->uGeneration != uNumber >> (JOB_BITS + PART_BITS))
	{
		return;
	}
	pJob->uWaiting--;
	pJob->uSince = GetTickCount();
	const uint uBytes = pIn->Left();
	const DRIVEREQUEST *pRequest = &pJob->Request;
	if(pRequest->uType != DRIVE_READ)
	{
		CLIENTENTRY *pEntry = &this->pEntries[pJob->uEntry];
		pEntry->Info.uSize = pIn->Long();
		pEntry->bHasSize = bGood && !pIn->Failed();
		if(pEntry->bHasSize)
		{
			this->AnswerInfo(pJob);
		}
		else{
			this->Fail(pJob, SFSERROR_DISK_ERROR);
		}
		return;
	}
	const uint uAt = uPart * PART_BYTES;
	const uint uLeft = (uAt < pRequest->uBytes) ? pRequest->uBytes - uAt : 0;
	if(!bGood || uBytes > ((uLeft < PART_BYTES) ? uLeft : PART_BYTES))
	{
		pJob->bFailed = true;
	}
	else if(uBytes)
	{
		memcpy(pJob->pData + uAt, pIn->Bytes(uBytes), uBytes);
		pJob->uPartBytes[uPart] = uBytes;
	}
	if(!pJob->uWaiting)
	{
		this->Finish(pJob);
	}
}

//For everything but reading and listing.
void RdpFilesIn::AnswerInfo(JOB *pJob)
{
	const CLIENTENTRY *pEntry = &this->pEntries[pJob->uEntry];
	if(pJob->Request.uType == DRIVE_GETINFO)
	{
		this->Server.Answer(pJob->Request.uId, 0, 0, &pEntry->Info, sizeof(SYSFILEINFO));
	}
	else{
		this->Server.Answer(pJob->Request.uId, pJob->uEntry + 1, pEntry->Info.uSize);
	}
	pJob->bAnswered = true;
	this->Finish(pJob);
}

//Of reading, if it was not answered.
void RdpFilesIn::Finish(JOB *pJob)
{
	if(!pJob->bAnswered && pJob->bFailed)
	{
		this->Server.Fail(pJob->Request.uId, pJob->pData ? SFSERROR_DISK_ERROR : SFSERROR_NO_MEMORY);
	}
	else if(!pJob->bAnswered)
	{
		uint uBytes = 0;
		for(uint uPart = 0; uPart < (1 << PART_BITS); uPart++)
		{
			uBytes += pJob->uPartBytes[uPart];
			if(pJob->uPartBytes[uPart] < PART_BYTES)
			{
				break;
			}
		}
		this->Server.Answer(pJob->Request.uId, 0, 0, pJob->pData, uBytes);
	}
	free(pJob->pData);
	pJob->pData = NULL;
	pJob->bUsed = false;
	this->uJobs--;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
