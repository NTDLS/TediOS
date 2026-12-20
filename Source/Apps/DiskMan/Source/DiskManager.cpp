////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The full screen disk manager. Displays the hard disks, displays the details of one,
        and can format it or wipe it (overwrite it with zeros), after the user confirms.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"

#include "../../../Common/Application/API.h"
#include "Window.h"
#include "DiskManager.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MENU_TOP		5
#define MENU_LEFT		4

typedef struct _tag_Progress_Data {
	ushort uLeft;
	ushort uTop;
	ushort uWidth;
	ushort uHeight;
	ushort uLastStatus;

	ushort uLastX;
	ushort uLastY;
} PROGRESSDATA;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void ProgressCallback(float fPercentComplete, void *pUserData)
{
	PROGRESSDATA *pData = (PROGRESSDATA *)pUserData;

	uint iStatus = (int)((pData->uWidth - 2) * (fPercentComplete / 100.0));
	if(iStatus > pData->uLastStatus)
	{
		Console::GotoXY(pData->uLastX, pData->uLastY);
		Console::PutCh((uchar)178);
		Console::GetXY(&pData->uLastX, &pData->uLastY);
		pData->uLastStatus = iStatus;
	}

	Console::FillLine(pData->uLeft + 1, pData->uLastY + 1, ' ', pData->uWidth - 2);

	Console::GotoXY((pData->uLeft + (pData->uWidth / 2)) - 3, pData->uLastY + 1);
	printf("%.2f%%", fPercentComplete);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void DiskManager::ClearWindow(void)
{
	Console::SetColor(WHITE, BLUE);
	Console::Clear();
	DrawParentWindow("Disk Manager");
	Console::GotoXY(1, 4);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Displays a line at the bottom of the window, and waits for a key.
void DiskManager::Alert(const char *sText, uchar uColor)
{
	Console::ClearLine(1, Console::Height() - 2, Console::Width() - 2);
	Console::GotoXY(3, Console::Height() - 2);
	Console::SetColor(uColor, BLUE);
	Keyboard::Pause(sText);
	Console::SetColor(WHITE, BLUE);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Reads what the user types. CTRL+C is the same as "X", which goes back or exits.
void DiskManager::ReadCommand(void)
{
	if(!Keyboard::GetText(this->sCmd, this->iMaxCmdSize, &this->iCmdSize))
	{
		strcpy(this->sCmd, "X");
	}
	Trim(this->sCmd);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Finds all hard disks, and the drive letters of the formatted ones.
void DiskManager::FindDisks(void)
{
	this->uDiskCount = 0;

	ATAATTACHEDINFO ADI;
	ATADisks::GetADI(&ADI);

	for(ushort uChannel = 0; uChannel < ADI.uChannels; uChannel++)
	{
		for(ushort uDisk = 0; uDisk < ADI.Channel[uChannel].uMaxDisks; uDisk++)
		{
			if(ADI.Channel[uChannel].Disk[uDisk].bPresent && this->uDiskCount < DISKMAN_MAX_DISKS)
			{
				DISKMANDISK *pDisk = &this->Disks[this->uDiskCount++];
				pDisk->uChannel = uChannel;
				pDisk->uDisk = uDisk;
				memcpy(&pDisk->Info, &ADI.Channel[uChannel].Disk[uDisk], sizeof(ATADISKINFO));
				pDisk->cLetter = 0;
			}
		}
	}

	ATADisks::DestroyADI(&ADI);

	char sPath[4] = "C:\\";
	for(char cLetter = 'C'; cLetter <= 'Z'; cLetter++)
	{
		SYSSFSDISKINFO Info;
		sPath[0] = cLetter;
		if(cLetter == BOOT_DISK_LETTER || !FileSystem::GetDisk(sPath, &Info))
		{
			continue;
		}
		for(ushort uIndex = 0; uIndex < this->uDiskCount; uIndex++)
		{
			if(this->Disks[uIndex].uChannel == Info.uChannel && this->Disks[uIndex].uDisk == Info.uDisk)
			{
				this->Disks[uIndex].cLetter = Info.cIdentifier;
			}
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Like "C:  255.94 MB  Virtual HD", or "--" instead of the letter if it is not formatted.
void DiskManager::Describe(const DISKMANDISK *pDisk, char *sOut, int iMaxOut)
{
	char sSize[32];
	FriendlySize(pDisk->Info.uCapacity, sSize, sizeof(sSize), 2);

	char sLetter[4] = "--";
	if(pDisk->cLetter)
	{
		sLetter[0] = pDisk->cLetter;
		sLetter[1] = ':';
	}

	//printf has no widths for text, so add the spaces here to keep the columns straight.
	char sColumns[64];
	memset(sColumns, ' ', sizeof(sColumns));
	memcpy(sColumns, sLetter, strlen(sLetter));
	const int iSize = strlen(sSize) < 12 ? strlen(sSize) : 12;
	memcpy(sColumns + 4 + 12 - iSize, sSize, iSize);
	sColumns[4 + 12 + 2] = '\0';

	snprintf(sOut, iMaxOut, "%s%s", sColumns, pDisk->Info.sModel);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool DiskManager::Run(void)
{
	while(true)
	{
		this->FindDisks();
		this->ClearWindow();

		ushort uY = MENU_TOP;
		char sText[96];

		if(this->uDiskCount == 0)
		{
			printf(MENU_LEFT - 2, uY++, "There are no hard disks.");
		}
		else{
			printf(MENU_LEFT - 2, uY++, "Select a disk:");
			uY++;
			for(ushort uIndex = 0; uIndex < this->uDiskCount; uIndex++)
			{
				this->Describe(&this->Disks[uIndex], sText, sizeof(sText));
				printf(MENU_LEFT, uY++, "%u) %s", uIndex + 1, sText);
			}
			uY++;
			printf(MENU_LEFT, uY++, "A disk with -- is not formatted for SFS.");
		}
		printf(MENU_LEFT, ++uY, "X) Exit");
		printf(MENU_LEFT - 2, uY += 2, "Option: ");

		this->ReadCommand();

		if(strcmpi(this->sCmd, "X") == 0)
		{
			break;
		}

		const int iChoice = IsNumeric(this->sCmd) ? atoi(this->sCmd) : 0;
		if(iChoice >= 1 && iChoice <= this->uDiskCount)
		{
			this->ShowDisk(iChoice - 1);
		}
		else{
			this->Alert("Type the number of a disk, or X. Press any key to continue.", RED);
		}
	}

	Console::SetColor(WHITE, BLACK);
	Console::Clear();

	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void DiskManager::ShowDisk(ushort uIndex)
{
	while(true)
	{
		this->FindDisks(); //Formatting and wiping change the letter.
		if(uIndex >= this->uDiskCount)
		{
			return;
		}
		const DISKMANDISK *pDisk = &this->Disks[uIndex];
		const ATADISKINFO *pInfo = &pDisk->Info;

		this->ClearWindow();

		char sText[96];
		ushort uY = MENU_TOP;
		this->Describe(pDisk, sText, sizeof(sText));
		printf(MENU_LEFT - 2, uY++, "Disk %u: %s", uIndex + 1, sText);

		uY++;
		printf(MENU_LEFT + 4, uY++, "        Model: %s", pInfo->sModel);
		printf(MENU_LEFT + 4, uY++, "Serial Number: %s", pInfo->sSerialNumber);
		printf(MENU_LEFT + 4, uY++, " Firmware Rev: %s", pInfo->sFirmwareRev);
		printf(MENU_LEFT + 4, uY++, "   Controller: %u, disk %u", pDisk->uChannel, pDisk->uDisk);
		printf(MENU_LEFT + 4, uY++, "      Sectors: %u of %u bytes", pInfo->uSectors, pInfo->uBytesPerSector);
		printf(MENU_LEFT + 4, uY++, "    Formatted: %s", pDisk->cLetter ? "yes" : "no");

		uY++;
		printf(MENU_LEFT - 2, uY++, "Select an operation:");
		printf(MENU_LEFT, uY++, "1) Format: an empty TediOS disk");
		printf(MENU_LEFT, uY++, "2) Wipe: overwrite everything with zeros");
		printf(MENU_LEFT, uY++, "X) Back");
		printf(MENU_LEFT - 2, uY += 1, "Option: ");

		this->ReadCommand();

		if(strcmpi(this->sCmd, "X") == 0)
		{
			return;
		}
		else if(strcmpi(this->sCmd, "1") == 0)
		{
			this->Erase(uIndex, false);
		}
		else if(strcmpi(this->sCmd, "2") == 0)
		{
			this->Erase(uIndex, true);
		}
		else{
			this->Alert("Type 1, 2 or X. Press any key to continue.", RED);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Formats or wipes a disk, after the user has typed YES.
void DiskManager::Erase(ushort uIndex, bool bWipe)
{
	const DISKMANDISK *pDisk = &this->Disks[uIndex];

	char sText[96];
	this->Describe(pDisk, sText, sizeof(sText));

	ushort uY = Console::Height() - 6;
	Console::SetColor(YELLOW, BLUE);
	printf(MENU_LEFT - 2, uY++, "%s erases everything on disk %u:", bWipe ? "Wiping" : "Formatting", uIndex + 1);
	printf(MENU_LEFT, uY++, "%s", sText);
	Console::SetColor(WHITE, BLUE);
	printf(MENU_LEFT - 2, uY + 1, "Type YES to continue: ");

	this->ReadCommand();
	if(strcmp(this->sCmd, "YES") != 0)
	{
		this->Alert("Nothing was changed. Press any key to continue.", WHITE);
		return;
	}

	char sTitle[64];
	char sSize[32];
	FriendlySize(pDisk->Info.uCapacity, sSize, sizeof(sSize), 2);
	snprintf(sTitle, sizeof(sTitle), "%s %s disk", bWipe ? "Wiping" : "Formatting", sSize);

	Console::HideCursor();

	PROGRESSDATA Data;
	Data.uLeft = 10;
	Data.uTop = 10;
	Data.uWidth = 60;
	Data.uHeight = 4;
	Data.uLastStatus = 0;

	DrawWindow(sTitle, Data.uLeft, Data.uTop, Data.uWidth, Data.uHeight, (uchar)176);
	Console::GetXY(&Data.uLastX, &Data.uLastY);

	const bool bResult = bWipe
		? ATADisks::ZeroDisk(pDisk->uChannel, pDisk->uDisk, ProgressCallback, &Data)
		: FileSystem::FormatDisk(pDisk->uChannel, pDisk->uDisk, ProgressCallback, &Data);

	Console::ShowCursor();
	this->ClearWindow();

	if(!bResult && bWipe && Keyboard::KillCommand())
	{
		Keyboard::KillCommand(false);
		this->Alert("Wiping stopped, format the disk to use it. Press any key to continue.", YELLOW);
		return;
	}
	if(!bResult)
	{
		snprintf(sText, sizeof(sText), "%s failed: %s. Press any key to continue.",
			bWipe ? "Wiping" : "Formatting", bWipe ? "the disk reported an error" : FileSystem::LastErrorText());
		this->Alert(sText, RED);
		return;
	}

	this->FindDisks();
	if(bWipe)
	{
		this->Alert("The disk is wiped. Format it to use it. Press any key to continue.", WHITE);
	}
	else{
		snprintf(sText, sizeof(sText), "The disk is formatted, and is now %c:. Press any key to continue.",
			this->Disks[uIndex].cLetter ? this->Disks[uIndex].cLetter : '?');
		this->Alert(sText, WHITE);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool DiskManager::Initialize(void)
{
	this->uDiskCount = 0;
	this->sCmd = NULL;
	this->iMaxCmdSize = (Console::Width() - 12 + 1);

	if(!(this->sCmd = (char *)calloc(sizeof(char), this->iMaxCmdSize)))
	{
		return false;
	}

	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool DiskManager::Destroy(void)
{
	if(this->sCmd)
	{
		free(this->sCmd);
		this->sCmd = NULL;
	}

	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
