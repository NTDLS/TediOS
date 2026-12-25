////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_FILEOPERATIONS_CPP_
#define _API_FILEOPERATIONS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Copying, moving and deleting files and whole directories, see FileSystem.h. The kernel only knows single files and empty
        directories, so this runs in the application.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../STDLib.H"
#include "../../String.H"
#include "File.h"
#include "FileSystem.h"
#include "Heap.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define COPY_BUFFER_SIZE	(256 * 1024)	//DRIVE_MAX_DATA. A drive of another system moves its parts at the same time.
#define FIRST_ITEMS			16		//Space for the items of a directory, it doubles when there are more.

//Everything that a job needs while it goes through the directories. On the heap: it is large for the stack of a thread.
typedef struct _tag_Job {
	FILEOPERATION *pOperation;		//Of the application, or Own.
	FILEOPERATION Own;
	byte *pBuffer;					//Only for copying.
	char sFrom[APPLICATION_MAX_PATH];	//Where it is now. Going into a directory adds a name at the end, and leaving it takes it away.
	char sTo[APPLICATION_MAX_PATH];
} JOB;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void FreeJob(JOB *pJob)
{
	if(pJob)
	{
		free(pJob->pBuffer);
		free(pJob);
	}
}

//Remembers what went wrong, before cleaning up changes the last error of the kernel. Always returns false.
static bool Fail(FILEOPERATION *pOperation, const char *sFailed, const char *sPath, uint uError)
{
	pOperation->uError = uError;
	pOperation->sFailed = sFailed;
	strncpy(pOperation->sPath, sPath, sizeof(pOperation->sPath) - 1);
	pOperation->sPath[sizeof(pOperation->sPath) - 1] = '\0';
	return false;
}

//sTo is NULL when nothing is copied. Returns NULL if it failed, pOperation has the reason.
static JOB *NewJob(const char *sFrom, const char *sTo, FILEOPERATION *pOperation)
{
	if(pOperation)
	{
		pOperation->uError = SFSERROR_NONE;
		pOperation->sFailed = "";
		pOperation->sPath[0] = '\0';
	}

	JOB *pJob = (JOB *)calloc(1, sizeof(JOB));
	if(pJob && sTo)
	{
		pJob->pBuffer = (byte *)malloc(COPY_BUFFER_SIZE);
	}
	const bool bMemory = pJob && (!sTo || pJob->pBuffer);
	if(!bMemory || strlen(sFrom) >= APPLICATION_MAX_PATH || (sTo && strlen(sTo) >= APPLICATION_MAX_PATH))
	{
		if(pOperation)
		{
			(void)Fail(pOperation, sTo ? "Could not copy" : "Could not read", sFrom,
				bMemory ? SFSERROR_INVALID_NAME : SFSERROR_NO_MEMORY);
		}
		FreeJob(pJob);
		return NULL;
	}

	pJob->pOperation = pOperation ? pOperation : &pJob->Own;
	strcpy(pJob->sFrom, sFrom);
	strcpy(pJob->sTo, sTo ? sTo : "");
	return pJob;
}

//Tells the application what happens now. Returns false if it wants to stop.
static bool Progress(JOB *pJob)
{
	FILEOPERATION *pOperation = pJob->pOperation;
	strcpy(pOperation->sPath, pJob->sFrom);
	if(pOperation->OnProgress && !pOperation->OnProgress(pOperation))
	{
		return Fail(pOperation, "Stopped at", pJob->sFrom, SFSERROR_CANCELED);
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Adds a name to the path of a directory. Returns false if it gets too long.
static bool AddName(char *sPath, const char *sName)
{
	const uint uLength = strlen(sPath);
	const bool bSlash = uLength == 0 || sPath[uLength - 1] != '\\';
	if(uLength + (bSlash ? 1 : 0) + strlen(sName) >= APPLICATION_MAX_PATH)
	{
		return false;
	}
	strcpy(sPath + uLength, bSlash ? "\\" : "");
	strcat(sPath, sName);
	return true;
}

//Is it the directory itself, or somewhere in it?
static bool IsInside(const char *sPath, const char *sDirectory)
{
	uint uLength = strlen(sDirectory);
	if(uLength > 0 && sDirectory[uLength - 1] == '\\')
	{
		uLength--;
	}
	return strnicmp(sPath, sDirectory, uLength) == 0 && (sPath[uLength] == '\0' || sPath[uLength] == '\\');
}

//Everything in a directory, free it. All at once, because a directory must not change while it is read. NULL if it failed.
static SYSFILEINFO *ReadItems(JOB *pJob, uint *pCount)
{
	uint uSpace = FIRST_ITEMS;
	uint uPosition = 0;
	SYSFILEINFO *pItems = (SYSFILEINFO *)malloc(uSpace * sizeof(SYSFILEINFO));
	*pCount = 0;
	while(pItems)
	{
		const uint uGot = FileSystem::ReadDirectory(pJob->sFrom, &uPosition, pItems + *pCount, uSpace - *pCount);
		if(uGot == FILE_ERROR)
		{
			(void)Fail(pJob->pOperation, "Could not read", pJob->sFrom, FileSystem::LastError());
			free(pItems);
			return NULL;
		}
		if(uGot == 0)
		{
			return pItems;
		}
		*pCount += uGot;
		if(*pCount == uSpace)
		{
			uSpace *= 2;
			SYSFILEINFO *pMore = (SYSFILEINFO *)realloc(pItems, uSpace * sizeof(SYSFILEINFO));
			if(!pMore)
			{
				free(pItems);
			}
			pItems = pMore;
		}
	}
	(void)Fail(pJob->pOperation, "Could not read", pJob->sFrom, SFSERROR_NO_MEMORY);
	return NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Copies the file sFrom to sTo.
static bool CopyOne(JOB *pJob)
{
	FILEOPERATION *pOperation = pJob->pOperation;
	File Source(pJob->sFrom, FILE_READ);
	if(!Source.IsOpen())
	{
		return Fail(pOperation, "Could not open", pJob->sFrom, FileSystem::LastError());
	}
	File Target(pJob->sTo, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE);
	if(!Target.IsOpen())
	{
		return Fail(pOperation, "Could not create", pJob->sTo, FileSystem::LastError());
	}

	bool bResult;
	while((bResult = Progress(pJob)))
	{
		const uint uBytes = Source.Read(pJob->pBuffer, COPY_BUFFER_SIZE);
		if(uBytes == 0)
		{
			break;
		}
		if(uBytes == FILE_ERROR)
		{
			bResult = Fail(pOperation, "Could not read", pJob->sFrom, FileSystem::LastError());
			break;
		}
		if(Target.Write(pJob->pBuffer, uBytes) != uBytes)
		{
			bResult = Fail(pOperation, "Could not write", pJob->sTo, FileSystem::LastError());
			break;
		}
		pOperation->uDone += uBytes;
	}

	Target.Close(); //Before it can be deleted.
	if(!bResult)
	{
		(void)FileSystem::DeleteFile(pJob->sTo); //Do not leave half of a file behind.
	}
	return bResult;
}

//Copies sFrom to sTo, with everything in it if it is a directory.
static bool CopyItem(JOB *pJob, bool bDirectory)
{
	if(!bDirectory)
	{
		return CopyOne(pJob);
	}

	SYSFILEINFO Target;
	const bool bExists = FileSystem::GetFileInfo(pJob->sTo, &Target) && (Target.uAttributes & FILEATTRIB_DIRECTORY);
	if(!bExists && !FileSystem::CreateDirectory(pJob->sTo))
	{
		return Fail(pJob->pOperation, "Could not create", pJob->sTo, FileSystem::LastError());
	}

	uint uCount;
	SYSFILEINFO *pItems = ReadItems(pJob, &uCount);
	bool bResult = pItems != NULL;
	const uint uFrom = strlen(pJob->sFrom);
	const uint uTo = strlen(pJob->sTo);
	for(uint uItem = 0; bResult && uItem < uCount; uItem++)
	{
		bResult = AddName(pJob->sFrom, pItems[uItem].sName) && AddName(pJob->sTo, pItems[uItem].sName);
		bResult = bResult ? CopyItem(pJob, (pItems[uItem].uAttributes & FILEATTRIB_DIRECTORY) != 0)
			: Fail(pJob->pOperation, "The path is too long in", pJob->sFrom, SFSERROR_INVALID_NAME);
		pJob->sFrom[uFrom] = '\0';
		pJob->sTo[uTo] = '\0';
	}
	free(pItems);
	return bResult;
}

//Adds up the sizes in the directory sFrom. They come with the names: looking up each file again is slow in a large directory.
static bool CountDirectory(JOB *pJob)
{
	if(!Progress(pJob))
	{
		return false;
	}
	uint uCount;
	SYSFILEINFO *pItems = ReadItems(pJob, &uCount);
	bool bResult = pItems != NULL;
	const uint uFrom = strlen(pJob->sFrom);
	for(uint uItem = 0; bResult && uItem < uCount; uItem++)
	{
		if(!(pItems[uItem].uAttributes & FILEATTRIB_DIRECTORY))
		{
			pJob->pOperation->uTotal += pItems[uItem].uSize;
			continue;
		}
		bResult = AddName(pJob->sFrom, pItems[uItem].sName) ? CountDirectory(pJob)
			: Fail(pJob->pOperation, "The path is too long in", pJob->sFrom, SFSERROR_INVALID_NAME);
		pJob->sFrom[uFrom] = '\0';
	}
	free(pItems);
	return bResult;
}

//Deletes sFrom, with everything in it if it is a directory.
static bool DeleteItem(JOB *pJob, bool bDirectory)
{
	if(!Progress(pJob))
	{
		return false;
	}
	if(bDirectory)
	{
		uint uCount;
		SYSFILEINFO *pItems = ReadItems(pJob, &uCount);
		bool bResult = pItems != NULL;
		const uint uFrom = strlen(pJob->sFrom);
		for(uint uItem = 0; bResult && uItem < uCount; uItem++)
		{
			bResult = AddName(pJob->sFrom, pItems[uItem].sName)
				? DeleteItem(pJob, (pItems[uItem].uAttributes & FILEATTRIB_DIRECTORY) != 0)
				: Fail(pJob->pOperation, "The path is too long in", pJob->sFrom, SFSERROR_INVALID_NAME);
			pJob->sFrom[uFrom] = '\0';
		}
		free(pItems);
		if(!bResult)
		{
			return false;
		}
	}
	if(!(bDirectory ? FileSystem::DeleteDirectory(pJob->sFrom) : FileSystem::DeleteFile(pJob->sFrom)))
	{
		return Fail(pJob->pOperation, "Could not delete", pJob->sFrom, FileSystem::LastError());
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FileSystem::CopyFile(const char *sFrom, const char *sTo, FILEOPERATION *pOperation)
{
	JOB *pJob = NewJob(sFrom, sTo, pOperation);
	const bool bResult = pJob && CopyOne(pJob);
	FreeJob(pJob);
	return bResult;
}

bool FileSystem::CopyTree(const char *sFrom, const char *sTo, FILEOPERATION *pOperation)
{
	JOB *pJob = NewJob(sFrom, sTo, pOperation);
	if(!pJob)
	{
		return false;
	}
	SYSFILEINFO Info;
	bool bResult;
	if(!GetFileInfo(sFrom, &Info))
	{
		bResult = Fail(pJob->pOperation, "Could not find", sFrom, LastError());
	}
	else if(IsInside(sTo, sFrom))
	{
		bResult = Fail(pJob->pOperation, "Could not copy", sFrom, SFSERROR_INTO_ITSELF); //It would never end.
	}
	else{
		bResult = CopyItem(pJob, (Info.uAttributes & FILEATTRIB_DIRECTORY) != 0);
	}
	FreeJob(pJob);
	return bResult;
}

bool FileSystem::CountTree(const char *sPath, FILEOPERATION *pOperation)
{
	JOB *pJob = NewJob(sPath, NULL, pOperation);
	if(!pJob)
	{
		return false;
	}
	SYSFILEINFO Info;
	bool bResult = true;
	if(!GetFileInfo(sPath, &Info))
	{
		bResult = Fail(pJob->pOperation, "Could not find", sPath, LastError());
	}
	else if(Info.uAttributes & FILEATTRIB_DIRECTORY)
	{
		bResult = CountDirectory(pJob);
	}
	else{
		pJob->pOperation->uTotal += Info.uSize;
	}
	FreeJob(pJob);
	return bResult;
}

bool FileSystem::DeleteTree(const char *sPath, FILEOPERATION *pOperation)
{
	JOB *pJob = NewJob(sPath, NULL, pOperation);
	if(!pJob)
	{
		return false;
	}
	SYSFILEINFO Info;
	const bool bResult = GetFileInfo(sPath, &Info) ? DeleteItem(pJob, (Info.uAttributes & FILEATTRIB_DIRECTORY) != 0)
		: Fail(pJob->pOperation, "Could not find", sPath, LastError());
	FreeJob(pJob);
	return bResult;
}

bool FileSystem::Move(const char *sFrom, const char *sTo, FILEOPERATION *pOperation)
{
	if(Rename(sFrom, sTo))
	{
		if(pOperation)
		{
			pOperation->uError = SFSERROR_NONE;
		}
		return true;
	}
	uint uError = LastError();
	SYSFILEINFO Info;
	if(uError == SFSERROR_NOT_SAME_DISK && GetFileInfo(sTo, &Info))
	{
		uError = SFSERROR_EXISTS; //Like Rename(), it never replaces anything.
	}
	if(uError != SFSERROR_NOT_SAME_DISK)
	{
		return pOperation ? Fail(pOperation, "Could not move", sFrom, uError) : false;
	}

	if(!CopyTree(sFrom, sTo, pOperation))
	{
		(void)DeleteTree(sTo, NULL); //What was copied of it. The original is still complete.
		return false;
	}
	return DeleteTree(sFrom, pOperation);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
