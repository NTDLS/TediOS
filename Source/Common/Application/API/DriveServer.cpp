////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_DRIVESERVER_CPP_
#define _API_DRIVESERVER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of DriveServer.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../STDLib.H"
#include "DriveServer.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool DriveServer::Create(const char *sName, char cWantedLetter, bool bReadOnly, bool bHidden)
{
	this->Remove();
	SYSDISKINFO Info;
	memset(&Info, 0, sizeof(Info));
	Info.cLetter = cWantedLetter;
	Info.bReadOnly = bReadOnly;
	strncpy(Info.sName, sName, sizeof(Info.sName) - 1);
	this->uId = SysCall(SYS_DRIVE_CREATE, (uintptr_t)&Info, bHidden);
	this->cLetter = this->uId ? Info.cLetter : 0;
	return this->uId != 0;
}

void DriveServer::Remove(void)
{
	if(this->uId)
	{
		SysCall(SYS_DRIVE_REMOVE, this->uId);
		this->uId = 0;
	}
}

bool DriveServer::SetSpace(ui64 uCapacity, ui64 uFree)
{
	return SysCall(SYS_DRIVE_SETSPACE, this->uId, uCapacity, uFree) != 0;
}

bool DriveServer::Next(DRIVEREQUEST *pOut, void *pData, uint uTimeout)
{
	return SysCall(SYS_DRIVE_NEXT, this->uId, (uintptr_t)pOut, (uintptr_t)pData, uTimeout) != 0;
}

bool DriveServer::Answer(uint uRequest, uint uFile, ui64 uSize, const void *pData, uint uBytes)
{
	DRIVEANSWER Answer;
	Answer.uId = uRequest;
	Answer.uError = SFSERROR_NONE;
	Answer.uFile = uFile;
	Answer.uBytes = uBytes;
	Answer.uSize = uSize;
	return SysCall(SYS_DRIVE_ANSWER, this->uId, (uintptr_t)&Answer, (uintptr_t)pData) != 0;
}

bool DriveServer::Fail(uint uRequest, uint uError)
{
	DRIVEANSWER Answer;
	memset(&Answer, 0, sizeof(Answer));
	Answer.uId = uRequest;
	Answer.uError = uError;
	return SysCall(SYS_DRIVE_ANSWER, this->uId, (uintptr_t)&Answer, 0) != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
