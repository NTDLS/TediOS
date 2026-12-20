////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _REPAIRRUN_H_
#define _REPAIRRUN_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Repairs the problems that a DiskChecker found, and checks again until nothing is left. Who decides about each problem, the user or
        an option, is behind RepairGuide.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Types.H"

#include "../../../Common/DiskTools/DiskChecker.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

enum {
	ANSWER_SKIP = 0,
	ANSWER_FIX,		//Lost blocks become free.
	ANSWER_SAVE,	//The same, but lost blocks become files.
	ANSWER_STOP
};

class RepairGuide {
public:
	virtual ~RepairGuide(void) {}
	virtual uint Ask(uint uProblem) = 0;							//ANSWER_*
	virtual void ShowError(uint uProblem, const char *sError) = 0;
	virtual bool Check(void) = 0;									//Calls Step() until it is done. False if it was stopped or failed.
};

#define REPAIRRUN_MAX_KNOWN		1024

class RepairRun {
public:
	RepairRun(DiskChecker *pChecker, RepairGuide *pGuide);

	bool Run(void);		//After a check. False if the last check was stopped or failed.
	uint Repaired(void);

private:
	uint Round(void);
	uint FixOne(uint uProblem);
	bool CanFixLost(void);
	bool IsSkipped(const char *sText);
	void Remember(const char *sText, uint uTimes);

	DiskChecker *pChecker;
	RepairGuide *pGuide;
	uint uRepaired;

	//Problems that were skipped, or repaired but come back. Not asked about again.
	struct {
		uint uHash;
		uint uTimes;
	} Known[REPAIRRUN_MAX_KNOWN];
	uint uKnown;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
