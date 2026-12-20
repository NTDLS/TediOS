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
	CopyText(this->sStartDirectory, sizeof(this->sStartDirectory), GetCurrentDirectory());
	memset(&this->LogLock, 0, sizeof(this->LogLock));
	memset(&this->DirectoryLock, 0, sizeof(this->DirectoryLock));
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
		char sOld[APPLICATION_MAX_PATH];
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
	char sPath[APPLICATION_MAX_PATH];
	if(!FindInstalledApplication(pTask->sApplication, sPath))
	{
		snprintf(sLine, sizeof(sLine), "%s: there is no application %s", pTask->sName, pTask->sApplication);
		this->Write(sLine);
		return true;
	}
	if(IsWindowApplication(sPath) && !Desktop::IsRunning())
	{
		if(!pTask->bAtStartup)
		{
			snprintf(sLine, sizeof(sLine), "%s: skipped, %s needs the desktop", pTask->sName, pTask->sApplication);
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
				snprintf(sLine, sizeof(sLine), "%s: skipped, it still runs as process %u", pTask->sName, pRun->uProcess);
				this->Write(sLine);
				return true;
			}
			if(pTask->IfRunning == IFRUNNING_RESTART && pRun->uProcess)
			{
				KillProcess(pRun->uProcess);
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
	strcpy(pFree->sDirectory, pTask->sDirectory);
	pFree->uTimeout = pTask->uTimeout;
	pFree->uProcess = 0;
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
	uint uProcess = 0;
	uint uResult;
	{
		MutexGuard Guard(&this->DirectoryLock);
		if(pRun->sDirectory[0] && !SetCurrentDirectory(pRun->sDirectory))
		{
			snprintf(sLine, sizeof(sLine), "%s: there is no directory %s", pRun->sName, pRun->sDirectory);
			this->Write(sLine);
			return;
		}
		uResult = StartApplication(pRun->sPath, pRun->sArguments, &uProcess);
		if(pRun->sDirectory[0])
		{
			SetCurrentDirectory(this->sStartDirectory);
		}
	}
	if(uResult != PROCESS_EXITED)
	{
		snprintf(sLine, sizeof(sLine), "%s: %s could not be started, %s", pRun->sName, pRun->sPath, (uResult == PROCESS_NO_MEMORY) ? "there is not enough memory" : "it is not an application for this TediOS");
		this->Write(sLine);
		return;
	}
	pRun->uProcess = uProcess;

	//Waits before it writes anything: a short process could exit meanwhile, and its exit code would be gone.
	int iExitCode = 0;
	const uint uStart = GetTickCount();
	uResult = WaitProcess(uProcess, 100, &iExitCode);
	snprintf(sLine, sizeof(sLine), "%s: started as process %u: %s %s", pRun->sName, uProcess, pRun->sPath, pRun->sArguments);
	this->Write(sLine);
	if(uResult == PROCESS_RUNNING)
	{
		uResult = WaitProcess(uProcess, pRun->uTimeout ? pRun->uTimeout * 1000 : WAIT_FOREVER, &iExitCode);
	}
	const uint uSeconds = (GetTickCount() - uStart) / 1000;
	switch(uResult)
	{
		case PROCESS_EXITED:
			snprintf(sLine, sizeof(sLine), "%s: exited after %u s with exit code %d", pRun->sName, uSeconds, iExitCode);
			break;
		case PROCESS_CRASHED:
			snprintf(sLine, sizeof(sLine), "%s: crashed after %u s", pRun->sName, uSeconds);
			break;
		case PROCESS_KILLED:
			snprintf(sLine, sizeof(sLine), "%s: was stopped after %u s", pRun->sName, uSeconds);
			break;
		case PROCESS_RUNNING:
			if(!pRun->uTimeout || uSeconds < pRun->uTimeout)
			{
				return; //CTRL+C: the scheduler stops, the application goes on.
			}
			KillProcess(uProcess);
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
