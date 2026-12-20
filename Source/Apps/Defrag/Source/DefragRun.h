////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DEFRAGRUN_H_
#define _DEFRAGRUN_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    One optimization from start to end: checks the disk, lets Optimizer move the files, and checks the disk again at the end. When
        another application writes to the disk meanwhile, it checks and goes on from there. What the user sees of it is behind DefragGuide.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Types.H"

#include "Optimizer.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class DefragGuide {
public:
	virtual ~DefragGuide(void) {}

	//These return false to stop.
	virtual bool OnChecking(bool bWaiting) = 0;	//During a check. bWaiting: another application is writing.
	virtual bool OnStep(void) = 0;				//After each step of the optimizer.
	virtual bool OnFilesOpen(void) = 0;			//An application keeps a file on the disk open. True tries again.
};

//Results.
enum {
	RUN_DONE = 0,
	RUN_STOPPED,		//By the user.
	RUN_PROBLEMS,		//The disk has problems: ScanDisk must repair them first.
	RUN_FAILED			//See ErrorText().
};

class DefragRun {
public:
	DefragRun(DiskChecker *pChecker, Optimizer *pOptimizer, DefragGuide *pGuide);

	uint Check(uint uMethod);	//Checks the disk and starts the optimizer, so that it can be asked how the disk is. RUN_*
	uint Run(uint uMethod);		//After Check().
	const char *ErrorText(void);

private:
	bool StartOptimizer(uint uMethod);

	DiskChecker *pChecker;
	Optimizer *pOptimizer;
	DefragGuide *pGuide;
	const char *sError;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
