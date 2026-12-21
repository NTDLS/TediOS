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
	bool CountCells(void);
	void CountMove(uint uBlock, uint uCount, int iChange);

	DiskChecker *pChecker;
	Optimizer *pOptimizer;
	DefragRun Runner;

	uint uMethod;
	uint uColumns;			//Of the map.
	uint uRows;
	uint uBlocksPerCell;
	uchar *pCells;			//What each cell displays now, 0 if it has to be drawn again.
	uint *pUsed;			//For each cell, its blocks that are not free. So that drawing does not read the whole map.
	bool *pBad;				//For each cell, whether it has a bad block.
	uint uCountedStarts;	//Optimizer::Starts() when they were counted, 0 if they have not been.
	uint uCountedSize;		//uBlocksPerCell then.
	bool bStarted;			//With moving.
	bool bDone;
	uint uStartTime;
	uint uDrawTime;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
