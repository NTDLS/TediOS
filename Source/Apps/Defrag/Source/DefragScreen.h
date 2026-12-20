////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DEFRAGSCREEN_H_
#define _DEFRAGSCREEN_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The full screen of Defrag, in text mode, like that of MS-DOS 6: a map of the whole disk in which the blocks move, the status and
        the legend below it, and boxes for the questions.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Types.H"
#include "../../../Common/TextUI/TextScreen.h"

#include "DefragRun.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class DefragScreen : public TextScreen, public DefragGuide {
public:
	DefragScreen(DiskChecker *pChecker, Optimizer *pOptimizer);
	~DefragScreen(void);

	uint Run(uint uMethod);	//After Start() of the checker, until the user leaves. RUN_*
	const char *ErrorText(void);

	bool OnChecking(bool bWaiting);
	bool OnStep(void);
	bool OnFilesOpen(void);

private:
	uint Optimize(void);
	uint AskStart(void);
	void AskMethod(void);
	void ShowEnd(uint uResult);

	bool IsStopped(void);
	void DrawAll(void);
	void DrawStatus(const char *sStatus);
	void DrawMap(void);
	void DrawCell(uint uCell, uchar cMark);
	void MarkCells(uint uBlock, uint uCount, uchar cMark);

	DiskChecker *pChecker;
	Optimizer *pOptimizer;
	DefragRun Runner;

	uint uMethod;
	uint uColumns;			//Of the map.
	uint uRows;
	uint uBlocksPerCell;
	uchar *pCells;			//What each cell displays now, 0 if it has to be drawn again.
	bool bStarted;			//With moving.
	bool bDone;
	uint uStartTime;
	uint uDrawTime;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
