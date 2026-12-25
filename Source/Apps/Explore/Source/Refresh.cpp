////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _EXPLORE_REFRESH_CPP_
#define _EXPLORE_REFRESH_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Keeps what Explore displays the same as what is on the disks, also when other applications change them. See ExploreForm.h.

    Threads read the directories that are open, because a drive of a Remote Desktop client can take long to answer, or never does. Those have their own
        thread, so that the disks of this PC do not wait for them. A disk that has not changed (FileSystem::GetChanges()) is not read. For each directory it gives a number, made of everything in it. The timer of the
        form compares that with the same number of what is displayed, and reads the directory again when they differ.
    Then only the nodes and items that are different are changed, so that the selection, the open directories and the scroll bars stay.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"

#include "../../../Common/FileTools/Shortcut.h"
#include "ExploreForm.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define WATCH_DIRECTORIES	32		//The current one, and those that are open in the tree. F5 updates more.
#define WATCH_TIME			2000	//Milliseconds between two looks at a disk that does not tell whether it has changed.
#define WATCH_REST			10		//After reading, the thread rests this many times as long as that took.
#define WATCH_MAX_REST		30000
#define WATCH_SILENT		2000	//A drive that has not answered for so long is left out of Refresh().
#define WATCH_BATCH			8
#define SETTING_TIME		2000	//Milliseconds between two looks at the settings of Desktop, for the extensions.

enum{
	WATCH_LOCAL,			//The disks of this PC.
	WATCH_SERVED,			//The drives of a Remote Desktop client.
	WATCH_THREADS
};

//One directory for the thread.
struct WATCHED {
	char sPath[MAX_PATH_SIZE];
	uint uChanges;			//Of its disk when it was read, 0 to read it again.
	bool bRead;				//The rest is new.
	uint uError;			//SFSERROR_*
	uint uItems;			//The sum of ItemNumber() of everything in it.
	uint uDirectories;		//The sum of NameNumber() of its directories.
};

//The form and one thread share this. When the process ends, the thread can still wait for a disk: it is never freed.
struct DIRECTORYWATCH {
	Event Begin;
	volatile uint uBusy;	//The thread has what is below, otherwise the form.
	uint uStarted;
	bool bCollect;			//CheckChanges() fills it now.
	bool bResults;			//The form has not looked at them yet.
	bool bNoCounter;		//One of the disks does not tell whether it has changed.
	uint uCount;
	uint uEnded;
	uint uTook;
	WATCHED Directories[WATCH_DIRECTORIES];
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The numbers are added up, so the order of the names in a directory does not count.
static uint NameNumber(const char *sName)
{
	uint uNumber = 5381;
	for(; *sName; sName++)
	{
		uNumber = uNumber * 33 + (byte)*sName;
	}
	return (uNumber ^ (uNumber >> 15)) * 2654435761u;
}

//Of what the list displays of an item.
static uint ItemNumber(const SYSFILEINFO *pInfo)
{
	const SYSFILETIME *pTime = &pInfo->Modified;
	const uint uDate = (pTime->uYear * 16u + pTime->uMonth) * 32u + pTime->uDay;
	const uint uTime = (pTime->uHour * 64u + pTime->uMinute) * 64u + pTime->uSecond;
	const uint uNumber = NameNumber(pInfo->sName) * 33 + (uint)pInfo->uSize + (uint)(pInfo->uSize >> 32) * 31 + pInfo->uAttributes * 7
		+ uDate * 65599u + uTime * 127u;
	return (uNumber ^ (uNumber >> 15)) * 2654435761u;
}

static void ReadWatched(WATCHED *pWatched)
{
	pWatched->bRead = false;
	const uint uChanges = FileSystem::GetChanges(pWatched->sPath); //Before reading: a change meanwhile is seen the next time.
	if(uChanges && uChanges == pWatched->uChanges)
	{
		return;
	}
	pWatched->uChanges = uChanges;
	pWatched->uError = SFSERROR_NONE;
	pWatched->uItems = 0;
	pWatched->uDirectories = 0;
	SYSFILEINFO Batch[WATCH_BATCH];
	uint uPosition = 0;
	uint uCount;
	while((uCount = FileSystem::ReadDirectory(pWatched->sPath, &uPosition, Batch, WATCH_BATCH)) != 0)
	{
		if(uCount == FILE_ERROR)
		{
			pWatched->uError = FileSystem::LastError();
			break;
		}
		for(uint i = 0; i < uCount; i++)
		{
			pWatched->uItems += ItemNumber(&Batch[i]);
			pWatched->uDirectories += (Batch[i].uAttributes & FILEATTRIB_DIRECTORY) ? NameNumber(Batch[i].sName) : 0;
		}
	}
	pWatched->bRead = true;
}

static int WatchThread(void *pArgument)
{
	DIRECTORYWATCH *pWatch = (DIRECTORYWATCH *)pArgument;
	for(;;)
	{
		if(!pWatch->Begin.Wait())
		{
			Sleep(50); //CTRL+C.
			continue;
		}
		pWatch->Begin.Reset();
		const uint uStart = GetTickCount();
		for(uint i = 0; i < pWatch->uCount; i++)
		{
			ReadWatched(&pWatch->Directories[i]);
		}
		pWatch->uEnded = GetTickCount();
		pWatch->uTook = pWatch->uEnded - uStart;
		(void)AtomicSwap(&pWatch->uBusy, 0);
	}
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//What the form compares and changes:

void ExploreForm::StartWatching(void)
{
	for(int iThread = 0; iThread < WATCH_THREADS; iThread++)
	{
		DIRECTORYWATCH *pWatch = (DIRECTORYWATCH *)calloc(1, sizeof(DIRECTORYWATCH));
		uint uId;
		if(pWatch && !CreateThread(WatchThread, pWatch, &uId))
		{
			free(pWatch);
			pWatch = NULL; //F5 still works.
		}
		this->pWatches[iThread] = pWatch;
	}
}

//Adds a directory to those that its thread reads next. A CD does not change, and reading it would keep it turning.
void ExploreForm::Watch(const char *sPath)
{
	const SYSDISKINFO *pDisk = this->DiskOf(sPath);
	if(!pDisk || (pDisk->uType != DISKTYPE_HARD && pDisk->uType != DISKTYPE_SERVED))
	{
		return;
	}
	DIRECTORYWATCH *pWatch = this->pWatches[(pDisk->uType == DISKTYPE_SERVED) ? WATCH_SERVED : WATCH_LOCAL];
	if(!pWatch || !pWatch->bCollect || pWatch->uCount >= WATCH_DIRECTORIES)
	{
		return;
	}
	for(uint i = 0; i < pWatch->uCount; i++)
	{
		if(strcmpi(pWatch->Directories[i].sPath, sPath) == 0)
		{
			return;
		}
	}
	WATCHED *pWatched = &pWatch->Directories[pWatch->uCount++];
	if(strcmpi(pWatched->sPath, sPath) != 0) //Else it is the one that was here before, and only has to be read when its disk has changed.
	{
		strcpy(pWatched->sPath, sPath);
		pWatched->uChanges = 0;
	}
	pWatch->bNoCounter = pWatch->bNoCounter || pWatched->uChanges == 0;
}

//The directories that are open, from this node and those after it with the same parent.
void ExploreForm::WatchOpen(TreeNode *pNode)
{
	for(; pNode; pNode = pNode->Next())
	{
		if(pNode->Expanded())
		{
			char sPath[MAX_PATH_SIZE];
			this->NodePath(pNode, sPath);
			this->Watch(sPath);
			this->WatchOpen(pNode->FirstChild());
		}
	}
}

//Compares what a thread has read with what is displayed, and updates that. False if the current directory is gone.
bool ExploreForm::CompareWatched(DIRECTORYWATCH *pWatch)
{
	bool bGone = false;
	for(uint i = 0; i < pWatch->uCount; i++)
	{
		const WATCHED *pWatched = &pWatch->Directories[i];
		if(!pWatched->bRead)
		{
			continue;
		}
		const bool bCurrent = strcmpi(pWatched->sPath, this->sDirectory) == 0;
		if(pWatched->uError)
		{
			bGone = bGone || (bCurrent && (pWatched->uError == SFSERROR_NOT_FOUND || pWatched->uError == SFSERROR_PATH_NOT_FOUND));
			continue;
		}
		if(bCurrent)
		{
			uint uItems = 0;
			for(int iItem = 0; iItem < this->iItemCount; iItem++)
			{
				uItems += ItemNumber(&this->pItems[iItem]);
			}
			if(uItems != pWatched->uItems)
			{
				(void)this->UpdateList();
			}
		}
		TreeNode *pNode = this->FindNode(pWatched->sPath, false);
		if(pNode)
		{
			uint uDirectories = 0;
			for(TreeNode *pChild = pNode->FirstChild(); pChild; pChild = pChild->Next())
			{
				uDirectories += NameNumber(pChild->Text());
			}
			if(uDirectories != pWatched->uDirectories)
			{
				this->UpdateDirectories(pNode);
			}
		}
	}
	return !bGone;
}

//Displays what the threads have found, and lets those that have rested read again.
void ExploreForm::CheckChanges(void)
{
	bool bGone = false;
	for(int iThread = 0; iThread < WATCH_THREADS; iThread++)
	{
		DIRECTORYWATCH *pWatch = this->pWatches[iThread];
		if(!pWatch || pWatch->uBusy)
		{
			continue;
		}
		if(pWatch->bResults)
		{
			pWatch->bResults = false;
			bGone = !this->CompareWatched(pWatch) || bGone;
		}
		uint uRest = (pWatch->uTook < WATCH_MAX_REST / WATCH_REST) ? pWatch->uTook * WATCH_REST : WATCH_MAX_REST;
		uRest = (pWatch->bNoCounter && uRest < WATCH_TIME) ? WATCH_TIME : uRest;
		if(GetTickCount() - pWatch->uEnded >= uRest)
		{
			pWatch->bCollect = true;
			pWatch->uCount = 0;
			pWatch->bNoCounter = false;
		}
	}
	if(bGone)
	{
		this->Refresh();
	}

	this->Watch(this->sDirectory);
	this->WatchOpen(this->Tree.FirstNode());
	for(int iThread = 0; iThread < WATCH_THREADS; iThread++)
	{
		DIRECTORYWATCH *pWatch = this->pWatches[iThread];
		if(pWatch && pWatch->bCollect)
		{
			pWatch->bCollect = false;
			if(pWatch->uCount)
			{
				pWatch->bResults = true;
				pWatch->uStarted = GetTickCount();
				(void)AtomicSwap(&pWatch->uBusy, 1);
				pWatch->Begin.Set();
			}
		}
	}
}

//The thread of its drive has waited too long for an answer: the form should not wait for it too.
bool ExploreForm::IsSilent(const char *sPath)
{
	const SYSDISKINFO *pDisk = this->DiskOf(sPath);
	const DIRECTORYWATCH *pWatch = this->pWatches[WATCH_SERVED];
	return pDisk && pDisk->uType == DISKTYPE_SERVED && pWatch && pWatch->uBusy && GetTickCount() - pWatch->uStarted > WATCH_SILENT;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Makes the children of a node, or the disks if it is NULL, have these names. Those that stay are not touched. Directories are in the order of their names.
void ExploreForm::SyncNodes(TreeNode *pParent, char **sNames, const uint *pIcons, int iCount)
{
	const bool bBefore = this->bSyncing;
	this->bSyncing = true;
	TreeNode *pNode = pParent ? pParent->FirstChild() : this->Tree.FirstNode();
	int iName = 0;
	while(pNode || iName < iCount)
	{
		const int iCompare = !pNode ? 1 : (iName >= iCount) ? -1 : strcmpi(pNode->Text(), sNames[iName]);
		if(iCompare < 0)
		{
			TreeNode *pNext = pNode->Next();
			pParent ? pParent->Remove(pNode) : this->Tree.Remove(pNode);
			pNode = pNext;
			continue;
		}
		if(iCompare > 0)
		{
			const uint uIcon = pIcons ? pIcons[iName] : ICON_DIRECTORY;
			TreeNode *pNew = pParent ? pParent->Insert(pNode, sNames[iName], NULL, uIcon) : this->Tree.Insert(pNode, sNames[iName], NULL, uIcon);
			pNew->SetHasChildren(true);
		}
		else{
			if(strcmp(pNode->Text(), sNames[iName]) != 0)
			{
				pNode->SetText(sNames[iName]); //Only upper and lower case.
			}
			pNode = pNode->Next();
		}
		iName++;
	}
	this->bSyncing = bBefore;
}

//Reads the directory of a node, for the nodes in it.
void ExploreForm::UpdateDirectories(TreeNode *pNode)
{
	char sPath[MAX_PATH_SIZE];
	this->NodePath(pNode, sPath);
	int iCount = 0;
	char **sNames = this->ReadNames(sPath, &iCount);
	if(!sNames)
	{
		if(!pNode->FirstChild())
		{
			pNode->SetHasChildren(false);
		}
		return;
	}

	//Only the directories, which end with a '\', sorted.
	int iDirectories = 0;
	for(int iName = 0; iName < iCount; iName++)
	{
		char *sName = sNames[iName];
		const int iLength = strlen(sName);
		if(iLength == 0 || sName[iLength - 1] != '\\')
		{
			free(sName);
			continue;
		}
		sName[iLength - 1] = '\0';
		int iAt = iDirectories++;
		while(iAt > 0 && strcmpi(sNames[iAt - 1], sName) > 0)
		{
			sNames[iAt] = sNames[iAt - 1];
			iAt--;
		}
		sNames[iAt] = sName;
	}
	this->SyncNodes(pNode, sNames, NULL, iDirectories);
	pNode->SetHasChildren(iDirectories > 0);
	this->FreeNames(sNames, iDirectories);
}

//All open directories, from this node and those after it with the same parent.
void ExploreForm::UpdateOpen(TreeNode *pNode)
{
	for(; pNode; pNode = pNode->Next())
	{
		char sPath[MAX_PATH_SIZE];
		this->NodePath(pNode, sPath);
		if(pNode->Expanded() && !this->IsSilent(sPath))
		{
			this->UpdateDirectories(pNode);
			this->UpdateOpen(pNode->FirstChild());
		}
	}
}

//"C:", and the name of a disk that has one, like "M: C on LAPTOP". The path of the disk is the first two characters.
void ExploreForm::UpdateDisks(void)
{
	this->iDiskCount = FileSystem::ListDisks(this->Disks, MAX_DISKS);
	this->iDiskCount = (this->iDiskCount > MAX_DISKS) ? MAX_DISKS : this->iDiskCount;

	char sTexts[MAX_DISKS][DISK_NAME_SIZE + 8];
	char *sNames[MAX_DISKS];
	uint uIcons[MAX_DISKS];
	for(int iDisk = 0; iDisk < this->iDiskCount; iDisk++)
	{
		const SYSDISKINFO *pDisk = &this->Disks[iDisk];
		snprintf(sTexts[iDisk], sizeof(sTexts[iDisk]), pDisk->sName[0] ? "%c: %s" : "%c:", pDisk->cLetter, pDisk->sName);
		sNames[iDisk] = sTexts[iDisk];
		uIcons[iDisk] = (pDisk->uType == DISKTYPE_CD) ? ICON_CD : ICON_DISK;
	}
	this->SyncNodes(NULL, sNames, uIcons, this->iDiskCount);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Reads the current directory again. What was selected stays selected. False if it could not be read.
bool ExploreForm::UpdateList(void)
{
	int iCount = 0;
	SYSFILEINFO *pNew = NULL;
	if(!this->ReadItems(&pNew, &iCount))
	{
		return false;
	}
	SYSFILEINFO *pOld = this->pItems;
	const int iOldCount = this->iItemCount;
	const int iOldRow = this->List.SelectedRow();
	bool *pSelected = (bool *)calloc(iOldCount + 1, sizeof(bool));
	bool bSame = (iCount == 0) == (iOldCount == 0);	//What the status bar says.
	for(int iItem = 0; iItem < iOldCount && pSelected; iItem++)
	{
		pSelected[iItem] = this->List.IsSelected(iItem);
		this->List.SetRowSelected(iItem, false);
	}
	this->pItems = pNew;
	this->iItemCount = iCount;
	this->List.SetRowCount(iCount);
	this->List.SetCurrentRow(-1);
	for(int iItem = 0; iItem < iOldCount && pSelected; iItem++)
	{
		if(!pSelected[iItem] && iItem != iOldRow)
		{
			continue;
		}
		int iAt = 0;
		while(iAt < iCount && strcmpi(pNew[iAt].sName, pOld[iItem].sName) != 0)
		{
			iAt++;
		}
		bSame = bSame && iAt < iCount && pNew[iAt].uSize == pOld[iItem].uSize;
		if(iAt < iCount)
		{
			this->List.SetRowSelected(iAt, pSelected[iItem]);
			if(iItem == iOldRow)
			{
				this->List.SetCurrentRow(iAt);
			}
		}
	}
	free(pSelected);
	free(pOld);
	this->FillList();
	if(bSame)
	{
		this->UpdatePanels(); //What the status bar says about something else stays.
	}
	else{
		this->UpdateStatus();
	}
	return true;
}

//Everything again: the disks, the tree and the list. For F5, and after changes by Explore itself.
void ExploreForm::Refresh(void)
{
	const bool bOpen = this->Tree.SelectedNode() && this->Tree.SelectedNode()->Expanded();
	this->UpdateDisks();
	if(!this->DiskOf(this->sDirectory) && this->iDiskCount)
	{
		this->Start(""); //All of the disk is gone.
		return;
	}
	this->UpdateOpen(this->Tree.FirstNode());

	//An operation can have given sDirectory another name.
	if(strcmpi(this->sDirectory, this->sListed) != 0 || !this->UpdateList())
	{
		char sPath[MAX_PATH_SIZE];
		strcpy(sPath, this->sDirectory);
		while(!this->Navigate(sPath, strlen(sPath) > 3) && strlen(sPath) > 3)
		{
			//It is gone: the directory that held it.
			const int iSlash = LastIndexOf(sPath, '\\');
			sPath[(iSlash > 2) ? iSlash : 3] = '\0';
		}
		if(bOpen && this->Tree.SelectedNode())
		{
			this->Tree.SelectedNode()->Expand();
		}
		return;
	}
	TreeNode *pNode = this->FindNode(this->sDirectory);
	if(pNode && pNode != this->Tree.SelectedNode())
	{
		this->bSyncing = true;
		this->Tree.SetSelectedNode(pNode);
		this->bSyncing = false;
	}
	this->UpdateStatus();
}

//For what other applications do. Not while a dialog, a menu or dragging works with what is displayed.
void ExploreForm::OnDiskTimer(Component *pSender)
{
	if(this->IsBusy())
	{
		return;
	}
	//A USB stick, or a drive of a Remote Desktop client. This asks the kernel, which has the list in memory.
	SYSDISKINFO Now[MAX_DISKS];
	int iCount = FileSystem::ListDisks(Now, MAX_DISKS);
	iCount = (iCount > MAX_DISKS) ? MAX_DISKS : iCount;
	bool bSame = iCount == this->iDiskCount;
	for(int iDisk = 0; iDisk < iCount && bSame; iDisk++)
	{
		bSame = Now[iDisk].cLetter == this->Disks[iDisk].cLetter && Now[iDisk].uType == this->Disks[iDisk].uType
			&& strcmp(Now[iDisk].sName, this->Disks[iDisk].sName) == 0;
	}
	if(!bSame)
	{
		this->Refresh();
		return;
	}
	memcpy(this->Disks, Now, iCount * sizeof(SYSDISKINFO)); //The free space.
	this->UpdatePanels();
	if(GetTickCount() - this->uSettingChecked >= SETTING_TIME)
	{
		this->uSettingChecked = GetTickCount();
		if(Shortcut::CheckSetting())
		{
			this->FillList();
		}
	}
	this->CheckChanges();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
