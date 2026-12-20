////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DEFRAGRUN_CPP_
#define _DEFRAGRUN_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/Application/API.h"

#include "DefragRun.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define WORK_TIME		50		//Milliseconds. After that other applications get a turn, also with a slow disk.
#define OPEN_WAIT		100		//Milliseconds, between looking if a file is still open.
#define OPEN_WAITS		30		//Most applications close their files soon.
#define MAX_RESTARTS	100		//After other applications wrote to the disk.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

DefragRun::DefragRun(DiskChecker *pChecker, Optimizer *pOptimizer, DefragGuide *pGuide)
{
	this->pChecker = pChecker;
	this->pOptimizer = pOptimizer;
	this->pGuide = pGuide;
	this->sError = "";
}

const char *DefragRun::ErrorText(void)
{
	return this->sError;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool DefragRun::StartOptimizer(uint uMethod)
{
	if(!this->pOptimizer->Start(this->pChecker, uMethod))
	{
		this->sError = this->pOptimizer->ErrorText();
		return false;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint DefragRun::Check(uint uMethod)
{
	this->pChecker->CheckAgain();
	uint uResult;
	while((uResult = this->pChecker->Step()) == CHECK_MORE || uResult == CHECK_RESTARTED)
	{
		if(!this->pGuide->OnChecking(uResult == CHECK_RESTARTED))
		{
			return RUN_STOPPED;
		}
	}
	if(uResult == CHECK_FAILED)
	{
		this->sError = this->pChecker->ErrorText();
		return RUN_FAILED;
	}
	if(this->pChecker->ProblemCount())
	{
		return RUN_PROBLEMS;
	}
	return this->StartOptimizer(uMethod) ? RUN_DONE : RUN_FAILED;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint DefragRun::Run(uint uMethod)
{
	if(!this->StartOptimizer(uMethod)) //The method can be another one than that of Check().
	{
		return RUN_FAILED;
	}

	uint uRestarts = 0;
	uint uWaits = 0;
	uint uWorkStart = GetTickCount();
	while(true)
	{
		const uint uStep = this->pOptimizer->Step();
		if(!this->pGuide->OnStep())
		{
			return RUN_STOPPED;
		}

		switch(uStep)
		{
			case STEP_MORE:
				uWaits = 0;
				if(GetTickCount() - uWorkStart > WORK_TIME)
				{
					Sleep(1);
					uWorkStart = GetTickCount();
				}
				break;
			case STEP_DONE:
				return this->Check(uMethod); //Also to see how the disk is now.
			case STEP_CHANGED:
			{
				if(++uRestarts > MAX_RESTARTS)
				{
					this->sError = "Other applications keep changing the disk";
					return RUN_FAILED;
				}
				const uint uResult = this->Check(uMethod);
				if(uResult != RUN_DONE)
				{
					return uResult;
				}
				break;
			}
			case STEP_IN_USE:
				if(++uWaits < OPEN_WAITS)
				{
					Sleep(OPEN_WAIT);
				}
				else if(this->pGuide->OnFilesOpen())
				{
					uWaits = 0;
				}
				else{
					return RUN_STOPPED;
				}
				break;
			case STEP_FAILED:
				this->sError = this->pOptimizer->ErrorText();
				return RUN_FAILED;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
