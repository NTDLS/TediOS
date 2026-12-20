////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _REPAIRRUN_CPP_
#define _REPAIRRUN_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/Application/API.h"

#include "RepairRun.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_TIMES	3	//After this many repairs of the same problem, leave it.

//Results of Round().
enum {
	ROUND_NOTHING = 0,	//Nothing was repaired.
	ROUND_AGAIN,
	ROUND_STOP
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

RepairRun::RepairRun(DiskChecker *pChecker, RepairGuide *pGuide)
{
	this->pChecker = pChecker;
	this->pGuide = pGuide;
	this->uRepaired = 0;
	this->uKnown = 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint RepairRun::Repaired(void)
{
	return this->uRepaired;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool RepairRun::Run(void)
{
	while(true)
	{
		const uint uRepairedBefore = this->uRepaired;
		const uint uRound = this->Round();
		if(uRound == ROUND_NOTHING || (uRound == ROUND_STOP && this->uRepaired == uRepairedBefore))
		{
			return true;
		}
		this->pChecker->CheckAgain();
		if(!this->pGuide->Check())
		{
			return false;
		}
		if(uRound == ROUND_STOP)
		{
			return true;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Goes through the problems of one check. The lost blocks are last: the other repairs make more of them.
uint RepairRun::Round(void)
{
	const uint uRepairedBefore = this->uRepaired;
	uint uLost = this->pChecker->DescribedProblems();

	for(uint uProblem = 0; uProblem < this->pChecker->DescribedProblems(); uProblem++)
	{
		if(this->pChecker->GetProblem(uProblem)->uKind == PROBLEM_LOST)
		{
			uLost = uProblem;
			continue;
		}
		const uint uResult = this->FixOne(uProblem);
		if(uResult != ROUND_NOTHING)
		{
			return uResult;
		}
	}

	if(this->uRepaired != uRepairedBefore)
	{
		return ROUND_AGAIN;
	}
	if(uLost < this->pChecker->DescribedProblems() && this->CanFixLost())
	{
		const uint uResult = this->FixOne(uLost);
		return (uResult == ROUND_NOTHING && this->uRepaired != uRepairedBefore) ? (uint)ROUND_AGAIN : uResult;
	}
	return ROUND_NOTHING;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//ROUND_NOTHING: go on with the next problem.
uint RepairRun::FixOne(uint uProblem)
{
	const char *sText = this->pChecker->GetProblem(uProblem)->sText;
	if(!this->pChecker->FixText(uProblem) || this->IsSkipped(sText))
	{
		return ROUND_NOTHING;
	}

	const uint uAnswer = this->pGuide->Ask(uProblem);
	if(uAnswer == ANSWER_STOP)
	{
		return ROUND_STOP;
	}
	if(uAnswer == ANSWER_SKIP)
	{
		this->Remember(sText, MAX_TIMES);
		return ROUND_NOTHING;
	}

	this->Remember(sText, 1);
	switch(this->pChecker->Fix(uProblem, uAnswer == ANSWER_SAVE))
	{
		case FIX_DONE:
			this->uRepaired++;
			return ROUND_NOTHING;
		case FIX_CHECK_AGAIN:
			this->uRepaired++;
			return ROUND_AGAIN;
		case FIX_CHANGED:
			return ROUND_AGAIN;
	}
	//With a file open, the other repairs fail too. Otherwise check again: a part of it can have been changed.
	const bool bInUse = (FileSystem::LastError() == SFSERROR_IN_USE);
	this->Remember(sText, MAX_TIMES);
	this->pGuide->ShowError(uProblem, this->pChecker->FixError());
	return bInUse ? ROUND_STOP : ROUND_AGAIN;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Lost blocks can belong to a directory that was not repaired, so leave them as they are then.
bool RepairRun::CanFixLost(void)
{
	if(this->pChecker->ProblemCount() > this->pChecker->DescribedProblems())
	{
		return false;
	}
	for(uint uProblem = 0; uProblem < this->pChecker->DescribedProblems(); uProblem++)
	{
		const CHECKPROBLEM *pProblem = this->pChecker->GetProblem(uProblem);
		if(pProblem->uKind == PROBLEM_CHAIN || pProblem->uKind == PROBLEM_CROSSED
			|| (pProblem->uKind == PROBLEM_BAD_BLOCK && pProblem->uArea == CHECKAREA_DIRECTORIES))
		{
			return false;
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint HashText(const char *sText)
{
	uint uHash = 5381;
	while(*sText)
	{
		uHash = uHash * 33 + (uchar)*sText++;
	}
	return uHash;
}

bool RepairRun::IsSkipped(const char *sText)
{
	const uint uHash = HashText(sText);
	for(uint uIndex = 0; uIndex < this->uKnown; uIndex++)
	{
		if(this->Known[uIndex].uHash == uHash)
		{
			return this->Known[uIndex].uTimes >= MAX_TIMES;
		}
	}
	return false;
}

void RepairRun::Remember(const char *sText, uint uTimes)
{
	const uint uHash = HashText(sText);
	for(uint uIndex = 0; uIndex < this->uKnown; uIndex++)
	{
		if(this->Known[uIndex].uHash == uHash)
		{
			this->Known[uIndex].uTimes += uTimes;
			return;
		}
	}

	//When it is full, forget the oldest.
	if(this->uKnown == REPAIRRUN_MAX_KNOWN)
	{
		memmove(&this->Known[0], &this->Known[1], sizeof(this->Known[0]) * --this->uKnown);
	}
	this->Known[this->uKnown].uHash = uHash;
	this->Known[this->uKnown++].uTimes = uTimes;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
