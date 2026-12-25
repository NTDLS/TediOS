////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILETOOLS_DISKPROPERTIESFORM_CPP_
#define _FILETOOLS_DISKPROPERTIESFORM_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The form with the properties of a disk, see DiskPropertiesForm.h.

    The thread and the form share a DISKFACTS on the heap. The one that is done with it last frees it, so that the form can close at once.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"
#include "../SFSFormat.H"
#include "../DiskTools/BlockMap.h"
#include "../DiskTools/PhysicalDisks.h"

#include "DiskPropertiesForm.h"
#include "FilePaths.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define FORM_WIDTH			520
#define CHART_HEIGHT		132
#define LIST_HEIGHT			300
#define NAME_WIDTH			150
#define UPDATE_TIME			250
#define FILES_PER_READ		16
#define PIE_SAMPLES			4		//In each direction, for smooth edges.
#define PIE_PI				3.14159265f

struct DISKFACTS {
	volatile uint uUsers;		//The form and the thread.
	volatile uint uStop;
	char sRoot[4];
	bool bHasMap;				//It has a block map: a hard disk with the file system of TediOS.

	SUPERBLOCK Super;			//When bSuper is true.
	volatile bool bSuper;
	volatile uint uChecked;		//Blocks.
	volatile uint uFree;
	volatile uint uBad;
	volatile uint uReserved;
	volatile uint uLongestFree;	//Free blocks next to each other.
	volatile uint uBreaks;		//Blocks of a file that are not followed by the next one of it.
	volatile uint uLinks;
	volatile bool bMapDone;

	volatile ui64 uFiles;
	volatile ui64 uDirectories;
	volatile ui64 uBytes;
	volatile bool bFilesDone;
	Mutex Lock;					//For the largest file:
	char sLargest[APPLICATION_MAX_PATH];
	ui64 uLargest;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The thread:

static void ReleaseFacts(DISKFACTS *pFacts)
{
	if(AtomicAdd(&pFacts->uUsers, (uint)-1) == 1)
	{
		free(pFacts);
	}
}

static void ReadMap(DISKFACTS *pFacts)
{
	byte *pBlock = (byte *)malloc(SFS_MAX_BLOCK_SIZE);
	if(!pBlock)
	{
		return;
	}
	const bool bRead = FileSystem::ReadBlocks(pFacts->sRoot, 0, 1, pBlock);
	memcpy(&pFacts->Super, pBlock, sizeof(SUPERBLOCK));
	free(pBlock);
	if(!bRead || strncmp(pFacts->Super.sSignature, SFS_SIGNATURE, sizeof(pFacts->Super.sSignature)) != 0
		|| pFacts->Super.uChecksum != SuperBlockChecksum(&pFacts->Super))
	{
		return;
	}
	pFacts->bSuper = true;

	BlockMap *pMap = new BlockMap();
	const uint uTotal = pFacts->Super.uTotalBlocks;
	if(pMap->Open(pFacts->sRoot, &pFacts->Super))
	{
		uint uRun = 0;
		for(uint uBlock = 0; uBlock < uTotal && !pMap->Failed(); uBlock++)
		{
			if((uBlock & 0xFFFF) == 0)
			{
				pFacts->uChecked = uBlock;
				if(pFacts->uStop)
				{
					break;
				}
			}
			const uint uValue = pMap->Get(uBlock);
			if(uValue == SFSMAP_FREE)
			{
				pFacts->uFree++;
				uRun++;
				pFacts->uLongestFree = (uRun > pFacts->uLongestFree) ? uRun : pFacts->uLongestFree;
				continue;
			}
			uRun = 0;
			if(uValue == SFSMAP_BAD)
			{
				pFacts->uBad++;
			}
			else if(uValue == SFSMAP_RESERVED)
			{
				pFacts->uReserved++;
			}
			else if(uValue != SFSMAP_END)
			{
				pFacts->uLinks++;
				pFacts->uBreaks += (uValue != uBlock + 1) ? 1 : 0;
			}
		}
		pFacts->bMapDone = !pFacts->uStop && !pMap->Failed();
	}
	delete pMap;
}

//Every directory of the disk, without a function that calls itself: the ones to read are in a list.
static void CountFiles(DISKFACTS *pFacts)
{
	SYSFILEINFO *pFiles = (SYSFILEINFO *)malloc(FILES_PER_READ * sizeof(SYSFILEINFO));
	char **sTodo = NULL;
	uint uTodo = 0;
	uint uSpace = 0;
	char *sDirectory = DuplicateText(pFacts->sRoot);
	while(pFiles && sDirectory && !pFacts->uStop)
	{
		uint uPosition = 0;
		uint uCount;
		while(!pFacts->uStop && (uCount = FileSystem::ReadDirectory(sDirectory, &uPosition, pFiles, FILES_PER_READ)) != 0 && uCount != FILE_ERROR)
		{
			for(uint uFile = 0; uFile < uCount; uFile++)
			{
				const SYSFILEINFO *pInfo = &pFiles[uFile];
				char sPath[APPLICATION_MAX_PATH];
				FilePaths::Join(sPath, sDirectory, pInfo->sName);
				if(pInfo->uAttributes & FILEATTRIB_DIRECTORY)
				{
					pFacts->uDirectories++;
					if(uTodo >= uSpace)
					{
						char **sNew = (char **)realloc(sTodo, (uSpace + 64) * sizeof(char *));
						if(!sNew)
						{
							continue;
						}
						sTodo = sNew;
						uSpace += 64;
					}
					char *sCopy = DuplicateText(sPath);
					if(sCopy)
					{
						sTodo[uTodo++] = sCopy;
					}
					continue;
				}
				pFacts->uFiles++;
				pFacts->uBytes += pInfo->uSize;
				if(pInfo->uSize > pFacts->uLargest)
				{
					MutexGuard Guard(&pFacts->Lock);
					strcpy(pFacts->sLargest, sPath);
					pFacts->uLargest = pInfo->uSize;
				}
			}
		}
		free(sDirectory);
		sDirectory = uTodo ? sTodo[--uTodo] : NULL;
	}
	free(sDirectory);
	while(uTodo)
	{
		free(sTodo[--uTodo]);
	}
	free(sTodo);
	free(pFiles);
	pFacts->bFilesDone = !pFacts->uStop;
}

static int FactsThread(void *pArgument)
{
	DISKFACTS *pFacts = (DISKFACTS *)pArgument;
	CountFiles(pFacts);
	if(pFacts->bHasMap && !pFacts->uStop)
	{
		ReadMap(pFacts);
	}
	ReleaseFacts(pFacts);
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The chart:

static uint Percent(ui64 uPart, ui64 uAll)
{
	return uAll ? (uint)((uPart * 100 + uAll / 2) / uAll) : 0;
}

UsageChart::UsageChart(void)
{
	this->uUsed = 0;
	this->uCapacity = 0;
}

void UsageChart::SetUsage(ui64 uNewUsed, ui64 uNewCapacity)
{
	if(uNewUsed != this->uUsed || uNewCapacity != this->uCapacity)
	{
		this->uUsed = uNewUsed;
		this->uCapacity = uNewCapacity;
		this->Invalidate();
	}
}

//From 0 to 2 pi, by the formula of Bhaskara: right to two thousandths, much less than a pixel here.
static float Sine(float fAngle)
{
	if(fAngle > PIE_PI)
	{
		return -Sine(fAngle - PIE_PI);
	}
	const float fPart = fAngle * (PIE_PI - fAngle);
	return 16.0f * fPart / (5.0f * PIE_PI * PIE_PI - 4.0f * fPart);
}

//Clockwise from the top. Is this point, from the center, in the part up to the angle?
static bool InSlice(float fX, float fY, float fSine, float fCosine, bool bLarge)
{
	const bool bRight = fX >= 0.0f;							//Less than half a circle after the top.
	const bool bBefore = fSine * fY + fCosine * fX <= 0.0f;	//Less than half a circle before the end.
	return bLarge ? (bRight || bBefore) : (bRight && bBefore);
}

void UsageChart::PaintLegend(Painter *pPainter, int iY, uint uColor, const char *sName, ui64 uBytes)
{
	char sText[64];
	char sSize[24];
	const int iX = this->iHeight + 24;
	const int iBox = 12;
	pPainter->FillRect(iX, iY + (Painter::LineHeight() - iBox) / 2, iBox, iBox, uColor);
	pPainter->DrawText(iX + 20, iY, sName, COLOR_TEXT);
	FileSizeText(sSize, sizeof(sSize), uBytes);
	snprintf(sText, sizeof(sText), "%s, %u%%", sSize, Percent(uBytes, this->uCapacity));
	pPainter->DrawText(iX + 90, iY, sText, COLOR_TEXT);
}

void UsageChart::OnPaint(Painter *pPainter)
{
	Control::OnPaint(pPainter);
	const uint uUsedColor = COLOR_SELECT;
	const uint uFreeColor = COLOR_SELECT_DIM;
	const float fShare = this->uCapacity ? (float)(this->uUsed / 1024) / (float)(this->uCapacity / 1024 + 1) : 0.0f;
	const float fAngle = ((fShare > 1.0f) ? 1.0f : fShare) * 2.0f * PIE_PI;
	const float fSine = Sine(fAngle);
	const float fCosine = Sine((fAngle < 1.5f * PIE_PI) ? fAngle + 0.5f * PIE_PI : fAngle - 1.5f * PIE_PI);
	const int iSize = this->iHeight - 8;
	const float fRadius = iSize / 2.0f;
	for(int iY = 0; iY < iSize; iY++)
	{
		for(int iX = 0; iX < iSize; iX++)
		{
			int iIn = 0;
			int iUsed = 0;
			for(int iSample = 0; iSample < PIE_SAMPLES * PIE_SAMPLES; iSample++)
			{
				const float fX = iX + ((iSample % PIE_SAMPLES) + 0.5f) / PIE_SAMPLES - fRadius;
				const float fY = iY + ((iSample / PIE_SAMPLES) + 0.5f) / PIE_SAMPLES - fRadius;
				if(fX * fX + fY * fY <= fRadius * fRadius)
				{
					iIn++;
					iUsed += InSlice(fX, fY, fSine, fCosine, fAngle > PIE_PI) ? 1 : 0;
				}
			}
			if(iIn)
			{
				pPainter->BlendPixel(iX + 4, iY + 4, uFreeColor, iIn * 255 / (PIE_SAMPLES * PIE_SAMPLES));
				pPainter->BlendPixel(iX + 4, iY + 4, uUsedColor, iUsed * 255 / (PIE_SAMPLES * PIE_SAMPLES));
			}
		}
	}

	char sText[64];
	char sSize[24];
	const int iLine = Painter::LineHeight() + 8;
	const int iTop = (this->iHeight - 3 * iLine) / 2 + 4;
	this->PaintLegend(pPainter, iTop, uUsedColor, "Used", this->uUsed);
	this->PaintLegend(pPainter, iTop + iLine, uFreeColor, "Free", this->uCapacity - this->uUsed);
	FileSizeText(sSize, sizeof(sSize), this->uCapacity);
	snprintf(sText, sizeof(sText), "%s", sSize);
	pPainter->DrawText(this->iHeight + 44, iTop + 2 * iLine, "Capacity", COLOR_TEXT);
	pPainter->DrawText(this->iHeight + 114, iTop + 2 * iLine, sText, COLOR_TEXT);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The form:

static const char *TypeOf(const SYSDISKINFO *pDisk)
{
	switch(pDisk->uType)
	{
		case DISKTYPE_HARD: return "Disk";
		case DISKTYPE_CD: return "CD";
		case DISKTYPE_BOOT: return "Boot disk, in memory";
		case DISKTYPE_SERVED: return "Drive of another system";
	}
	return "Unknown";
}

DiskPropertiesForm::DiskPropertiesForm(const SYSDISKINFO *pInfo)
{
	char sText[80];
	this->Disk = *pInfo;
	this->pFacts = NULL;
	snprintf(sText, sizeof(sText), "Properties of disk %c:", pInfo->cLetter);
	this->SetText(sText);
	this->SetBorderStyle(FORMBORDER_FIXED);
	this->SetCanMinimize(false);
	this->SetCanMaximize(false);
	this->SetShowInTaskbar(false);

	//A disk with an unknown size has no chart.
	const int iChart = pInfo->uCapacity ? CHART_HEIGHT : 0;
	this->SetClientSize(FORM_WIDTH, 12 + iChart + LIST_HEIGHT + 48);
	this->Usage.SetBounds(12, 8, FORM_WIDTH - 24, CHART_HEIGHT);
	this->Usage.SetVisible(iChart > 0);
	this->Usage.SetUsage(pInfo->uCapacity - pInfo->uFree, pInfo->uCapacity);
	this->Facts.SetBounds(12, 12 + iChart, FORM_WIDTH - 24, LIST_HEIGHT);
	(void)this->Facts.AddColumn("Property", NAME_WIDTH);
	(void)this->Facts.AddColumn("Value", 0);
	this->CloseButton.SetText("Close");
	this->CloseButton.SetLocation(FORM_WIDTH - 12 - this->CloseButton.Width(), 12 + iChart + LIST_HEIGHT + 12);
	this->CloseButton.Click.Add(this, &DiskPropertiesForm::OnClose);
	this->Add(&this->Usage);
	this->Add(&this->Facts);
	this->Add(&this->CloseButton);
	this->SetCancelButton(&this->CloseButton);
	this->Clock.SetInterval(UPDATE_TIME);
	this->Clock.Tick.Add(this, &DiskPropertiesForm::OnTimer);

	this->Set("Type", TypeOf(pInfo));
	if(pInfo->sName[0])
	{
		this->Set("Name", pInfo->sName);
	}
	if(pInfo->uCapacity)
	{
		this->SetBytes("Capacity", pInfo->uCapacity);
		this->SetBytes("Used", pInfo->uCapacity - pInfo->uFree);
		this->SetBytes("Free", pInfo->uFree);
	}
	this->Set("Can be changed", pInfo->bReadOnly ? "No, read-only" : "Yes");
	this->Set("TediOS started from it", (FileSystem::GetBootDisk() == pInfo->cLetter) ? "Yes" : "No");
	this->AddDrive();

	//Not a drive of another system: reading all of its directories can take very long there.
	if(pInfo->uType != DISKTYPE_SERVED)
	{
		this->pFacts = (DISKFACTS *)calloc(1, sizeof(DISKFACTS));
	}
	if(this->pFacts)
	{
		uint uId;
		this->pFacts->uUsers = 2;
		this->pFacts->bHasMap = pInfo->uType == DISKTYPE_HARD;
		snprintf(this->pFacts->sRoot, sizeof(this->pFacts->sRoot), "%c:\\", pInfo->cLetter);
		this->Update();
		if(CreateThread(FactsThread, this->pFacts, &uId))
		{
			this->Clock.Start();
		}
		else{
			this->pFacts->uUsers = 1;
		}
	}
}

DiskPropertiesForm::~DiskPropertiesForm(void)
{
	this->Clock.Stop();
	if(this->pFacts)
	{
		(void)AtomicSwap(&this->pFacts->uStop, 1);
		ReleaseFacts(this->pFacts);
	}
}

void DiskPropertiesForm::Show(Form *pOwner, char cLetter)
{
	SYSDISKINFO Info;
	const char sRoot[4] = { cLetter, ':', '\\', '\0' };
	if(!FilePaths::GetDisk(sRoot, &Info))
	{
		MessageBox::Show(pOwner, "This disk is not there any more.", "Properties", MB_OK, ICON_ERROR);
		return;
	}
	DiskPropertiesForm *pForm = new DiskPropertiesForm(&Info);
	(void)pForm->ShowDialog(pOwner);
	delete pForm;
}

void DiskPropertiesForm::AddDrive(void)
{
	if(this->Disk.uType != DISKTYPE_HARD)
	{
		return;
	}
	char sText[80];
	PHYSICALDISK *pDisks = (PHYSICALDISK *)calloc(PHYSICALDISK_MAX, sizeof(PHYSICALDISK));
	const uint uCount = pDisks ? PhysicalDisks::List(pDisks, PHYSICALDISK_MAX) : 0;
	for(uint uDisk = 0; uDisk < uCount && uDisk < PHYSICALDISK_MAX; uDisk++)
	{
		const PHYSICALDISK *pDrive = &pDisks[uDisk];
		if(pDrive->cLetter != this->Disk.cLetter)
		{
			continue;
		}
		snprintf(sText, sizeof(sText), "%s", pDrive->Info.sModel);
		Trim(sText);
		this->Set("Drive", sText[0] ? sText : "Unknown");
		snprintf(sText, sizeof(sText), "%s", pDrive->Info.sSerialNumber);
		Trim(sText);
		if(sText[0])
		{
			this->Set("Serial number", sText);
		}
		snprintf(sText, sizeof(sText), "%s", pDrive->Info.sFirmwareRev);
		Trim(sText);
		if(sText[0])
		{
			this->Set("Firmware", sText);
		}
		this->SetBytes("Size of the drive", pDrive->Info.uCapacity);
		snprintf(sText, sizeof(sText), " of %u bytes", pDrive->Info.uBytesPerSector);
		this->SetCount("Sectors", pDrive->Info.uSectors, sText);
		if(pDrive->uChannel == SFS_BIOS_CHANNEL)
		{
			this->Set("Connected to", "The BIOS");
		}
		else{
			snprintf(sText, sizeof(sText), "Channel %u, disk %u", pDrive->uChannel, pDrive->uDisk);
			this->Set("Connected to", sText);
		}
	}
	free(pDisks);

	SYSIOCACHEINFO Cache;
	FileSystem::GetCache(&Cache);
	const bool bCached = Cache.Settings.bEnabled && IndexOf(Cache.Settings.sExclude, this->Disk.cLetter) < 0;
	this->Set("Write cache", bCached ? "On" : "Off");
}

void DiskPropertiesForm::Set(const char *sName, const char *sValue)
{
	int iRow = 0;
	while(iRow < this->Facts.RowCount() && strcmp(this->Facts.Cell(iRow, 0), sName) != 0)
	{
		iRow++;
	}
	if(iRow >= this->Facts.RowCount())
	{
		this->Facts.SetRowCount(iRow + 1);
		this->Facts.SetCell(iRow, 0, sName);
	}
	this->Facts.SetCell(iRow, 1, sValue);
}

//"1,234,567"
static void NumberText(char *sOut, uint uSize, ui64 uNumber)
{
	char sDigits[32];
	uint uAt = sizeof(sDigits) - 1;
	sDigits[uAt] = '\0';
	uint uDigits = 0;
	do
	{
		if(uDigits && uDigits % 3 == 0)
		{
			sDigits[--uAt] = ',';
		}
		sDigits[--uAt] = (char)('0' + uNumber % 10);
		uNumber /= 10;
		uDigits++;
	}while(uNumber);
	snprintf(sOut, uSize, "%s", sDigits + uAt);
}

void DiskPropertiesForm::SetCount(const char *sName, ui64 uCount, const char *sEnd)
{
	char sNumber[32];
	char sText[96];
	NumberText(sNumber, sizeof(sNumber), uCount);
	snprintf(sText, sizeof(sText), "%s%s", sNumber, sEnd);
	this->Set(sName, sText);
}

void DiskPropertiesForm::SetBytes(const char *sName, ui64 uBytes)
{
	char sSize[24];
	char sNumber[32];
	char sText[80];
	FileSizeText(sSize, sizeof(sSize), uBytes);
	NumberText(sNumber, sizeof(sNumber), uBytes);
	snprintf(sText, sizeof(sText), (uBytes < 10240) ? "%s bytes" : "%s bytes (%s)", sNumber, sSize);
	this->Set(sName, sText);
}

void DiskPropertiesForm::Update(void)
{
	DISKFACTS *pNow = this->pFacts;
	const char *sMore = pNow->bFilesDone ? "" : ", counting...";
	char sText[APPLICATION_MAX_PATH + 48];
	this->SetCount("Files", pNow->uFiles, sMore);
	this->SetCount("Directories", pNow->uDirectories, sMore);
	this->SetBytes("Size of all files", pNow->uBytes);
	{
		MutexGuard Guard(&pNow->Lock);
		if(pNow->sLargest[0])
		{
			char sSize[24];
			FileSizeText(sSize, sizeof(sSize), pNow->uLargest);
			snprintf(sText, sizeof(sText), "%s, %s", sSize, pNow->sLargest);
			this->Set("Largest file", sText);
		}
	}
	if(!pNow->bSuper)
	{
		return;
	}
	const SUPERBLOCK *pSuper = &pNow->Super;
	const uint uBlockSize = pSuper->uBlockSize;
	snprintf(sText, sizeof(sText), "Simple File System, version %u", (uint)pSuper->uVersion);
	this->Set("File system", sText);
	snprintf(sText, sizeof(sText), "%08X", pSuper->uUID);
	this->Set("Number of the disk", sText);
	this->SetBytes("Size of a block", uBlockSize);
	this->SetCount("Blocks", pSuper->uTotalBlocks);
	this->SetBytes("Block map", (ui64)pSuper->uMapBlocks * uBlockSize);
	if(!pNow->bMapDone)
	{
		snprintf(sText, sizeof(sText), "Reading the block map, %u%%...", Percent(pNow->uChecked, pSuper->uTotalBlocks));
		this->Set("Free blocks", sText);
		return;
	}
	this->SetCount("Free blocks", pNow->uFree);
	this->SetCount("Used blocks", pSuper->uTotalBlocks - pNow->uFree - pNow->uReserved - pNow->uBad);
	this->SetCount("Reserved blocks", pNow->uReserved);
	this->SetCount("Bad blocks", pNow->uBad);
	this->SetBytes("Largest free piece", (ui64)pNow->uLongestFree * uBlockSize);
	const uint uTenths = pNow->uLinks ? (uint)((ui64)pNow->uBreaks * 1000 / pNow->uLinks) : 0;
	snprintf(sText, sizeof(sText), "%u.%u%%, files continue in another place %u times", uTenths / 10, uTenths % 10, pNow->uBreaks);
	this->Set("Fragmentation", sText);
}

void DiskPropertiesForm::OnTimer(Component *pSender)
{
	SYSDISKINFO Info;
	const char sRoot[4] = { this->Disk.cLetter, ':', '\\', '\0' };
	if(FilePaths::GetDisk(sRoot, &Info) && Info.uCapacity)
	{
		this->Usage.SetUsage(Info.uCapacity - Info.uFree, Info.uCapacity);
		this->SetBytes("Used", Info.uCapacity - Info.uFree);
		this->SetBytes("Free", Info.uFree);
	}
	this->Update();
}

void DiskPropertiesForm::OnClose(Component *pSender)
{
	this->Close();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
