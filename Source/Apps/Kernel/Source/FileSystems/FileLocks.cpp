////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILELOCKS_CPP_
#define _FILELOCKS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of FileLocks.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "FileLocks.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool LocksAllow(const FILELOCK *pLocks, ui64 uStart, ui64 uLength, uint uMode)
{
	for(uint uLock = 0; uLock < FILE_MAX_LOCKS && uMode != FILE_LOCK_NONE; uLock++)
	{
		const FILELOCK *pLock = &pLocks[uLock];
		if(pLock->uLength && pLock->uStart < uStart + uLength && pLock->uStart + pLock->uLength > uStart
			&& (pLock->uMode == FILE_LOCK_EXCLUSIVE || uMode == FILE_LOCK_EXCLUSIVE))
		{
			return false;
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint ChangeLocks(FILELOCK *pLocks, ui64 uStart, ui64 uLength, uint uMode)
{
	//Each old lock can become two parts, around the range.
	const ui64 uEnd = uStart + uLength;
	FILELOCK New[(2 * FILE_MAX_LOCKS) + 1];
	uint uCount = 0;
	for(uint uLock = 0; uLock < FILE_MAX_LOCKS; uLock++)
	{
		const FILELOCK *pLock = &pLocks[uLock];
		const ui64 uLockEnd = pLock->uStart + pLock->uLength;
		if(!pLock->uLength)
		{
			continue;
		}
		if(uLockEnd <= uStart || pLock->uStart >= uEnd)
		{
			New[uCount++] = *pLock;
			continue;
		}
		if(pLock->uStart < uStart)
		{
			New[uCount].uStart = pLock->uStart;
			New[uCount].uLength = uStart - pLock->uStart;
			New[uCount++].uMode = pLock->uMode;
		}
		if(uLockEnd > uEnd)
		{
			New[uCount].uStart = uEnd;
			New[uCount].uLength = uLockEnd - uEnd;
			New[uCount++].uMode = pLock->uMode;
		}
	}
	if(uMode != FILE_LOCK_NONE)
	{
		New[uCount].uStart = uStart;
		New[uCount].uLength = uLength;
		New[uCount++].uMode = uMode;
	}
	if(uCount > FILE_MAX_LOCKS)
	{
		return SFSERROR_TOO_MANY_LOCKS;
	}
	memset(pLocks, 0, FILE_MAX_LOCKS * sizeof(FILELOCK));
	memcpy(pLocks, New, uCount * sizeof(FILELOCK));
	return SFSERROR_NONE;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
