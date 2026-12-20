////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SERVICELOG_SERVICELOG_CPP_
#define _SERVICELOG_SERVICELOG_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of ServiceLog, see ServiceLog.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../sprintf.H"
#include "ServiceLog.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define LOG_LINE	768		//Longer ones are cut off.
#define LOST_LINE	64

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ServiceLog::ServiceLog(const char *sApplicationName, bool bFile)
{
	this->sApplicationName = sApplicationName;
	this->bFile = bFile;
	this->bTold = false;
	this->uWriting = 0;
	this->uUsed = 0;
	this->uLost = 0;
	this->uFlushed = GetTickCount();
	memset(&this->FileLock, 0, sizeof(this->FileLock));
	memset(&this->Lock, 0, sizeof(this->Lock));
}

void ServiceLog::Write(const char *sText, bool bShow)
{
	SystemDate Date;
	SystemTime Time;
	char sLine[LOG_LINE];
	GetDate(&Date);
	GetTime(&Time);
	snprintf(sLine, sizeof(sLine) - 2, "%04d-%02d-%02d %02d:%02d:%02d %s", Date.Year, Date.Month, Date.Date, Time.Hour, Time.Minute,
		Time.Second, sText);

	if(this->bFile && this->uUsed + LOG_LINE > LOG_BUFFER)
	{
		this->Flush(true);
	}
	MutexGuard Guard(&this->Lock);
	if(bShow)
	{
		printf("%s\n", sLine + 11); //Without the date.
	}
	if(!this->bFile)
	{
		return;
	}
	strcat(sLine, "\r\n");
	const uint uLength = strlen(sLine);
	if(this->uUsed + uLength > LOG_BUFFER)
	{
		this->uLost++;
		return;
	}
	memcpy(this->Lines + this->uUsed, sLine, uLength);
	this->uUsed += uLength;
}

void ServiceLog::Flush(bool bNow)
{
	if(!this->bFile || (!bNow && GetTickCount() - this->uFlushed < LOG_INTERVAL))
	{
		return;
	}
	MutexGuard FileGuard(&this->FileLock);
	this->uFlushed = GetTickCount();
	if(!this->WriteFile()) //What could not be written the last time.
	{
		return;
	}
	{
		MutexGuard Guard(&this->Lock);
		memcpy(this->Writing, this->Lines, this->uUsed);
		this->uWriting = this->uUsed;
		this->uUsed = 0;
		if(this->uLost && this->uWriting + LOST_LINE < LOG_BUFFER)
		{
			snprintf(this->Writing + this->uWriting, LOST_LINE, "%u lines are missing here.\r\n", this->uLost);
			this->uWriting += strlen(this->Writing + this->uWriting);
			this->uLost = 0;
		}
	}
	this->WriteFile();
}

//Writes what is in Writing. It stays there if that fails: only so many files can be open, so the next try can work.
bool ServiceLog::WriteFile(void)
{
	if(!this->uWriting)
	{
		return true;
	}
	char sPath[APPLICATION_MAX_PATH];
	AppSettings::GetPath(this->sApplicationName, "Log.txt", sPath);
	SYSFILEINFO Info;
	if(FileSystem::GetFileInfo(sPath, &Info) && Info.uSize > LOG_MAX_FILE)
	{
		char sOld[APPLICATION_MAX_PATH];
		AppSettings::GetPath(this->sApplicationName, "LogOld.txt", sOld);
		FileSystem::DeleteFile(sOld);
		FileSystem::Rename(sPath, sOld);
	}
	File Output;
	if(!Output.Open(sPath, FILE_WRITE | FILE_CREATE | FILE_APPEND) || Output.Write(this->Writing, this->uWriting) != this->uWriting)
	{
		if(!this->bTold)
		{
			printf("%s can not be written now.\n", sPath);
			this->bTold = true;
		}
		return false;
	}
	this->uWriting = 0;
	this->bTold = false;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
