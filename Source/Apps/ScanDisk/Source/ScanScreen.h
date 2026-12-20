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

#include "DiskChecker.h"
#include "RepairRun.h"
#include "SurfaceScan.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SCANSCREEN_MAX_BUTTONS	5

class ScanScreen : public RepairGuide {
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
	uint ShowBox(const char *sTitle, const char *sText, const char *sMore);
	void ShowDetails(void);

	void DrawBackground(const char *sTitle);
	void DrawText(ushort uY, uchar uColor, const char *sText);
	void DrawAreas(void);
	void DrawProgress(void);
	void DrawProgress(uint uPercent);
	uint DrawDetails(uint uTop, uint uRows);
	uint DrawWrapped(const char *sText, uint uLine, uint uTop, uint uRows);
	static uint CutLine(const char **sText, uint uMax, char *sLine);

	void ClearButtons(void);
	void AddButton(const char *sText);
	void DrawButtons(void);
	uint HandleKey(const KEYPRESS *pKey);
	uint WaitForButton(void);
	bool WaitForKey(KEYPRESS *pOut);

	DiskChecker *pChecker;
	bool bFixAll;				//Do not ask about each problem any more.
	uint uRepaired;				//Since the start.
	uint uBlocksPerCell;		//Of the map of the surface scan.

	ushort uWidth;
	ushort uHeight;

	const char *sButtons[SCANSCREEN_MAX_BUTTONS];
	uint uButtons;
	uint uSelected;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
