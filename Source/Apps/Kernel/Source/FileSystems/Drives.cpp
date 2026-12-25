////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _KERNEL_DRIVES_CPP_
#define _KERNEL_DRIVES_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Drives.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/String.H"

#include "Drives.h"
#include "FileLocks.h"
#include "FileManager.h"
#include "SimpleFileSystem.h"

#include "../Core/Loader.H"
#include "../Core/MemoryManager.h"
#include "../Drivers/CDDrive.h"
#include "../Drivers/SerialPort.h"
#include "../Drivers/Timer.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_DRIVES			32
#define FIRST_LETTER		'M'			//When the drive can not have the letter that it wants. Hard disks get theirs from the other end.
#define ANSWER_TIME			60000		//Milliseconds. A disk can have to start turning first, but nobody waits for ever.
#define READ_AHEAD			(64 * 1024)	//For applications that read a file in small pieces: each question takes time. DRIVE_MAX_DATA when one goes on.
#define DIGIT_BIT			26			//In gLetters, after 'A' to 'Z'.

//What somebody waits for.
typedef struct _tag_Request {
	DRIVEREQUEST Data;
	DRIVEANSWER Answer;
	byte *pData;				//For DRIVE_WRITE what is written, for others room for the answer.
	uint uRoom;
	volatile uint uState;		//REQUEST_*
	bool bForget;				//Nobody waits. It is freed when the process of the drive takes it.
	WAITQUEUE Answered;
	struct _tag_Request *pNext;
} REQUEST;

#define REQUEST_NEW			0
#define REQUEST_TAKEN		1
#define REQUEST_DONE		2

typedef struct _tag_Drive {
	uint uId;					//0 if this one is not used.
	uint uProcess;
	SYSDISKINFO Info;
	bool bHidden;
	REQUEST *pFirst;			//In the order in which they came.
	WAITQUEUE Arrived;
} DRIVE;

typedef struct _tag_Open_File {
	uint uDrive;				//0 if this one is not used.
	uint uProcess;
	uint uFile;					//What the process of the drive calls it. 0 until it is open.
	uint uMode;
	uint uGeneration;			//Another one each time, so that an old handle is not one of another file.
	char *sPath;
	ui64 uPosition;
	ui64 uSize;					//As far as it is known here. Others can change that of a shared file.
	byte *pAhead;				//Or NULL.
	ui64 uAheadAt;
	uint uAheadBytes;
	ui64 uNextAt;				//Where the last reading ended.
	FILELOCK Locks[FILE_MAX_LOCKS];
} OPENFILE;

MUTEX gDrivesLock;

static DRIVE gDrives[MAX_DRIVES];
static volatile ui64 gLetters;		//A bit for each one that has a drive.
static uint gNextDrive = 1;
static uint gNextRequest;
static OPENFILE *gFiles;
static uint gFileCount;
static uint gGeneration;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Remembers the error for the thread. True if there is none.
static bool Result(uint uError)
{
	Scheduler::Current()->uFileError = uError;
	return uError == SFSERROR_NONE;
}

static ui64 LetterBit(char cLetter)
{
	const char cUpper = ToUpper(cLetter);
	return (cUpper >= 'A' && cUpper <= 'Z') ? 1ull << (cUpper - 'A') : (cUpper >= '0' && cUpper <= '9') ? 1ull << (DIGIT_BIT + cUpper - '0') : 0;
}

bool Drives::HasLetter(char cLetter)
{
	return (__atomic_load_n(&gLetters, __ATOMIC_ACQUIRE) & LetterBit(cLetter)) != 0;
}

bool Drives::Has(const char *sPath)
{
	return HasLetter(sPath[0]) && sPath[1] == ':';
}

//The next ones are called with gDrivesLock.

static DRIVE *FindDrive(uint uId)
{
	for(uint uDrive = 0; uDrive < MAX_DRIVES && uId; uDrive++)
	{
		if(gDrives[uDrive].uId == uId)
		{
			return &gDrives[uDrive];
		}
	}
	return NULL;
}

//Only for the process that has it.
static DRIVE *FindOwn(uint uId)
{
	DRIVE *pDrive = FindDrive(uId);
	return (pDrive && pDrive->uProcess == CurrentProcessId()) ? pDrive : NULL;
}

static DRIVE *FindByLetter(char cLetter)
{
	for(uint uDrive = 0; uDrive < MAX_DRIVES; uDrive++)
	{
		if(gDrives[uDrive].uId && gDrives[uDrive].Info.cLetter == ToUpper(cLetter))
		{
			return &gDrives[uDrive];
		}
	}
	return NULL;
}

static void Unlink(DRIVE *pDrive, REQUEST *pRequest)
{
	for(REQUEST **ppLink = &pDrive->pFirst; *ppLink; ppLink = &(*ppLink)->pNext)
	{
		if(*ppLink == pRequest)
		{
			*ppLink = pRequest->pNext;
			return;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void FreeRequest(REQUEST *pRequest)
{
	if(pRequest)
	{
		if(pRequest->pData)
		{
			free(pRequest->pData);
		}
		free(pRequest);
	}
}

//With room for data, if there is any. NULL without memory.
static REQUEST *NewRequest(uint uType, uint uRoom)
{
	REQUEST *pRequest = (REQUEST *)calloc(1, sizeof(REQUEST));
	if(pRequest && uRoom)
	{
		pRequest->pData = (byte *)malloc(uRoom);
		pRequest->uRoom = uRoom;
	}
	if(!pRequest || (uRoom && !pRequest->pData))
	{
		FreeRequest(pRequest);
		(void)Result(SFSERROR_NO_MEMORY);
		return NULL;
	}
	pRequest->Data.uType = uType;
	return pRequest;
}

//With gDrivesLock. False if the drive is gone.
static bool Append(uint uDrive, REQUEST *pRequest)
{
	DRIVE *pDrive = FindDrive(uDrive);
	if(!pDrive)
	{
		return false;
	}
	gNextRequest += (gNextRequest == 0xFFFFFFFFu) ? 2 : 1;
	pRequest->Data.uId = gNextRequest;
	REQUEST **ppLink = &pDrive->pFirst;
	while(*ppLink)
	{
		ppLink = &(*ppLink)->pNext;
	}
	*ppLink = pRequest;
	Scheduler::WakeAll(&pDrive->Arrived);
	return true;
}

//Waits for the answer. Returns the SFSERROR in it, or the reason that there is none.
static uint Ask(uint uDrive, REQUEST *pRequest)
{
	{
		MutexGuard Guard(&gDrivesLock);
		if(!Append(uDrive, pRequest))
		{
			return SFSERROR_NO_DISK;
		}
	}
	const uint uStart = GetTickCount();
	uint uWake = WAKE_EVENT;
	while(uWake == WAKE_EVENT)
	{
		const uint uSeen = pRequest->Answered.uGeneration;
		if(AtomicLoad(&pRequest->uState) == REQUEST_DONE)
		{
			break;
		}
		const uint uWaited = GetTickCount() - uStart;
		uWake = Scheduler::Wait(&pRequest->Answered, uSeen, (uWaited < ANSWER_TIME) ? ANSWER_TIME - uWaited : 0, true);
	}
	//Also after an answer: whoever gave it has the lock until it is done with the request.
	MutexGuard Guard(&gDrivesLock);
	if(pRequest->uState == REQUEST_DONE)
	{
		return pRequest->Answer.uError;
	}
	DRIVE *pDrive = FindDrive(uDrive);
	if(pDrive)
	{
		Unlink(pDrive, pRequest);
	}
	return (uWake == WAKE_KILLED) ? SFSERROR_CANCELED : SFSERROR_DISK_ERROR;
}

//Tells the drive to close a file, without waiting. With gDrivesLock.
static void ForgetFile(uint uDrive, uint uFile)
{
	REQUEST *pRequest = NewRequest(DRIVE_CLOSE, 0);
	if(pRequest)
	{
		pRequest->Data.uFile = uFile;
		pRequest->bForget = true;
		if(!Append(uDrive, pRequest))
		{
			FreeRequest(pRequest);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Makes a path without the letter that has one "\" before each name, and none at the end. Returns an SFSERROR.
static uint CleanPath(const char *sPath, char *sOut)
{
	uint uOut = 0;
	if(!sPath[0] || sPath[1] != ':')
	{
		return SFSERROR_INVALID_NAME;
	}
	for(sPath += 2; ; )
	{
		while(*sPath == '\\' || *sPath == '/')
		{
			sPath++;
		}
		if(!*sPath)
		{
			break;
		}
		const uint uName = uOut + 1;
		uint uLength = 0;
		for(; *sPath && *sPath != '\\' && *sPath != '/'; sPath++, uLength++)
		{
			if(uLength >= FILE_MAX_NAME - 1 || uName + uLength >= APPLICATION_MAX_PATH - 1 || *sPath == ':' || (byte)*sPath < ' ')
			{
				return SFSERROR_INVALID_NAME;
			}
			sOut[uName + uLength] = *sPath;
		}
		sOut[uOut] = '\\';
		uOut = uName + uLength;
		sOut[uOut] = '\0';
		if(strcmp(sOut + uName, ".") == 0 || strcmp(sOut + uName, "..") == 0)
		{
			return SFSERROR_INVALID_NAME;
		}
	}
	if(!uOut)
	{
		strcpy(sOut, "\\");
	}
	return SFSERROR_NONE;
}

static bool IsRoot(const char *sPath)
{
	return sPath[1] == '\0';
}

//With gDrivesLock. Does a process here have the file open, in a way that does not allow this mode? As SimpleFileSystem::IsOpen().
static bool IsOpen(uint uDrive, const char *sPath, uint uMode)
{
	for(uint uFile = 0; uFile < gFileCount; uFile++)
	{
		const OPENFILE *pFile = &gFiles[uFile];
		if(pFile->uDrive == uDrive && !((uMode & FILE_SHARED) && (pFile->uMode & FILE_SHARED)) && ((uMode & FILE_WRITE) || (pFile->uMode & FILE_WRITE))
			&& strcmpi(pFile->sPath, sPath) == 0)
		{
			return true;
		}
	}
	return false;
}

//A request about a path. The path of a process can change meanwhile, so everything is decided with the copy. With bChange, the drive must not be read-only,
//	and the path must not be the root directory or an open file. NULL if it can not be done.
static REQUEST *PathRequest(uint uType, const char *sPath, uint uRoom, bool bChange, uint *pDrive)
{
	REQUEST *pRequest = NewRequest(uType, uRoom);
	if(!pRequest)
	{
		return NULL;
	}
	const char cLetter = sPath[0];
	uint uError = CleanPath(sPath, pRequest->Data.sPath);
	{
		MutexGuard Guard(&gDrivesLock);
		const DRIVE *pDriveNow = FindByLetter(cLetter);
		*pDrive = pDriveNow ? pDriveNow->uId : 0;
		uError = !pDriveNow ? (uint)SFSERROR_NO_DISK : uError;
		if(!uError && bChange)
		{
			uError = pDriveNow->Info.bReadOnly ? SFSERROR_READ_ONLY
				: (IsRoot(pRequest->Data.sPath) || IsOpen(*pDrive, pRequest->Data.sPath, FILE_WRITE)) ? SFSERROR_IN_USE : SFSERROR_NONE;
		}
	}
	if(!Result(uError))
	{
		FreeRequest(pRequest);
		return NULL;
	}
	return pRequest;
}

//Asks, and frees the request.
static bool Finish(uint uDrive, REQUEST *pRequest)
{
	const uint uError = Ask(uDrive, pRequest);
	FreeRequest(pRequest);
	return Result(uError);
}

static bool ChangePath(uint uType, const char *sPath)
{
	uint uDrive;
	REQUEST *pRequest = PathRequest(uType, sPath, 0, true, &uDrive);
	return pRequest && Finish(uDrive, pRequest);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint Drives::List(SYSDISKINFO *pOut, uint uMaxCount)
{
	MutexGuard Guard(&gDrivesLock);
	uint uCount = 0;
	for(uint uDrive = 0; uDrive < MAX_DRIVES && uCount < uMaxCount; uDrive++)
	{
		if(gDrives[uDrive].uId && !gDrives[uDrive].bHidden)
		{
			pOut[uCount++] = gDrives[uDrive].Info;
		}
	}
	return uCount;
}

//With gStorageLock and gDrivesLock.
static bool IsFreeLetter(char cLetter)
{
	const char sPath[] = { cLetter, ':', '\0' };
	return !Drives::HasLetter(cLetter) && !SFS->GetDisk(sPath) && cLetter != CD_DISK_LETTER && cLetter != BOOT_DISK_LETTER;
}

//The one that it wants, or else the first free one from FIRST_LETTER on, and from 'E' after 'Z'. 0 if there is none.
static char PickLetter(char cWanted, bool bHidden)
{
	if(bHidden)
	{
		for(char cDigit = '0'; cDigit <= '9'; cDigit++)
		{
			if(!Drives::HasLetter(cDigit))
			{
				return cDigit;
			}
		}
		return 0;
	}
	cWanted = ToUpper(cWanted);
	if(cWanted >= 'A' && cWanted <= 'Z' && IsFreeLetter(cWanted))
	{
		return cWanted;
	}
	for(uint uTry = 0; uTry < 'Z' - 'E' + 1; uTry++)
	{
		const char cLetter = 'E' + (FIRST_LETTER - 'E' + uTry) % ('Z' - 'E' + 1);
		if(IsFreeLetter(cLetter))
		{
			return cLetter;
		}
	}
	return 0;
}

uint Drives::Create(SYSDISKINFO *pInOut, bool bHidden)
{
	SYSDISKINFO Info = *pInOut; //The process can change it meanwhile.
	MutexGuard Guard(&gDrivesLock);
	uint uDrive = 0;
	while(uDrive < MAX_DRIVES && gDrives[uDrive].uId)
	{
		uDrive++;
	}
	Info.cLetter = PickLetter(Info.cLetter, bHidden);
	if(uDrive == MAX_DRIVES || !Info.cLetter)
	{
		return 0;
	}
	Info.uType = DISKTYPE_SERVED;
	Info.bReadOnly = *(const byte *)&Info.bReadOnly != 0;
	Info.uReserved = 0;
	Info.sName[DISK_NAME_SIZE - 1] = '\0';

	DRIVE *pDrive = &gDrives[uDrive];
	pDrive->uProcess = CurrentProcessId();
	pDrive->Info = Info;
	pDrive->bHidden = bHidden;
	pDrive->pFirst = NULL;
	pDrive->uId = gNextDrive;
	gNextDrive += (gNextDrive == 0xFFFFFFFFu) ? 2 : 1;
	(void)__atomic_fetch_or(&gLetters, LetterBit(Info.cLetter), __ATOMIC_SEQ_CST);
	pInOut->cLetter = Info.cLetter;
	Serial->Log("Drive %c: is \"%s\" of process %u", Info.cLetter, Info.sName, pDrive->uProcess);
	return pDrive->uId;
}

//With gDrivesLock.
static void RemoveDrive(DRIVE *pDrive)
{
	(void)__atomic_fetch_and(&gLetters, ~LetterBit(pDrive->Info.cLetter), __ATOMIC_SEQ_CST);
	pDrive->uId = 0;
	while(pDrive->pFirst)
	{
		REQUEST *pRequest = pDrive->pFirst;
		pDrive->pFirst = pRequest->pNext;
		if(pRequest->bForget)
		{
			FreeRequest(pRequest);
			continue;
		}
		pRequest->Answer.uError = SFSERROR_NO_DISK;
		AtomicStore(&pRequest->uState, REQUEST_DONE);
		Scheduler::WakeAll(&pRequest->Answered);
	}
	Scheduler::WakeAll(&pDrive->Arrived);
	Serial->Log("Drive %c: is gone", pDrive->Info.cLetter);
}

bool Drives::Remove(uint uId)
{
	MutexGuard Guard(&gDrivesLock);
	DRIVE *pDrive = FindOwn(uId);
	if(pDrive)
	{
		RemoveDrive(pDrive);
	}
	return pDrive != NULL;
}

bool Drives::SetSpace(uint uId, ui64 uCapacity, ui64 uFree)
{
	MutexGuard Guard(&gDrivesLock);
	DRIVE *pDrive = FindOwn(uId);
	if(pDrive)
	{
		pDrive->Info.uCapacity = uCapacity;
		pDrive->Info.uFree = uFree;
	}
	return pDrive != NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Drives::Next(uint uId, DRIVEREQUEST *pOut, void *pData, uint uTimeout)
{
	const uint uStart = GetTickCount();
	for(;;)
	{
		WAITQUEUE *pQueue;
		uint uSeen;
		{
			MutexGuard Guard(&gDrivesLock);
			DRIVE *pDrive = FindOwn(uId);
			if(!pDrive)
			{
				return false;
			}
			pQueue = &pDrive->Arrived;
			uSeen = pQueue->uGeneration;
			REQUEST *pRequest = pDrive->pFirst;
			while(pRequest && pRequest->uState != REQUEST_NEW)
			{
				pRequest = pRequest->pNext;
			}
			if(pRequest)
			{
				*pOut = pRequest->Data;
				if(pRequest->Data.uType == DRIVE_WRITE)
				{
					memcpy(pData, pRequest->pData, pRequest->Data.uBytes);
				}
				AtomicStore(&pRequest->uState, REQUEST_TAKEN);
				if(pRequest->bForget)
				{
					Unlink(pDrive, pRequest);
					FreeRequest(pRequest);
				}
				return true;
			}
		}
		const uint uWaited = GetTickCount() - uStart;
		if(uWaited >= uTimeout
			|| Scheduler::Wait(pQueue, uSeen, (uTimeout == WAIT_FOREVER) ? WAIT_FOREVER : uTimeout - uWaited, true) != WAKE_EVENT)
		{
			return false;
		}
	}
}

//What the answer of the process may be. A wrong one becomes an error for whoever waits.
static uint CheckAnswer(const REQUEST *pRequest, const DRIVEANSWER *pAnswer, const void *pData)
{
	if(pAnswer->uError)
	{
		return (pAnswer->uError <= SFSERROR_NOT_ALLOWED) ? pAnswer->uError : (uint)SFSERROR_DISK_ERROR;
	}
	bool bGood = true;
	switch(pRequest->Data.uType)
	{
		case DRIVE_OPEN:
			bGood = pAnswer->uFile != 0;
			break;
		case DRIVE_READ:
		case DRIVE_READDIRECTORY:
			bGood = pAnswer->uBytes <= pRequest->uRoom && (pData || !pAnswer->uBytes);
			break;
		case DRIVE_GETINFO:
			bGood = pAnswer->uBytes == sizeof(SYSFILEINFO) && pData;
			break;
		case DRIVE_WRITE:
			bGood = pAnswer->uBytes <= pRequest->Data.uBytes;
			break;
	}
	return bGood ? SFSERROR_NONE : SFSERROR_DISK_ERROR;
}

bool Drives::Answer(uint uId, const DRIVEANSWER *pIn, const void *pData)
{
	MutexGuard Guard(&gDrivesLock);
	DRIVE *pDrive = FindOwn(uId);
	REQUEST *pRequest = pDrive ? pDrive->pFirst : NULL;
	while(pRequest && (pRequest->uState != REQUEST_TAKEN || pRequest->Data.uId != pIn->uId))
	{
		pRequest = pRequest->pNext;
	}
	if(!pRequest)
	{
		return false;
	}
	pRequest->Answer = *pIn;
	pRequest->Answer.uError = CheckAnswer(pRequest, pIn, pData);
	if(!pRequest->Answer.uError && pRequest->uRoom && pRequest->Data.uType != DRIVE_WRITE && pIn->uBytes)
	{
		memcpy(pRequest->pData, pData, pIn->uBytes);
	}
	Unlink(pDrive, pRequest);
	AtomicStore(&pRequest->uState, REQUEST_DONE);
	Scheduler::WakeAll(&pRequest->Answered);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
	Files. What a function needs of an open file is copied with the lock, because the table can move, and another thread can close the file while
		this one waits for an answer.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static OPENFILE *GetFile(uint uHandle)
{
	const uint uIndex = uHandle & 0xFFFF;
	OPENFILE *pFile = (uIndex < gFileCount) ? &gFiles[uIndex] : NULL;
	return (pFile && pFile->uDrive && pFile->uFile && ((pFile->uGeneration ^ (uHandle >> 16)) & 0x3FFF) == 0
		&& pFile->uProcess == CurrentProcessId()) ? pFile : NULL;
}

static void FreeFile(OPENFILE *pFile)
{
	if(pFile->pAhead)
	{
		free(pFile->pAhead);
	}
	if(pFile->sPath)
	{
		free(pFile->sPath);
	}
	memset(pFile, 0, sizeof(OPENFILE));
}

//Copies the file of a handle. False if it is not open with this mode.
static bool CopyFile(uint uHandle, uint uMode, OPENFILE *pOut)
{
	MutexGuard Guard(&gDrivesLock);
	const OPENFILE *pFile = GetFile(uHandle);
	if(!pFile || (pFile->uMode & uMode) != uMode)
	{
		return Result(SFSERROR_INVALID_PARAMETER);
	}
	*pOut = *pFile;
	return true;
}

//Finds a place for a new file, which is not open yet. Returns its handle, or 0 with *pError.
static uint NewFile(uint uDrive, const char *sPath, uint uMode, uint *pError)
{
	char *sCopy = (char *)malloc(strlen(sPath) + 1);
	MutexGuard Guard(&gDrivesLock);
	uint uIndex = 0;
	while(uIndex < gFileCount && gFiles[uIndex].uDrive)
	{
		uIndex++;
	}
	const bool bInUse = IsOpen(uDrive, sPath, uMode);
	if(!sCopy || bInUse || uIndex > 0xFFFF || (uIndex == gFileCount && !GrowFileTable((void **)&gFiles, &gFileCount, sizeof(OPENFILE))))
	{
		if(sCopy)
		{
			free(sCopy);
		}
		*pError = bInUse ? SFSERROR_IN_USE : SFSERROR_TOO_MANY_FILES;
		return 0;
	}
	strcpy(sCopy, sPath);
	OPENFILE *pFile = &gFiles[uIndex];
	pFile->uDrive = uDrive;
	pFile->uProcess = CurrentProcessId();
	pFile->uMode = uMode;
	pFile->sPath = sCopy;
	pFile->uGeneration = ++gGeneration;
	return DRIVE_HANDLE | ((pFile->uGeneration & 0x3FFF) << 16) | uIndex;
}

uint Drives::OpenFile(const char *sPath, uint uMode)
{
	if(!(uMode & (FILE_READ | FILE_WRITE)) || ((uMode & (FILE_CREATE | FILE_TRUNCATE | FILE_APPEND)) && !(uMode & FILE_WRITE)))
	{
		(void)Result(SFSERROR_INVALID_PARAMETER);
		return 0;
	}
	uint uDrive;
	uint uError;
	REQUEST *pRequest = PathRequest(DRIVE_OPEN, sPath, 0, false, &uDrive);
	if(!pRequest)
	{
		return 0;
	}
	bool bReadOnly;
	{
		MutexGuard Guard(&gDrivesLock);
		const DRIVE *pDrive = FindDrive(uDrive);
		bReadOnly = pDrive && pDrive->Info.bReadOnly;
	}
	const bool bIsRoot = IsRoot(pRequest->Data.sPath);
	if(bIsRoot || (bReadOnly && (uMode & FILE_WRITE)))
	{
		FreeRequest(pRequest);
		(void)Result(bIsRoot ? SFSERROR_IS_DIRECTORY : SFSERROR_READ_ONLY);
		return 0;
	}
	uint uHandle = NewFile(uDrive, pRequest->Data.sPath, uMode, &uError);
	if(uHandle)
	{
		pRequest->Data.uMode = uMode;
		uError = Ask(uDrive, pRequest);
		MutexGuard Guard(&gDrivesLock);
		OPENFILE *pFile = &gFiles[uHandle & 0xFFFF]; //Nobody else can have closed it.
		if(uError)
		{
			FreeFile(pFile);
			uHandle = 0;
		}
		else{
			pFile->uFile = pRequest->Answer.uFile;
			pFile->uSize = pRequest->Answer.uSize;
			pFile->uPosition = (uMode & FILE_APPEND) ? pFile->uSize : 0;
		}
	}
	FreeRequest(pRequest);
	(void)Result(uError);
	return uHandle;
}

//Keeps the last error, to be able to close a file after one. When Ctrl+C ends the wait, the drive still hears of it.
bool Drives::CloseFile(uint uHandle)
{
	uint uDrive;
	uint uFile;
	bool bLocks = false;
	{
		MutexGuard Guard(&gDrivesLock);
		OPENFILE *pFile = GetFile(uHandle);
		if(!pFile)
		{
			return Result(SFSERROR_INVALID_PARAMETER);
		}
		uDrive = pFile->uDrive;
		uFile = pFile->uFile;
		for(uint uLock = 0; uLock < FILE_MAX_LOCKS; uLock++)
		{
			bLocks = bLocks || pFile->Locks[uLock].uLength;
		}
		FreeFile(pFile);
	}
	if(bLocks)
	{
		Scheduler::WakeAll(&gUnlocked);
	}
	const uint uOldError = Scheduler::Current()->uFileError;
	REQUEST *pRequest = NewRequest(DRIVE_CLOSE, 0);
	bool bTold = false;
	if(pRequest)
	{
		pRequest->Data.uFile = uFile;
		(void)Ask(uDrive, pRequest);
		bTold = pRequest->uState != REQUEST_NEW;
		FreeRequest(pRequest);
	}
	if(!bTold)
	{
		MutexGuard Guard(&gDrivesLock);
		ForgetFile(uDrive, uFile);
	}
	(void)Result(uOldError);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Takes what was read before. Returns how many bytes that was, 0 if the drive has to be asked.
static uint TakeAhead(uint uHandle, byte *pOut, uint uBytes)
{
	MutexGuard Guard(&gDrivesLock);
	OPENFILE *pFile = GetFile(uHandle);
	if(!pFile || !pFile->pAhead || pFile->uPosition < pFile->uAheadAt || pFile->uPosition >= pFile->uAheadAt + pFile->uAheadBytes)
	{
		return 0;
	}
	const uint uOffset = (uint)(pFile->uPosition - pFile->uAheadAt);
	const uint uPart = (uBytes < pFile->uAheadBytes - uOffset) ? uBytes : pFile->uAheadBytes - uOffset;
	memcpy(pOut, pFile->pAhead + uOffset, uPart);
	pFile->uPosition += uPart;
	return uPart;
}

uint Drives::ReadFile(uint uHandle, void *pOut, uint uBytes)
{
	OPENFILE File;
	uint uDone = 0;
	if(!CopyFile(uHandle, FILE_READ, &File))
	{
		return FILE_ERROR;
	}
	const bool bShared = (File.uMode & FILE_SHARED) != 0;
	while(uDone < uBytes)
	{
		const uint uTaken = TakeAhead(uHandle, (byte *)pOut + uDone, uBytes - uDone);
		uDone += uTaken;
		if(uTaken)
		{
			continue;
		}
		if(!CopyFile(uHandle, FILE_READ, &File))
		{
			return FILE_ERROR;
		}
		//Nothing else changes a file that is not shared, so its end is known.
		const ui64 uLeft = bShared ? (ui64)uBytes : (File.uPosition < File.uSize) ? File.uSize - File.uPosition : 0;
		uint uPart = (uBytes - uDone < DRIVE_MAX_DATA) ? uBytes - uDone : DRIVE_MAX_DATA;
		const uint uAhead = (File.uPosition && File.uPosition == File.uNextAt) ? DRIVE_MAX_DATA : READ_AHEAD;
		const bool bAhead = !bShared && uPart < uAhead;
		uPart = bAhead ? uAhead : uPart;
		uPart = (!bShared && uPart > uLeft) ? (uint)uLeft : uPart;
		if(!uPart)
		{
			break;
		}
		REQUEST *pRequest = NewRequest(DRIVE_READ, uPart);
		if(!pRequest)
		{
			return FILE_ERROR;
		}
		pRequest->uRoom = uPart;
		pRequest->Data.uFile = File.uFile;
		pRequest->Data.uPosition = File.uPosition;
		pRequest->Data.uBytes = uPart;
		const uint uError = Ask(File.uDrive, pRequest);
		const uint uGot = uError ? 0 : pRequest->Answer.uBytes;
		if(!uError)
		{
			if(!bAhead)
			{
				memcpy((byte *)pOut + uDone, pRequest->pData, uGot);
				uDone += uGot;
			}
			MutexGuard Guard(&gDrivesLock);
			OPENFILE *pFile = GetFile(uHandle);
			if(pFile && bAhead)
			{
				byte *pOld = pFile->pAhead;
				pFile->pAhead = pRequest->pData;
				pFile->uAheadAt = File.uPosition;
				pFile->uAheadBytes = uGot;
				pRequest->pData = pOld;
			}
			else if(pFile)
			{
				pFile->uPosition = File.uPosition + uGot;
			}
			if(pFile)
			{
				pFile->uNextAt = File.uPosition + uGot;
				pFile->uSize = (uGot < uPart) ? File.uPosition + uGot : pFile->uSize;
			}
		}
		FreeRequest(pRequest);
		if(!Result(uError))
		{
			return FILE_ERROR;
		}
		if(uGot < uPart && !bAhead)
		{
			break; //The end of the file.
		}
	}
	(void)Result(SFSERROR_NONE);
	return uDone;
}

uint Drives::WriteFile(uint uHandle, const void *pIn, uint uBytes)
{
	OPENFILE File;
	uint uDone = 0;
	uint uError = SFSERROR_NONE;
	while(uDone < uBytes && !uError)
	{
		const uint uPart = (uBytes - uDone < DRIVE_MAX_DATA) ? uBytes - uDone : DRIVE_MAX_DATA;
		REQUEST *pRequest = CopyFile(uHandle, FILE_WRITE, &File) ? NewRequest(DRIVE_WRITE, uPart) : NULL;
		if(!pRequest)
		{
			return uDone;
		}
		memcpy(pRequest->pData, (const byte *)pIn + uDone, uPart);
		pRequest->Data.uFile = File.uFile;
		pRequest->Data.uPosition = File.uPosition;
		pRequest->Data.uBytes = uPart;
		uError = Ask(File.uDrive, pRequest);
		const uint uGot = uError ? 0 : pRequest->Answer.uBytes;
		FreeRequest(pRequest);
		uError = (!uError && uGot < uPart) ? (uint)SFSERROR_DISK_FULL : uError;
		uDone += uGot;

		MutexGuard Guard(&gDrivesLock);
		OPENFILE *pFile = GetFile(uHandle);
		if(pFile)
		{
			pFile->uAheadBytes = 0;
			pFile->uPosition = File.uPosition + uGot;
			pFile->uSize = (pFile->uPosition > pFile->uSize) ? pFile->uPosition : pFile->uSize;
		}
	}
	if(!uBytes && !CopyFile(uHandle, FILE_WRITE, &File))
	{
		return 0;
	}
	(void)Result(uError);
	return uDone;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Of a shared file, the drive knows it.
ui64 Drives::GetFileSize(uint uHandle)
{
	OPENFILE File;
	if(!CopyFile(uHandle, 0, &File))
	{
		return FILE_NO_SIZE;
	}
	ui64 uSize = File.uSize;
	if(File.uMode & FILE_SHARED)
	{
		REQUEST *pRequest = NewRequest(DRIVE_GETSIZE, 0);
		if(!pRequest)
		{
			return FILE_NO_SIZE;
		}
		pRequest->Data.uFile = File.uFile;
		const uint uError = Ask(File.uDrive, pRequest);
		uSize = uError ? FILE_NO_SIZE : pRequest->Answer.uSize;
		FreeRequest(pRequest);
		(void)Result(uError);
		return uSize;
	}
	(void)Result(SFSERROR_NONE);
	return uSize;
}

bool Drives::SeekFile(uint uHandle, ui64 uPosition)
{
	OPENFILE File;
	if(!CopyFile(uHandle, 0, &File))
	{
		return false;
	}
	if(uPosition > File.uSize)
	{
		const ui64 uSize = GetFileSize(uHandle);
		if(uSize == FILE_NO_SIZE || uPosition > uSize)
		{
			return (uSize == FILE_NO_SIZE) ? false : Result(SFSERROR_INVALID_PARAMETER);
		}
	}
	MutexGuard Guard(&gDrivesLock);
	OPENFILE *pFile = GetFile(uHandle);
	if(pFile)
	{
		pFile->uPosition = uPosition;
	}
	return Result(pFile ? SFSERROR_NONE : SFSERROR_INVALID_PARAMETER);
}

bool Drives::SetFileSize(uint uHandle, ui64 uSize)
{
	OPENFILE File;
	const ui64 uOldSize = GetFileSize(uHandle);
	if(uOldSize == FILE_NO_SIZE || !CopyFile(uHandle, FILE_WRITE, &File))
	{
		return false;
	}
	if(uSize > uOldSize)
	{
		return Result(SFSERROR_INVALID_PARAMETER);
	}
	REQUEST *pRequest = NewRequest(DRIVE_SETSIZE, 0);
	if(!pRequest)
	{
		return false;
	}
	pRequest->Data.uFile = File.uFile;
	pRequest->Data.uPosition = uSize;
	if(!Finish(File.uDrive, pRequest))
	{
		return false;
	}
	MutexGuard Guard(&gDrivesLock);
	OPENFILE *pFile = GetFile(uHandle);
	if(pFile)
	{
		pFile->uAheadBytes = 0;
		pFile->uSize = uSize;
		pFile->uPosition = (pFile->uPosition < uSize) ? pFile->uPosition : uSize;
	}
	return true;
}

bool Drives::SyncFile(uint uHandle)
{
	OPENFILE File;
	REQUEST *pRequest = CopyFile(uHandle, 0, &File) ? NewRequest(DRIVE_SYNC, 0) : NULL;
	if(!pRequest)
	{
		return false;
	}
	pRequest->Data.uFile = File.uFile;
	return Finish(File.uDrive, pRequest);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//One try of LockFile(). The drive does not hear of locks: they are only between the processes here.
static uint TryLock(uint uHandle, ui64 uStart, ui64 uLength, uint uMode)
{
	MutexGuard Guard(&gDrivesLock);
	OPENFILE *pFile = GetFile(uHandle);
	if(!pFile || uLength == 0 || uStart + uLength < uStart || uMode > FILE_LOCK_EXCLUSIVE)
	{
		return SFSERROR_INVALID_PARAMETER;
	}
	for(uint uFile = 0; uFile < gFileCount; uFile++)
	{
		const OPENFILE *pOther = &gFiles[uFile];
		if(pOther != pFile && pOther->uDrive == pFile->uDrive && strcmpi(pOther->sPath, pFile->sPath) == 0
			&& !LocksAllow(pOther->Locks, uStart, uLength, uMode))
		{
			return SFSERROR_LOCKED;
		}
	}
	return ChangeLocks(pFile->Locks, uStart, uLength, uMode);
}

bool Drives::LockFile(uint uHandle, ui64 uStart, ui64 uLength, uint uMode, uint uTimeout)
{
	const uint uBegin = GetTickCount();
	for(;;)
	{
		const uint uSeen = gUnlocked.uGeneration; //Before the try: a lock that goes after it still ends the wait.
		const uint uError = TryLock(uHandle, uStart, uLength, uMode);
		if(!uError)
		{
			Scheduler::WakeAll(&gUnlocked); //It can have given back one.
			return Result(SFSERROR_NONE);
		}
		const uint uWaited = GetTickCount() - uBegin;
		if(uError != SFSERROR_LOCKED || uWaited >= uTimeout
			|| Scheduler::Wait(&gUnlocked, uSeen, (uTimeout == WAIT_FOREVER) ? WAIT_FOREVER : uTimeout - uWaited, true) == WAKE_KILLED)
		{
			return Result(uError);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//What the process says about a file: a name that ends, and is one.
static void CheckInfo(SYSFILEINFO *pInfo)
{
	pInfo->sName[FILE_MAX_NAME - 1] = '\0';
	for(char *sChar = pInfo->sName; *sChar; sChar++)
	{
		*sChar = (*sChar == '\\' || *sChar == '/' || *sChar == ':' || (byte)*sChar < ' ') ? '_' : *sChar;
	}
	pInfo->uAttributes = (pInfo->uAttributes & (FILEATTRIB_DIRECTORY | FILEATTRIB_READONLY)) | FILEATTRIB_USED;
	pInfo->uSize = (pInfo->uAttributes & FILEATTRIB_DIRECTORY) ? 0 : pInfo->uSize;
}

bool Drives::GetFileInfo(const char *sPath, SYSFILEINFO *pOut)
{
	uint uDrive;
	REQUEST *pRequest = PathRequest(DRIVE_GETINFO, sPath, sizeof(SYSFILEINFO), false, &uDrive);
	if(!pRequest)
	{
		return false;
	}
	uint uError = SFSERROR_NONE;
	if(IsRoot(pRequest->Data.sPath))
	{
		memset(pRequest->pData, 0, sizeof(SYSFILEINFO));
		((SYSFILEINFO *)pRequest->pData)->uAttributes = FILEATTRIB_USED | FILEATTRIB_DIRECTORY;
	}
	else{
		uError = Ask(uDrive, pRequest);
	}
	if(!uError)
	{
		CheckInfo((SYSFILEINFO *)pRequest->pData);
		memcpy(pOut, pRequest->pData, sizeof(SYSFILEINFO));
	}
	FreeRequest(pRequest);
	return Result(uError);
}

bool Drives::DeleteFile(const char *sPath)
{
	return ChangePath(DRIVE_DELETE, sPath);
}

bool Drives::CreateDirectory(const char *sPath)
{
	return ChangePath(DRIVE_MAKEDIRECTORY, sPath);
}

bool Drives::DeleteDirectory(const char *sPath)
{
	return ChangePath(DRIVE_DELETEDIRECTORY, sPath);
}

uint Drives::ReadDirectory(const char *sPath, uint *uPosition, SYSFILEINFO *pOut, uint uMaxCount)
{
	uint uDrive;
	const uint uMost = DRIVE_MAX_DATA / sizeof(SYSFILEINFO);
	const uint uRoom = ((uMaxCount < uMost) ? uMaxCount : uMost) * sizeof(SYSFILEINFO);
	REQUEST *pRequest = PathRequest(DRIVE_READDIRECTORY, sPath, uRoom, false, &uDrive);
	if(!pRequest)
	{
		return FILE_ERROR;
	}
	pRequest->Data.uPosition = *uPosition;
	pRequest->Data.uBytes = uRoom;
	const uint uError = uRoom ? Ask(uDrive, pRequest) : (uint)SFSERROR_NONE;
	const uint uCount = uError ? FILE_ERROR : pRequest->Answer.uBytes / sizeof(SYSFILEINFO);
	if(!uError && uRoom)
	{
		SYSFILEINFO *pInfos = (SYSFILEINFO *)pRequest->pData;
		for(uint uInfo = 0; uInfo < uCount; uInfo++)
		{
			CheckInfo(&pInfos[uInfo]);
		}
		memcpy(pOut, pInfos, uCount * sizeof(SYSFILEINFO));
		*uPosition = (uint)pRequest->Answer.uSize;
	}
	FreeRequest(pRequest);
	(void)Result(uError);
	return uCount;
}

bool Drives::Rename(const char *sFrom, const char *sTo)
{
	if(!Has(sFrom))
	{
		return Result(SFSERROR_NOT_SAME_DISK);
	}
	uint uDrive;
	REQUEST *pRequest = PathRequest(DRIVE_RENAME, sFrom, 0, true, &uDrive);
	if(!pRequest)
	{
		return false;
	}
	const char cLetter = sTo[0];
	uint uError = cLetter ? CleanPath(sTo, pRequest->Data.sNewPath) : (uint)SFSERROR_INVALID_NAME;
	if(!uError)
	{
		MutexGuard Guard(&gDrivesLock);
		const DRIVE *pTo = FindByLetter(cLetter);
		uError = (!pTo || pTo->uId != uDrive) ? SFSERROR_NOT_SAME_DISK : IsRoot(pRequest->Data.sNewPath) ? SFSERROR_INVALID_NAME : SFSERROR_NONE;
	}
	if(!uError)
	{
		const char *sOld = pRequest->Data.sPath;
		const char *sNew = pRequest->Data.sNewPath;
		const uint uLength = strlen(sOld);
		uError = (strnicmp(sNew, sOld, uLength) == 0 && sNew[uLength] == '\\') ? SFSERROR_INTO_ITSELF : SFSERROR_NONE;
	}
	if(uError)
	{
		FreeRequest(pRequest);
		return Result(uError);
	}
	return Finish(uDrive, pRequest);
}

bool Drives::SetFileTime(const char *sPath, const SYSFILETIME *pModified)
{
	const SYSFILETIME Time = *pModified;
	if(Time.uMonth < 1 || Time.uMonth > 12 || Time.uDay < 1 || Time.uDay > 31 || Time.uHour > 23 || Time.uMinute > 59 || Time.uSecond > 59)
	{
		return Result(SFSERROR_INVALID_PARAMETER);
	}
	uint uDrive;
	REQUEST *pRequest = PathRequest(DRIVE_SETTIME, sPath, 0, true, &uDrive);
	if(!pRequest)
	{
		return false;
	}
	pRequest->Data.Time = Time;
	pRequest->Data.Time.uReserved = 0;
	return Finish(uDrive, pRequest);
}

bool Drives::GetFreeSpace(const char *sPath, ui64 *uBytes)
{
	uint uDrive;
	REQUEST *pRequest = PathRequest(DRIVE_GETFREE, sPath, 0, false, &uDrive);
	if(!pRequest)
	{
		return false;
	}
	const uint uError = Ask(uDrive, pRequest);
	const ui64 uFree = pRequest->Answer.uSize;
	FreeRequest(pRequest);
	if(!uError)
	{
		*uBytes = uFree;
	}
	return Result(uError);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Drives::CloseProcess(uint uProcess)
{
	bool bFiles = false;
	{
		MutexGuard Guard(&gDrivesLock);
		for(uint uDrive = 0; uDrive < MAX_DRIVES; uDrive++)
		{
			if(gDrives[uDrive].uId && gDrives[uDrive].uProcess == uProcess)
			{
				RemoveDrive(&gDrives[uDrive]);
			}
		}
		for(uint uFile = 0; uFile < gFileCount; uFile++)
		{
			OPENFILE *pFile = &gFiles[uFile];
			if(pFile->uDrive && pFile->uProcess == uProcess)
			{
				if(pFile->uFile)
				{
					ForgetFile(pFile->uDrive, pFile->uFile);
				}
				FreeFile(pFile);
				bFiles = true;
			}
		}
	}
	if(bFiles)
	{
		Scheduler::WakeAll(&gUnlocked);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
