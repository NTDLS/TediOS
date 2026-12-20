////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SCHEDULER_TASKRUNNER_CPP_
#define _SCHEDULER_TASKRUNNER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of TaskRunner.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"

#include "TaskRunner.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_LOG_SIZE	(256 * 1024)	//Then it becomes LogOld.txt.
#define MAX_LINE		900

TaskRunner::TaskRunner(void)
{
	this->bLog = true;
	AppSettings::GetPath(SCHEDULER_NAME, "Log.txt", this->sLogPath);
	CopyText(this->sStartFolder, sizeof(this->sStartFolder), GetCurrentFolder());
	memset(&this->LogLock, 0, sizeof(this->LogLock));
	memset(&this->FolderLock, 0, sizeof(this->FolderLock));
	this->pRuns = new RUN[MAX_RUNS];
	memset(this->pRuns, 0, MAX_RUNS * sizeof(RUN));
}

void TaskRunner::Write(const char *sText)
{
	SystemDate Date;
	SystemTime Time;
	char sLine[MAX_LINE];
	GetDate(&Date);
	GetTime(&Time);
	snprintf(sLine, sizeof(sLine) - 2, "%04d-%02d-%02d %02d:%02d:%02d %s", Date.Year, Date.Month, Date.Date, Time.Hour, Time.Minute, Time.Second, sText);

	MutexGuard Guard(&this->LogLock);
	printf("%s\n", sLine);
	if(!this->bLog)
	{
		return;
	}
	SYSFILEINFO Info;
	if(FileSystem::GetFileInfo(this->sLogPath, &Info) && Info.uSize > MAX_LOG_SIZE)
	{
		char sOld[PROGRAM_MAX_PATH];
		AppSettings::GetPath(SCHEDULER_NAME, "LogOld.txt", sOld);
		FileSystem::DeleteFile(sOld);
		FileSystem::Rename(this->sLogPath, sOld);
	}
	File Output;
	strcat(sLine, "\r\n");
	if(Output.Open(this->sLogPath, FILE_WRITE | FILE_CREATE | FILE_APPEND)) //Not on a CD.
	{
		Output.Write(sLine, strlen(sLine));
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TaskRunner::Collect(void)
{
	for(uint uRun = 0; uRun < MAX_RUNS; uRun++)
	{
		if(this->pRuns[uRun].State == STATE_DONE)
		{
			int iExitCode;
			WaitThread(this->pRuns[uRun].uThread, WAIT_FOREVER, &iExitCode); //It is at its end, this frees its stack.
			this->pRuns[uRun].State = STATE_FREE;
		}
	}
}

uint TaskRunner::Running(void)
{
	uint uCount = 0;
	for(uint uRun = 0; uRun < MAX_RUNS; uRun++)
	{
		uCount += (this->pRuns[uRun].State == STATE_RUNNING) ? 1 : 0;
	}
	return uCount;
}

bool TaskRunner::Run(const TASK *pTask)
{
	char sLine[MAX_LINE];
	char sPath[PROGRAM_MAX_PATH];
	if(!FindInstalledProgram(pTask->sProgram, sPath))
	{
		snprintf(sLine, sizeof(sLine), "%s: there is no application %s", pTask->sName, pTask->sProgram);
		this->Write(sLine);
		return true;
	}
	if(IsWindowProgram(sPath) && !Desktop::IsRunning())
	{
		if(!pTask->bAtStartup)
		{
			snprintf(sLine, sizeof(sLine), "%s: skipped, %s needs the desktop", pTask->sName, pTask->sProgram);
			this->Write(sLine);
		}
		return false;
	}

	this->Collect();
	RUN *pFree = NULL;
	for(uint uRun = 0; uRun < MAX_RUNS; uRun++)
	{
		RUN *pRun = &this->pRuns[uRun];
		if(pRun->State == STATE_FREE)
		{
			pFree = pFree ? pFree : pRun;
		}
		else if(pRun->State == STATE_RUNNING && strcmpi(pRun->sName, pTask->sName) == 0)
		{
			if(pTask->IfRunning == IFRUNNING_SKIP)
			{
				snprintf(sLine, sizeof(sLine), "%s: skipped, it still runs as process %u", pTask->sName, pRun->uProgram);
				this->Write(sLine);
				return true;
			}
			if(pTask->IfRunning == IFRUNNING_RESTART && pRun->uProgram)
			{
				KillProgram(pRun->uProgram);
			}
		}
	}
	if(!pFree)
	{
		snprintf(sLine, sizeof(sLine), "%s: skipped, %u processes of tasks are running already", pTask->sName, MAX_RUNS);
		this->Write(sLine);
		return true;
	}

	pFree->pRunner = this;
	strcpy(pFree->sName, pTask->sName);
	strcpy(pFree->sPath, sPath);
	strcpy(pFree->sArguments, pTask->sArguments);
	strcpy(pFree->sFolder, pTask->sFolder);
	pFree->uTimeout = pTask->uTimeout;
	pFree->uProgram = 0;
	pFree->State = STATE_RUNNING;
	if(!CreateThread(RunThread, pFree, &pFree->uThread))
	{
		pFree->State = STATE_FREE;
		snprintf(sLine, sizeof(sLine), "%s: there is not enough memory", pTask->sName);
		this->Write(sLine);
	}
	return true;
}

int TaskRunner::RunThread(void *pArgument)
{
	RUN *pRun = (RUN *)pArgument;
	pRun->pRunner->RunAndWait(pRun);
	pRun->State = STATE_DONE;
	return 0;
}

//Starts the application, and waits until it exits or its time is up.
void TaskRunner::RunAndWait(RUN *pRun)
{
	char sLine[MAX_LINE];
	uint uProgram = 0;
	uint uResult;
	{
		MutexGuard Guard(&this->FolderLock);
		if(pRun->sFolder[0] && !SetCurrentFolder(pRun->sFolder))
		{
			snprintf(sLine, sizeof(sLine), "%s: there is no directory %s", pRun->sName, pRun->sFolder);
			this->Write(sLine);
			return;
		}
		uResult = StartProgram(pRun->sPath, pRun->sArguments, &uProgram);
		if(pRun->sFolder[0])
		{
			SetCurrentFolder(this->sStartFolder);
		}
	}
	if(uResult != PROGRAM_EXITED)
	{
		snprintf(sLine, sizeof(sLine), "%s: %s could not be started, %s", pRun->sName, pRun->sPath, (uResult == PROGRAM_NO_MEMORY) ? "there is not enough memory" : "it is not an application for this TediOS");
		this->Write(sLine);
		return;
	}
	pRun->uProgram = uProgram;

	//Waits before it writes anything: a short process could exit meanwhile, and its exit code would be gone.
	int iExitCode = 0;
	const uint uStart = GetTickCount();
	uResult = WaitProgram(uProgram, 100, &iExitCode);
	snprintf(sLine, sizeof(sLine), "%s: started as process %u: %s %s", pRun->sName, uProgram, pRun->sPath, pRun->sArguments);
	this->Write(sLine);
	if(uResult == PROGRAM_RUNNING)
	{
		uResult = WaitProgram(uProgram, pRun->uTimeout ? pRun->uTimeout * 1000 : WAIT_FOREVER, &iExitCode);
	}
	const uint uSeconds = (GetTickCount() - uStart) / 1000;
	switch(uResult)
	{
		case PROGRAM_EXITED:
			snprintf(sLine, sizeof(sLine), "%s: exited after %u s with exit code %d", pRun->sName, uSeconds, iExitCode);
			break;
		case PROGRAM_CRASHED:
			snprintf(sLine, sizeof(sLine), "%s: crashed after %u s", pRun->sName, uSeconds);
			break;
		case PROGRAM_KILLED:
			snprintf(sLine, sizeof(sLine), "%s: was stopped after %u s", pRun->sName, uSeconds);
			break;
		case PROGRAM_RUNNING:
			if(!pRun->uTimeout || uSeconds < pRun->uTimeout)
			{
				return; //CTRL+C: the scheduler stops, the application goes on.
			}
			KillProgram(uProgram);
			snprintf(sLine, sizeof(sLine), "%s: stopped, its %u s are up", pRun->sName, pRun->uTimeout);
			break;
		default:
			snprintf(sLine, sizeof(sLine), "%s: exited after %u s", pRun->sName, uSeconds);
			break;
	}
	this->Write(sLine);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
