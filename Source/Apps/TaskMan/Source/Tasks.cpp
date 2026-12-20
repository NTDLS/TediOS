////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TASKMAN_TASKS_CPP_
#define _TASKMAN_TASKS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Tasks.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "Tasks.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Tasks::Tasks(void)
{
	this->iCount = 0;
	this->iLastCount = 0;
	this->uLastTick = GetTickCount();
	memset(this->LastCpus, 0, sizeof(this->LastCpus));
	memset(this->iLoads, 0, sizeof(this->iLoads));
	memset(&this->Memory, 0, sizeof(this->Memory));
	this->iCpus = (int)GetCpuInfo(this->LastCpus, TASKS_MAX_CPUS);
	this->iCpus = (this->iCpus > TASKS_MAX_CPUS) ? TASKS_MAX_CPUS : this->iCpus;
}

const char *Tasks::FileName(const TASK *pTask)
{
	const char *sName = pTask->Info.sPath;
	for(const char *sAt = sName; *sAt; sAt++)
	{
		sName = (*sAt == '\\') ? sAt + 1 : sName;
	}
	return sName;
}

const TASK *Tasks::Find(uint uId) const
{
	for(int iTask = 0; iTask < this->iCount; iTask++)
	{
		if(this->List[iTask].Info.uId == uId)
		{
			return &this->List[iTask];
		}
	}
	return NULL;
}

int Tasks::Load(void) const
{
	int iSum = 0;
	for(int iCpu = 0; iCpu < this->iCpus; iCpu++)
	{
		iSum += this->iLoads[iCpu];
	}
	return this->iCpus ? iSum / this->iCpus : 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//What was not idle is work.
void Tasks::UpdateCpus(void)
{
	SYSCPUINFO Cpus[TASKS_MAX_CPUS];
	GetCpuInfo(Cpus, TASKS_MAX_CPUS);
	for(int iCpu = 0; iCpu < this->iCpus; iCpu++)
	{
		const uint uTime = Cpus[iCpu].uTime - this->LastCpus[iCpu].uTime;
		const uint uIdle = Cpus[iCpu].uIdleTime - this->LastCpus[iCpu].uIdleTime;
		this->iLoads[iCpu] = (uTime && uIdle < uTime) ? (int)((uTime - uIdle) * 1000 / uTime) : 0;
		this->LastCpus[iCpu] = Cpus[iCpu];
	}
}

//The window that is the furthest in front, of those that the taskbar displays.
void Tasks::FindWindows(void)
{
	SYSDESKTOPINFO Desktop;
	const uint uOwner = Desktop::GetInfo(&Desktop) ? Desktop.uOwnerId : 0;
	uint uWindows = Desktop::List(this->Windows, TASKS_MAX);
	uWindows = (uWindows > TASKS_MAX) ? TASKS_MAX : uWindows;
	for(int iTask = 0; iTask < this->iCount; iTask++)
	{
		TASK *pTask = &this->List[iTask];
		for(uint uWindow = 0; uWindow < uWindows && !pTask->uWindow && pTask->Info.uId != uOwner; uWindow++)
		{
			const SYSWINDOWINFO *pWindow = &this->Windows[uWindow];
			if(pWindow->uProcessId == pTask->Info.uId && !(pWindow->uFlags & WINDOW_NOTASKBAR) && pWindow->uState != WINDOWSTATE_HIDDEN)
			{
				pTask->uWindow = pWindow->uWindow;
				strcpy(pTask->sTitle, pWindow->sTitle);
			}
		}
	}
	//The desktop, the shell that started it, and so on.
	for(uint uId = uOwner; uId;)
	{
		uint uParent = 0;
		for(int iTask = 0; iTask < this->iCount; iTask++)
		{
			if(this->List[iTask].Info.uId == uId)
			{
				this->List[iTask].bSystem = true;
				uParent = this->List[iTask].Info.uParentId;
			}
		}
		uId = uParent;
	}
}

void Tasks::Update(void)
{
	uint uProcesses = ListProcesses(this->Processes, TASKS_MAX);
	uProcesses = (uProcesses > TASKS_MAX) ? TASKS_MAX : uProcesses;
	const uint uNow = GetTickCount();
	const uint uPassed = (uNow - this->uLastTick) * (uint)(this->iCpus ? this->iCpus : 1);
	this->uLastTick = uNow;
	memset(this->List, 0, sizeof(this->List));
	this->iCount = (int)uProcesses;
	for(int iTask = 0; iTask < this->iCount; iTask++)
	{
		TASK *pTask = &this->List[iTask];
		pTask->Info = this->Processes[iTask];
		for(int iLast = 0; iLast < this->iLastCount; iLast++)
		{
			const uint uUsed = pTask->Info.uCpuTime - this->uLastTimes[iLast][1];
			if(this->uLastTimes[iLast][0] == pTask->Info.uId && uPassed)
			{
				pTask->iCpu = (uUsed >= uPassed) ? 1000 : (int)(uUsed * 1000 / uPassed);
			}
		}
	}
	for(int iTask = 0; iTask < this->iCount; iTask++)
	{
		this->uLastTimes[iTask][0] = this->List[iTask].Info.uId;
		this->uLastTimes[iTask][1] = this->List[iTask].Info.uCpuTime;
	}
	this->iLastCount = this->iCount;
	this->FindWindows();
	this->UpdateCpus();
	GetMemoryInfo(&this->Memory);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static int CompareNumbers(ui64 uA, ui64 uB)
{
	return (uA < uB) ? -1 : (uA > uB) ? 1 : 0;
}

int Tasks::Compare(const TASK *pA, const TASK *pB, int iField)
{
	switch(iField)
	{
		case TASKFIELD_NAME: return strcmpi(pA->uWindow ? pA->sTitle : FileName(pA), pB->uWindow ? pB->sTitle : FileName(pB));
		case TASKFIELD_APPLICATION: return strcmpi(FileName(pA), FileName(pB));
		case TASKFIELD_STATE: return CompareNumbers(pA->Info.uState, pB->Info.uState);
		case TASKFIELD_CPU: return CompareNumbers((uint)pA->iCpu, (uint)pB->iCpu);
		case TASKFIELD_TIME: return CompareNumbers(pA->Info.uCpuTime, pB->Info.uCpuTime);
		case TASKFIELD_THREADS: return CompareNumbers(pA->Info.uThreads, pB->Info.uThreads);
		case TASKFIELD_MEMORY: return CompareNumbers(pA->Info.uMemory, pB->Info.uMemory);
	}
	return 0;
}

//Equal ones are in the order of their ids, so that they do not jump around.
void Tasks::Sort(int iField, bool bDown)
{
	for(int iTask = 1; iTask < this->iCount; iTask++)
	{
		const TASK Moving = this->List[iTask];
		int iAt = iTask;
		while(iAt > 0)
		{
			int iOrder = Compare(&this->List[iAt - 1], &Moving, iField);
			iOrder = bDown ? -iOrder : iOrder;
			if(iField == TASKFIELD_ID && bDown)
			{
				iOrder = CompareNumbers(Moving.Info.uId, this->List[iAt - 1].Info.uId);
			}
			else if(!iOrder)
			{
				iOrder = CompareNumbers(this->List[iAt - 1].Info.uId, Moving.Info.uId);
			}
			if(iOrder <= 0)
			{
				break;
			}
			this->List[iAt] = this->List[iAt - 1];
			iAt--;
		}
		this->List[iAt] = Moving;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//An application without windows has a console of its own, or shares the one of the application that started it.
bool Tasks::BringToFront(const TASK *pTask)
{
	return pTask->uWindow ? Desktop::Activate(pTask->uWindow) : ShowProcess(pTask->Info.uId);
}

bool Tasks::End(const TASK *pTask)
{
	return !pTask->bSystem && KillProcess(pTask->Info.uId);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
