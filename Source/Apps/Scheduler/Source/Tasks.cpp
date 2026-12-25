////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SCHEDULER_TASKS_CPP_
#define _SCHEDULER_TASKS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Tasks.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Text/Text.h"

#include "Tasks.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_TIMEOUT		2000000		//Seconds: in milliseconds it has to fit in 32 bits.

void CopyText(char *sOut, uint uSize, const char *sText)
{
	strncpy(sOut, sText, uSize - 1);
	sOut[uSize - 1] = '\0';
}

TaskList::TaskList(void)
{
	AppSettings::GetPath(SCHEDULER_NAME, TASKS_FILE, this->sPath);
	this->pTasks = NULL;
	this->uCount = 0;
	this->bLog = true;
	this->uFileSize = 0;
	memset(&this->FileTime, 0, sizeof(this->FileTime));
}

TaskList::~TaskList(void)
{
	delete[] this->pTasks;
}

TASK *TaskList::Find(const char *sName)
{
	for(uint uTask = 0; uTask < this->uCount; uTask++)
	{
		if(strcmpi(this->pTasks[uTask].sName, sName) == 0)
		{
			return &this->pTasks[uTask];
		}
	}
	return NULL;
}

bool TaskList::Changed(void) const
{
	SYSFILEINFO Info;
	if(!FileSystem::GetFileInfo(this->sPath, &Info))
	{
		return false; //Just now an editor may be replacing it.
	}
	const SYSFILETIME *pNew = &Info.Modified;
	const SYSFILETIME *pOld = &this->FileTime;
	return Info.uSize != this->uFileSize || pNew->uSecond != pOld->uSecond || pNew->uMinute != pOld->uMinute || pNew->uHour != pOld->uHour
		|| pNew->uDay != pOld->uDay || pNew->uMonth != pOld->uMonth || pNew->uYear != pOld->uYear;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool IsYes(const char *sText)
{
	return strcmpi(sText, "true") == 0 || strcmpi(sText, "yes") == 0 || strcmpi(sText, "on") == 0 || strcmpi(sText, "1") == 0;
}

static bool IsNo(const char *sText)
{
	return strcmpi(sText, "false") == 0 || strcmpi(sText, "no") == 0 || strcmpi(sText, "off") == 0 || strcmpi(sText, "0") == 0;
}

//One text as it is, or a list of words. The result is for free(), NULL if there is not enough memory.
static char *ReadArguments(const DataNode *pNode)
{
	if(pNode->Kind() != DATA_LIST)
	{
		return DuplicateText(pNode->Text() ? pNode->Text() : "");
	}
	uint uCount = 0;
	for(const DataNode *pItem = pNode->First(); pItem; pItem = pItem->Next())
	{
		uCount++;
	}
	const char **psWords = (const char **)malloc((uCount + 1) * sizeof(char *));
	if(!psWords)
	{
		return NULL;
	}
	uint uWord = 0;
	for(const DataNode *pItem = pNode->First(); pItem; pItem = pItem->Next())
	{
		psWords[uWord++] = pItem->Text() ? pItem->Text() : "";
	}
	char *sOut = JoinArguments(uCount, psWords);
	free(psWords);
	return sOut;
}

//Fills in a task, or says in sError what is wrong with it. A name that it does not know is an error: it is a typing mistake.
static bool ReadTask(const DataNode *pNode, TASK *pTask, char *sError, uint uErrorSize)
{
	pTask->sName[0] = '\0';
	pTask->sCron[0] = '\0';
	pTask->sApplication[0] = '\0';
	pTask->sDirectory[0] = '\0';
	pTask->bEnabled = true;
	pTask->IfRunning = IFRUNNING_SKIP;
	pTask->uTimeout = 0;
	pTask->bAtStartup = false;
	for(const DataNode *pItem = pNode->First(); pItem; pItem = pItem->Next())
	{
		const char *sName = pItem->Name();
		const char *sText = pItem->Text() ? pItem->Text() : "";
		bool bRight = true;
		if(strcmpi(sName, "name") == 0)
		{
			CopyText(pTask->sName, sizeof(pTask->sName), sText);
		}
		else if(strcmpi(sName, "cron") == 0)
		{
			CopyText(pTask->sCron, sizeof(pTask->sCron), sText);
			bRight = strlen(sText) < sizeof(pTask->sCron);
		}
		else if(strcmpi(sName, "application") == 0)
		{
			CopyText(pTask->sApplication, sizeof(pTask->sApplication), sText);
		}
		else if(strcmpi(sName, "arguments") == 0)
		{
			free(pTask->sArguments); //It can be there twice.
			pTask->sArguments = ReadArguments(pItem);
			bRight = pTask->sArguments != NULL;
		}
		else if(strcmpi(sName, "directory") == 0)
		{
			CopyText(pTask->sDirectory, sizeof(pTask->sDirectory), sText);
		}
		else if(strcmpi(sName, "enabled") == 0)
		{
			pTask->bEnabled = IsYes(sText);
			bRight = pTask->bEnabled || IsNo(sText);
		}
		else if(strcmpi(sName, "ifRunning") == 0)
		{
			pTask->IfRunning = (strcmpi(sText, "start") == 0) ? IFRUNNING_START : (strcmpi(sText, "restart") == 0) ? IFRUNNING_RESTART : IFRUNNING_SKIP;
			bRight = pTask->IfRunning != IFRUNNING_SKIP || strcmpi(sText, "skip") == 0;
		}
		else if(strcmpi(sName, "timeout") == 0)
		{
			const int iSeconds = atoi(sText);
			bRight = *sText >= '0' && *sText <= '9' && iSeconds >= 0 && iSeconds <= MAX_TIMEOUT;
			pTask->uTimeout = bRight ? iSeconds : 0;
		}
		else{
			snprintf(sError, uErrorSize, "\"%s\" has \"%s\", which is not a setting of a task", pTask->sName, sName);
			return false;
		}
		if(!bRight)
		{
			snprintf(sError, uErrorSize, "\"%s\": the value of %s is not right", pTask->sName, sName);
			return false;
		}
	}
	if(!pTask->sName[0] || !pTask->sCron[0] || !pTask->sApplication[0])
	{
		snprintf(sError, uErrorSize, "task \"%s\" needs a name, cron and application", pTask->sName);
		return false;
	}
	if(!pTask->sArguments && !(pTask->sArguments = DuplicateText("")))
	{
		snprintf(sError, uErrorSize, "there is not enough memory");
		return false;
	}
	char sReason[200];
	if(!pTask->Cron.Parse(pTask->sCron, sReason, sizeof(sReason)))
	{
		snprintf(sError, uErrorSize, "\"%s\": %s", pTask->sName, sReason);
		return false;
	}
	return true;
}

bool TaskList::Load(char *sError, uint uErrorSize)
{
	//First the time of the file: when it changes while it is read, it is read again.
	SYSFILEINFO Info;
	if(FileSystem::GetFileInfo(this->sPath, &Info))
	{
		this->uFileSize = Info.uSize;
		this->FileTime = Info.Modified;
	}
	DataDocument Data;
	if(!Data.Load(this->sPath))
	{
		snprintf(sError, uErrorSize, "%s, line %u: %s", this->sPath, Data.ErrorLine(), Data.ErrorText());
		return false;
	}

	const uint uNew = Data.Count("tasks");
	if(uNew > MAX_TASKS)
	{
		snprintf(sError, uErrorSize, "there are more than %u tasks", MAX_TASKS);
		return false;
	}
	TASK *pNew = new TASK[uNew + 1];
	const DataNode *pTasks = Data.Find("tasks");
	uint uTask = 0;
	for(const DataNode *pNode = uNew ? pTasks->First() : NULL; pNode; pNode = pNode->Next(), uTask++)
	{
		bool bRight = ReadTask(pNode, &pNew[uTask], sError, uErrorSize);
		for(uint uOther = 0; bRight && uOther < uTask; uOther++)
		{
			if(strcmpi(pNew[uOther].sName, pNew[uTask].sName) == 0)
			{
				snprintf(sError, uErrorSize, "two tasks have the name \"%s\"", pNew[uTask].sName);
				bRight = false;
			}
		}
		if(!bRight)
		{
			delete[] pNew;
			return false;
		}
	}
	delete[] this->pTasks;
	this->pTasks = pNew;
	this->uCount = uNew;
	this->bLog = Data.GetBool("log", true);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
