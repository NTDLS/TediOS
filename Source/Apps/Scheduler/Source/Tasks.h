////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SCHEDULER_TASKS_H_
#define _SCHEDULER_TASKS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The tasks of AppData\Scheduler\Tasks.yaml.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Application/API.h"

#include "Cron.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SCHEDULER_NAME	"Scheduler"
#define TASKS_FILE		"Tasks.yaml"
#define TASK_NAME_SIZE	48
#define TASK_CRON_SIZE	96
#define MAX_TASKS		256

//What to do when it is time, and the application of the last time still runs.
enum IFRUNNING { IFRUNNING_SKIP, IFRUNNING_START, IFRUNNING_RESTART };

struct TASK {
	TASK(void) : sArguments(NULL) { }
	~TASK(void) { free(this->sArguments); }

	char sName[TASK_NAME_SIZE];
	char sCron[TASK_CRON_SIZE];
	CronExpression Cron;
	char sApplication[APPLICATION_MAX_PATH];
	char *sArguments;					//Allocated.
	char sDirectory[APPLICATION_MAX_PATH];	//"" for the one of the scheduler.
	bool bEnabled;
	IFRUNNING IfRunning;
	uint uTimeout;						//Seconds until it is ended, 0 for never.
	bool bAtStartup;					//It has to be started once, as soon as it can.

private:
	TASK(const TASK &);
	TASK &operator=(const TASK &);
};

class TaskList {

public:
	TaskList(void);
	~TaskList(void);

	bool Load(char *sError, uint uErrorSize);	//False: sError says why, and the tasks stay as they were.
	bool Changed(void) const;					//The file is another one than at the last Load().
	uint Count(void) const { return this->uCount; }
	TASK *Task(uint uIndex) { return &this->pTasks[uIndex]; }
	TASK *Find(const char *sName);				//NULL if there is none.
	bool Log(void) const { return this->bLog; }

private:
	TaskList(const TaskList &);
	TaskList &operator=(const TaskList &);

	char sPath[APPLICATION_MAX_PATH];
	TASK *pTasks;
	uint uCount;
	bool bLog;
	ui64 uFileSize;
	SYSFILETIME FileTime;
};

void CopyText(char *sOut, uint uSize, const char *sText);	//Cuts it off when it does not fit.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
