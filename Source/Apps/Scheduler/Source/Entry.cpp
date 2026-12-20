////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SCHEDULER_ENTRY_CPP_
#define _SCHEDULER_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    SCHEDULER: runs applications at the times of AppData\Scheduler\Tasks.yaml, which has a cron expression for each.
        SCHEDULER             Runs the tasks until CTRL+C. AUTOEXEC.BAT has "start scheduler", for in the background.
        SCHEDULER list        Displays the tasks, and when each one is next.
        SCHEDULER run <name>  Runs a task now, whatever its time, and waits until it ends.
    It reads the file again when it changes. A file with a mistake is not used, the tasks before it stay.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"

#include "TaskRunner.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TICK_TIME		500		//Milliseconds between looks at the clock.
#define FILE_TIME		5000	//And at the file.
#define MAX_LATE		60		//Minutes. A larger step is a clock that was set, not a system that was busy.
#define MAX_PROCESSES	128

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Another one already runs: each task would run twice.
static bool AlreadyRuns(void)
{
	PROCESSINFO *pProcesses = new PROCESSINFO[MAX_PROCESSES];
	const uint uCount = ListProcesses(pProcesses, MAX_PROCESSES);
	const char *sOwn = GetApplicationPath();
	sOwn += LastIndexOf(sOwn, '\\') + 1;
	bool bRuns = false;
	for(uint uProcess = 0; uProcess < uCount && uProcess < MAX_PROCESSES; uProcess++)
	{
		const char *sPath = pProcesses[uProcess].sPath;
		bRuns = bRuns || (pProcesses[uProcess].uId != GetProcessId() && strcmpi(sPath + LastIndexOf(sPath, '\\') + 1, sOwn) == 0);
	}
	delete[] pProcesses;
	return bRuns;
}

//A column of the list. A text that is too long moves the ones after it.
static void PrintColumn(const char *sText, uint uWidth)
{
	printf("%s ", sText);
	for(uint uLength = strlen(sText); uLength < uWidth; uLength++)
	{
		printf(" ");
	}
}

static void PrintTask(const char *sName, const char *sNext, uint uNextWidth, const char *sCron)
{
	PrintColumn(sName, 18);
	PrintColumn(sNext, uNextWidth);
	PrintColumn(sCron, 16);
}

static void ShowTasks(TaskList *pTasks)
{
	const MINUTE Now = CurrentMinute();
	const Preferences Prefs;
	const uint uNextWidth = Prefs.FileTimeWidth();
	PrintTask("Name", "Next", uNextWidth, "Cron");
	printf("Application\n");
	for(uint uTask = 0; uTask < pTasks->Count(); uTask++)
	{
		const TASK *pTask = pTasks->Task(uTask);
		MINUTE Next;
		char sNext[PREFERENCES_TEXT_SIZE];
		if(!pTask->bEnabled)
		{
			strcpy(sNext, "Off");
		}
		else if(pTask->Cron.AtStartup())
		{
			strcpy(sNext, "At the start");
		}
		else if(pTask->Cron.Next(&Now, &Next))
		{
			const SYSFILETIME NextTime = { (ushort)Next.iYear, (byte)Next.iMonth, (byte)Next.iDay, (byte)Next.iHour, (byte)Next.iMinute, 0, 0 };
			Prefs.FormatFileTime(&NextTime, sNext, sizeof(sNext));
		}
		else{
			strcpy(sNext, "Never");
		}
		PrintTask(pTask->sName, sNext, uNextWidth, pTask->sCron);
		printf("%s %s\n", pTask->sApplication, pTask->sArguments);
	}
	printf("%u tasks.\n", pTasks->Count());
}

static int RunNow(TaskList *pTasks, TaskRunner *pRunner, const char *sName)
{
	TASK *pTask = pTasks->Find(sName);
	if(!pTask)
	{
		printf("There is no task \"%s\".\n", sName);
		return 1;
	}
	pRunner->SetLog(pTasks->Log());
	if(!pRunner->Run(pTask))
	{
		return 1;
	}
	while(pRunner->Running())
	{
		if(!Sleep(100))
		{
			break;
		}
	}
	pRunner->Collect();
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Runs the tasks whose time came since Last.
static void RunDue(TaskList *pTasks, TaskRunner *pRunner, const MINUTE *pLast, const MINUTE *pNow)
{
	const int iNow = MinuteNumber(pNow);
	const int iPassed = iNow - MinuteNumber(pLast);
	for(uint uTask = 0; uTask < pTasks->Count(); uTask++)
	{
		const TASK *pTask = pTasks->Task(uTask);
		MINUTE Next;
		if(!pTask->bEnabled || pTask->Cron.AtStartup())
		{
			continue;
		}
		//Minutes that were missed while the system was busy count too, all of them once.
		const bool bDue = (iPassed > 0 && iPassed <= MAX_LATE) ? pTask->Cron.Next(pLast, &Next) && MinuteNumber(&Next) <= iNow : pTask->Cron.Matches(pNow);
		if(bDue)
		{
			pRunner->Run(pTask);
		}
	}
}

static bool LoadTasks(TaskList *pTasks, TaskRunner *pRunner)
{
	char sError[400];
	char sLine[440];
	const bool bLoaded = pTasks->Load(sError, sizeof(sError));
	if(bLoaded)
	{
		pRunner->SetLog(pTasks->Log());
		snprintf(sLine, sizeof(sLine), "Scheduler: %u tasks", pTasks->Count());
	}
	else{
		snprintf(sLine, sizeof(sLine), "Scheduler: the tasks were not read, %s", sError);
	}
	pRunner->Write(sLine);
	return bLoaded;
}

static void RunScheduler(TaskList *pTasks, TaskRunner *pRunner)
{
	LoadTasks(pTasks, pRunner);
	for(uint uTask = 0; uTask < pTasks->Count(); uTask++)
	{
		TASK *pTask = pTasks->Task(uTask);
		pTask->bAtStartup = pTask->bEnabled && pTask->Cron.AtStartup();
	}

	MINUTE Last = CurrentMinute();
	uint uFileChecked = GetTickCount();
	do{
		//Those with windows wait here until the desktop is there.
		for(uint uTask = 0; uTask < pTasks->Count(); uTask++)
		{
			TASK *pTask = pTasks->Task(uTask);
			if(pTask->bAtStartup && pRunner->Run(pTask))
			{
				pTask->bAtStartup = false;
			}
		}
		if(GetTickCount() - uFileChecked >= FILE_TIME)
		{
			uFileChecked = GetTickCount();
			if(pTasks->Changed())
			{
				LoadTasks(pTasks, pRunner);
			}
		}
		const MINUTE Now = CurrentMinute();
		if(MinuteNumber(&Now) != MinuteNumber(&Last))
		{
			RunDue(pTasks, pRunner, &Last, &Now);
			Last = Now;
		}
		pRunner->Collect();
	}while(Sleep(TICK_TIME));
	pRunner->Write("Scheduler: stopped");
}

extern "C" int ApplicationMain(void)
{
	const char *sArguments = GetArguments();
	char sCommand[16];
	char sName[TASK_NAME_SIZE];
	if(!NextArgument(&sArguments, sCommand, sizeof(sCommand)))
	{
		sCommand[0] = '\0';
	}
	TaskList *pTasks = new TaskList();
	TaskRunner *pRunner = new TaskRunner();
	if(!sCommand[0])
	{
		if(AlreadyRuns())
		{
			printf("The scheduler runs already.\n");
			return 1;
		}
		RunScheduler(pTasks, pRunner);
		return 0;
	}

	char sError[400];
	printf("\n");
	const bool bList = strcmpi(sCommand, "list") == 0;
	if(!bList && (strcmpi(sCommand, "run") != 0 || !NextArgument(&sArguments, sName, sizeof(sName))))
	{
		printf("SCHEDULER             Runs the tasks at their times, until CTRL+C.\n");
		printf("SCHEDULER list        Displays the tasks, and when each one is next.\n");
		printf("SCHEDULER run <name>  Runs a task now.\n");
		return 1;
	}
	if(!pTasks->Load(sError, sizeof(sError)))
	{
		printf("%s\n", sError);
		return 1;
	}
	if(bList)
	{
		ShowTasks(pTasks);
		return 0;
	}
	return RunNow(pTasks, pRunner, sName);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
