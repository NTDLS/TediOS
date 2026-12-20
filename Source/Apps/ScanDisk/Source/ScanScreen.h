////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SCANSCREEN_H_
#define _SCANSCREEN_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The full screen of ScanDisk, in text mode: the areas with a mark for each that is done, a box for each problem, the map of the
        surface scan, the buttons and the progress.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Types.H"

#include "../../../Common/DiskTools/DiskChecker.h"
#include "../../../Common/TextUI/TextScreen.h"

#include "RepairRun.h"
#include "SurfaceScan.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class ScanScreen : public TextScreen, public RepairGuide {
public:
	ScanScreen(DiskChecker *pChecker);

	bool Run(void);	//After Start() of the checker, until the user leaves. False if the disk could not be checked.

	//Asks if a disk without a letter must get its superblock back. sDisk describes it.
	bool AskRecover(char cDrive, const char *sDisk);

	uint Ask(uint uProblem);
	void ShowError(uint uProblem, const char *sError);
	bool Check(void);

private:
	uint ShowResult(void);
	bool Repair(void);
	bool ScanSurface(void);
	void DrawSurfaceCell(SurfaceScan *pScan, uint uCell, bool bDone);
	void ShowDetails(void);

	void DrawAreas(void);
	void DrawProgress(void);
	uint DrawDetails(uint uTop, uint uRows);
	uint DrawWrapped(const char *sText, uint uLine, uint uTop, uint uRows);

	DiskChecker *pChecker;
	bool bFixAll;				//Do not ask about each problem any more.
	uint uRepaired;				//Since the start.
	uint uBlocksPerCell;		//Of the map of the surface scan.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
