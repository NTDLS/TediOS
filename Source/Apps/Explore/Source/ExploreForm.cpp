////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _EXPLORE_EXPLOREFORM_CPP_
#define _EXPLORE_EXPLOREFORM_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The window of Explore: the menus, the tree of disks and directories, the list of the current directory and the status
        bar. See ExploreForm.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Application/API.h"

#include "ExploreForm.h"
#include "TOSVersion.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void JoinPath(char *sOut, const char *sDirectory, const char *sName)
{
	const uint uLength = strlen(sDirectory);
	snprintf(sOut, MAX_PATH_SIZE, "%s%s%s", sDirectory, (uLength > 0 && sDirectory[uLength - 1] == '\\') ? "" : "\\", sName);
}

//Directories first, then by name.
static bool Before(const SYSFILEINFO *pA, const SYSFILEINFO *pB)
{
	const bool bDirectoryA = (pA->uAttributes & FILEATTRIB_DIRECTORY) != 0;
	const bool bDirectoryB = (pB->uAttributes & FILEATTRIB_DIRECTORY) != 0;
	if(bDirectoryA != bDirectoryB)
	{
		return bDirectoryA;
	}
	return strcmpi(pA->sName, pB->sName) < 0;
}

static bool IsApplication(const char *sName)
{
	const int iDot = LastIndexOf(sName, '.');
	return iDot >= 0 && strcmpi(sName + iDot, APPLICATION_EXTENSION) == 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ExploreForm::ExploreForm(void)
{
	this->sDirectory[0] = '\0';
	this->pItems = NULL;
	this->iItemCount = 0;
	this->iDiskCount = 0;
	this->bSyncing = false;
	this->sZipWhat = "";
	this->uZipDone = 0;
	this->uZipFile = 0;
	this->uZipTotal = 0;
	this->uZipShown = 0;
	this->bZipStop = false;
	this->sDragged = NULL;
	this->iDragCount = 0;
	this->sDropDirectory[0] = '\0';
	this->SetText("Explore");
	this->SetSize(800, 540);
	this->SetMinimumSize(480, 300);

	//The menus. The same commands are on the menu of the right button, [0] is the menu bar and [1] that menu.
	ContextMenu *pFile = this->Menu.Add("&File");
	pFile->Opening.Add(this, &ExploreForm::OnFileOpening);
	this->OpenItem[0] = pFile->Add("&Open", this, &ExploreForm::OnOpen);
	this->OpenWith[0].AddTo(pFile);
	pFile->AddSeparator();
	this->NewDirectoryItem[0] = pFile->Add("&New directory...", this, &ExploreForm::OnNewDirectory);
	this->RenameItem[0] = pFile->Add("&Rename...", this, &ExploreForm::OnRename);
	this->RenameItem[0]->SetShortcut(KEY_F2, 0);
	this->DeleteItem[0] = pFile->Add("&Delete", this, &ExploreForm::OnDelete);
	this->DeleteItem[0]->SetShortcut(KEY_DELETE, 0);
	pFile->AddSeparator();
	this->ExtractItem[0] = pFile->Add("&Extract here", this, &ExploreForm::OnExtract);
	this->AddToZipItem[0] = pFile->Add("Add to &zip...", this, &ExploreForm::OnAddToZip);
	pFile->AddSeparator();
	pFile->Add("E&xit", this, &ExploreForm::OnExit);

	ContextMenu *pEdit = this->Menu.Add("&Edit");
	pEdit->Opening.Add(this, &ExploreForm::OnFileOpening);
	this->CutItem[0] = pEdit->Add("Cu&t", this, &ExploreForm::OnCut);
	this->CutItem[0]->SetShortcut(KEY_X, KEYMOD_CTRL);
	this->CopyItem[0] = pEdit->Add("&Copy", this, &ExploreForm::OnCopy);
	this->CopyItem[0]->SetShortcut(KEY_C, KEYMOD_CTRL);
	this->PasteItem[0] = pEdit->Add("&Paste", this, &ExploreForm::OnPaste);
	this->PasteItem[0]->SetShortcut(KEY_V, KEYMOD_CTRL);

	ContextMenu *pView = this->Menu.Add("&View");
	pView->Add("&Up one directory", this, &ExploreForm::OnUp);
	pView->Add("&Refresh", this, &ExploreForm::OnRefresh)->SetShortcut(KEY_F5, 0);

	ContextMenu *pHelp = this->Menu.Add("&Help");
	pHelp->Add("&Keys", this, &ExploreForm::OnKeys)->SetShortcut(KEY_F1, 0);
	pHelp->AddSeparator();
	pHelp->Add("&About " TOS_APP_NAME, this, &ExploreForm::OnAbout);
	this->SetMainMenu(&this->Menu);

	this->ItemMenu.Opening.Add(this, &ExploreForm::OnFileOpening);
	this->OpenItem[1] = this->ItemMenu.Add("&Open", this, &ExploreForm::OnOpen);
	this->OpenWith[1].AddTo(&this->ItemMenu);
	this->ItemMenu.AddSeparator();
	this->CutItem[1] = this->ItemMenu.Add("Cu&t", this, &ExploreForm::OnCut);
	this->CopyItem[1] = this->ItemMenu.Add("&Copy", this, &ExploreForm::OnCopy);
	this->PasteItem[1] = this->ItemMenu.Add("&Paste", this, &ExploreForm::OnPaste);
	this->ItemMenu.AddSeparator();
	this->RenameItem[1] = this->ItemMenu.Add("&Rename...", this, &ExploreForm::OnRename);
	this->DeleteItem[1] = this->ItemMenu.Add("&Delete", this, &ExploreForm::OnDelete);
	this->ItemMenu.AddSeparator();
	this->ExtractItem[1] = this->ItemMenu.Add("&Extract here", this, &ExploreForm::OnExtract);
	this->AddToZipItem[1] = this->ItemMenu.Add("Add to &zip...", this, &ExploreForm::OnAddToZip);
	this->ItemMenu.AddSeparator();
	this->NewDirectoryItem[1] = this->ItemMenu.Add("&New directory...", this, &ExploreForm::OnNewDirectory);

	for(int iMenu = 0; iMenu < 2; iMenu++)
	{
		this->OpenWith[iMenu].Chosen.Add(this, &ExploreForm::OnOpenWith);
	}

	this->DropMoveItem = this->DropMenu.Add("&Move here", this, &ExploreForm::OnDropMove);
	this->DropCopyItem = this->DropMenu.Add("&Copy here", this, &ExploreForm::OnDropCopy);
	this->DropMenu.AddSeparator();
	this->DropMenu.Add("Cancel");

	this->Status.SetText("Ready");
	this->iCountPanel = this->Status.AddPanel(110);
	this->iDiskPanel = this->Status.AddPanel(170);
	this->SetStatusBar(&this->Status);

	//The bar with Up and the path, then the tree and the list.
	const Rect rContent = this->ContentRect();
	this->Up.SetText("&Up");
	this->Up.SetBounds(rContent.iX + 6, rContent.iY + 4, 60, 24);
	this->Up.SetTabStop(false);
	this->Up.Click.Add(this, &ExploreForm::OnUp);
	this->PathLabel.SetLocation(rContent.iX + 76, rContent.iY + 9);
	this->PathLabel.SetSize(rContent.iWidth - 82, Painter::LineHeight());
	this->PathLabel.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT);

	const int iTop = rContent.iY + TOOLBAR_HEIGHT;
	const int iHeight = rContent.iHeight - TOOLBAR_HEIGHT;
	this->Tree.SetBounds(rContent.iX, iTop, TREE_WIDTH, iHeight);
	this->Tree.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_BOTTOM);
	this->Tree.AfterSelect.Add(this, &ExploreForm::OnTreeSelect);
	this->DiskTimer.Tick.Add(this, &ExploreForm::OnDiskTimer);
	this->DiskTimer.SetInterval(DISK_TIME);
	this->DiskTimer.Start();
	this->Tree.BeforeExpand.Add(this, &ExploreForm::OnTreeExpand);
	this->Tree.SetContextMenu(&this->ItemMenu);
	this->Tree.SetAllowDrop(true);
	this->Tree.SetMultiSelect(true);
	this->Tree.ItemDrag.Add(this, &ExploreForm::OnItemDrag);
	this->Tree.DragOver.Add(this, &ExploreForm::OnDragOver);
	this->Tree.DragLeave.Add(this, &ExploreForm::OnDragLeave);
	this->Tree.DragDrop.Add(this, &ExploreForm::OnDragDrop);
	this->List.SetBounds(rContent.iX + TREE_WIDTH + 2, iTop, rContent.iWidth - TREE_WIDTH - 2, iHeight);
	this->List.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT | ANCHOR_BOTTOM);
	this->List.SelectedIndexChanged.Add(this, &ExploreForm::OnListSelect);
	this->List.ItemActivated.Add(this, &ExploreForm::OnListActivate);
	this->List.SetContextMenu(&this->ItemMenu);
	this->List.SetMultiSelect(true);
	this->List.SetAlignUnits(true);
	this->List.SetAllowDrop(true);
	this->List.ItemDrag.Add(this, &ExploreForm::OnItemDrag);
	this->List.DragOver.Add(this, &ExploreForm::OnDragOver);
	this->List.DragLeave.Add(this, &ExploreForm::OnDragLeave);
	this->List.DragDrop.Add(this, &ExploreForm::OnDragDrop);

	this->Add(&this->Up);
	this->Add(&this->PathLabel);
	this->Add(&this->Tree);
	this->Add(&this->List);
}

ExploreForm::~ExploreForm(void)
{
	free(this->pItems);
	this->FreePaths(this->sDragged, this->iDragCount);
}

void ExploreForm::Start(const char *sStart)
{
	this->LoadDisks();

	char sPath[MAX_PATH_SIZE];
	sPath[0] = '\0';
	if(sStart[0] && !FullPath(sStart, sPath))
	{
		sPath[0] = '\0';
	}
	if(!sPath[0])
	{
		for(int iDisk = 0; iDisk < this->iDiskCount && !sPath[0]; iDisk++)
		{
			if(this->Disks[iDisk].uType == DISKTYPE_HARD)
			{
				snprintf(sPath, sizeof(sPath), "%c:\\", this->Disks[iDisk].cLetter);
			}
		}
	}
	if(!sPath[0] && this->iDiskCount > 0)
	{
		snprintf(sPath, sizeof(sPath), "%c:\\", this->Disks[0].cLetter);
	}
	if(sPath[0] && !this->Navigate(sPath) && sPath[3])
	{
		sPath[3] = '\0'; //The directory is not there: its disk.
		this->Navigate(sPath);
	}
	if(this->Tree.SelectedNode())
	{
		this->Tree.SelectedNode()->Expand();
	}
	this->List.Focus();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The disks and the tree:

//"C:", and the name of a disk that has one, like "M: C on LAPTOP". The path of the disk is the first two characters.
static void DiskText(const SYSDISKINFO *pDisk, char *sOut, uint uSize)
{
	snprintf(sOut, uSize, pDisk->sName[0] ? "%c: %s" : "%c:", pDisk->cLetter, pDisk->sName);
}

void ExploreForm::LoadDisks(void)
{
	this->iDiskCount = FileSystem::ListDisks(this->Disks, MAX_DISKS);
	this->iDiskCount = (this->iDiskCount > MAX_DISKS) ? MAX_DISKS : this->iDiskCount;

	this->bSyncing = true;
	this->Tree.Clear();
	for(int iDisk = 0; iDisk < this->iDiskCount; iDisk++)
	{
		char sName[DISK_NAME_SIZE + 8];
		DiskText(&this->Disks[iDisk], sName, sizeof(sName));
		TreeNode *pNode = this->Tree.Add(sName, NULL, (this->Disks[iDisk].uType == DISKTYPE_CD) ? ICON_CD : ICON_DISK);
		pNode->SetHasChildren(true);
	}
	this->bSyncing = false;
}

const SYSDISKINFO *ExploreForm::DiskOf(const char *sPath)
{
	for(int iDisk = 0; iDisk < this->iDiskCount; iDisk++)
	{
		if(this->Disks[iDisk].cLetter == ToUpper(sPath[0]))
		{
			return &this->Disks[iDisk];
		}
	}
	return NULL;
}

bool ExploreForm::IsReadOnly(void)
{
	const SYSDISKINFO *pDisk = this->DiskOf(this->sDirectory);
	return !pDisk || pDisk->bReadOnly;
}

void ExploreForm::NodePath(TreeNode *pNode, char *sOut)
{
	if(!pNode->Parent())
	{
		snprintf(sOut, MAX_PATH_SIZE, "%c:\\", pNode->Text()[0]);
		return;
	}
	char *sParent = (char *)malloc(MAX_PATH_SIZE);
	this->NodePath(pNode->Parent(), sParent);
	JoinPath(sOut, sParent, pNode->Text());
	free(sParent);
}

void ExploreForm::AddDirectories(TreeNode *pNode)
{
	if(pNode->FirstChild())
	{
		return; //Read already.
	}
	char sPath[MAX_PATH_SIZE];
	this->NodePath(pNode, sPath);
	int iCount = 0;
	char **sNames = this->ReadNames(sPath, &iCount);

	//Sorted, then only the directories, which end with a '\'.
	for(int iName = 1; iName < iCount; iName++)
	{
		char *sName = sNames[iName];
		int iAt = iName;
		while(iAt > 0 && strcmpi(sNames[iAt - 1], sName) > 0)
		{
			sNames[iAt] = sNames[iAt - 1];
			iAt--;
		}
		sNames[iAt] = sName;
	}
	bool bAny = false;
	for(int iName = 0; iName < iCount; iName++)
	{
		const int iLength = strlen(sNames[iName]);
		if(iLength > 0 && sNames[iName][iLength - 1] == '\\')
		{
			sNames[iName][iLength - 1] = '\0';
			pNode->Add(sNames[iName], NULL, ICON_DIRECTORY)->SetHasChildren(true);
			bAny = true;
		}
	}
	this->FreePaths(sNames, iCount);
	pNode->SetHasChildren(bAny);
}

TreeNode *ExploreForm::FindNode(const char *sPath)
{
	TreeNode *pNode = this->Tree.FirstNode();
	while(pNode && ToUpper(pNode->Text()[0]) != ToUpper(sPath[0]))
	{
		pNode = pNode->Next();
	}
	if(!pNode || strlen(sPath) <= 3)
	{
		return pNode;
	}

	//Each directory in the path, after "C:\".
	const char *sRest = sPath + 3;
	while(pNode && *sRest)
	{
		char sName[FILE_MAX_NAME];
		int iLength = 0;
		while(*sRest && *sRest != '\\' && iLength < FILE_MAX_NAME - 1)
		{
			sName[iLength++] = *sRest++;
		}
		sName[iLength] = '\0';
		sRest += (*sRest == '\\') ? 1 : 0;

		this->AddDirectories(pNode);
		TreeNode *pChild = pNode->FirstChild();
		while(pChild && strcmpi(pChild->Text(), sName) != 0)
		{
			pChild = pChild->Next();
		}
		pNode = pChild;
	}
	return pNode;
}

void ExploreForm::OnTreeExpand(Component *pSender)
{
	TreeNode *pNode = this->Tree.ExpandingNode();
	if(pNode)
	{
		this->AddDirectories(pNode);
	}
}

void ExploreForm::OnTreeSelect(Component *pSender)
{
	TreeNode *pNode = this->Tree.SelectedNode();
	if(this->bSyncing || !pNode)
	{
		return;
	}
	char sPath[MAX_PATH_SIZE];
	this->NodePath(pNode, sPath);
	if(strcmpi(sPath, this->sDirectory) != 0)
	{
		this->Navigate(sPath);
	}
	const int iSelected = this->Tree.SelectedCount();
	if(iSelected > 1)
	{
		snprintf(sPath, sizeof(sPath), "%d directories selected", iSelected);
		this->Status.SetText(sPath);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The list:

bool ExploreForm::Navigate(const char *sPath)
{
	char sNew[MAX_PATH_SIZE];
	strncpy(sNew, sPath, sizeof(sNew) - 1);
	sNew[sizeof(sNew) - 1] = '\0';
	int iLength = strlen(sNew);
	if(iLength > 3 && sNew[iLength - 1] == '\\')
	{
		sNew[--iLength] = '\0';
	}
	if(iLength == 2 && sNew[1] == ':')
	{
		strcat(sNew, "\\");
	}

	uint uPosition = 0;
	SYSFILEINFO Probe;
	if(FileSystem::ReadDirectory(sNew, &uPosition, &Probe, 1) == FILE_ERROR)
	{
		this->Fail("Could not open", sNew);
		return false;
	}

	strcpy(this->sDirectory, sNew);
	this->PathLabel.SetText(this->sDirectory);
	this->Up.SetEnabled(strlen(this->sDirectory) > 3);
	this->LoadList();

	this->bSyncing = true;
	TreeNode *pNode = this->FindNode(this->sDirectory);
	if(pNode)
	{
		if(this->Tree.SelectedNode() != pNode) //Else a Ctrl+click in the tree would lose the others.
		{
			this->Tree.SetSelectedNode(pNode);
		}
		//It does not open here: closing a directory selects it, which comes here too, and a double click would close it again.
		this->AddDirectories(pNode); //For the "+", which it only has with directories in it.
		this->Tree.EnsureVisible(pNode);
	}
	this->bSyncing = false;
	this->UpdateStatus();
	return true;
}

void ExploreForm::LoadList(void)
{
	free(this->pItems);
	this->pItems = NULL;
	this->iItemCount = 0;
	int iSpace = 0;

	SYSFILEINFO Batch[8];
	uint uPosition = 0;
	while(true)
	{
		const uint uCount = FileSystem::ReadDirectory(this->sDirectory, &uPosition, Batch, 8);
		if(uCount == 0 || uCount == FILE_ERROR)
		{
			break;
		}
		for(uint uItem = 0; uItem < uCount; uItem++)
		{
			if(this->iItemCount >= iSpace)
			{
				iSpace += 64;
				SYSFILEINFO *pNew = (SYSFILEINFO *)realloc(this->pItems, iSpace * sizeof(SYSFILEINFO));
				if(!pNew)
				{
					break;
				}
				this->pItems = pNew;
			}
			//Sorted as they come in.
			int iAt = this->iItemCount;
			while(iAt > 0 && Before(&Batch[uItem], &this->pItems[iAt - 1]))
			{
				this->pItems[iAt] = this->pItems[iAt - 1];
				iAt--;
			}
			this->pItems[iAt] = Batch[uItem];
			this->iItemCount++;
		}
	}

	this->List.Clear();
	for(int iItem = 0; iItem < this->iItemCount; iItem++)
	{
		const SYSFILEINFO *pInfo = &this->pItems[iItem];
		const bool bDirectory = (pInfo->uAttributes & FILEATTRIB_DIRECTORY) != 0;
		const int iIndex = this->List.Add(pInfo->sName, NULL, bDirectory ? ICON_DIRECTORY : IsApplication(pInfo->sName) ? ICON_APPLICATION : ICON_FILE);
		if(!bDirectory)
		{
			char sSize[24];
			FileSizeText(sSize, sizeof(sSize), pInfo->uSize);
			this->List.SetItemDetail(iIndex, sSize);
		}
	}
	if(this->iItemCount > 0)
	{
		this->List.SetSelectedIndex(0);
	}
}

void ExploreForm::SelectName(const char *sName)
{
	const int iIndex = this->List.IndexOf(sName);
	if(iIndex >= 0)
	{
		this->List.SetSelectedIndex(iIndex);
		this->List.EnsureVisible(iIndex);
	}
}

void ExploreForm::Refresh(void)
{
	char sSelected[FILE_MAX_NAME];
	strncpy(sSelected, this->List.SelectedText(), sizeof(sSelected) - 1);
	sSelected[sizeof(sSelected) - 1] = '\0';
	const bool bTree = this->TreeIsSource();

	char sDirectory[MAX_PATH_SIZE];
	strcpy(sDirectory, this->sDirectory);
	TreeNode *pOpen = this->FindNode(sDirectory);
	const bool bOpen = pOpen && pOpen->Expanded();
	this->LoadDisks();
	if(!this->DiskOf(sDirectory) && this->iDiskCount)
	{
		this->Start(""); //All of the disk is gone.
		return;
	}
	while(!this->Navigate(sDirectory) && strlen(sDirectory) > 3)
	{
		//It is gone: the directory that held it.
		const int iSlash = LastIndexOf(sDirectory, '\\');
		sDirectory[(iSlash > 2) ? iSlash : 3] = '\0';
	}
	if(bOpen && this->Tree.SelectedNode())
	{
		this->Tree.SelectedNode()->Expand();
	}
	this->SelectName(sSelected);
	if(bTree)
	{
		this->Tree.Focus();
	}
}

//A USB stick, or a drive of a Remote Desktop client. This asks the kernel, which has the list in memory.
void ExploreForm::OnDiskTimer(Component *pSender)
{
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
	}
}

void ExploreForm::UpdateStatus(void)
{
	char sText[MAX_PATH_SIZE];
	const int iCount = this->List.SelectedCount();
	const int iSelected = this->List.SelectedIndex();
	if(iCount > 1)
	{
		snprintf(sText, sizeof(sText), "%d items selected", iCount);
		this->Status.SetText(sText);
	}
	else if(iCount == 1 && iSelected >= 0 && iSelected < this->iItemCount && this->List.IsSelected(iSelected))
	{
		const SYSFILEINFO *pInfo = &this->pItems[iSelected];
		if(pInfo->uAttributes & FILEATTRIB_DIRECTORY)
		{
			snprintf(sText, sizeof(sText), "%s, a directory", pInfo->sName);
		}
		else{
			char sSize[24];
			FileSizeText(sSize, sizeof(sSize), pInfo->uSize);
			snprintf(sText, sizeof(sText), "%s, %s", pInfo->sName, sSize);
		}
		this->Status.SetText(sText);
	}
	else{
		this->Status.SetText(this->iItemCount ? "" : "This directory is empty.");
	}

	snprintf(sText, sizeof(sText), (this->iItemCount == 1) ? "%d item" : "%d items", this->iItemCount);
	this->Status.SetPanelText(this->iCountPanel, sText);

	const SYSDISKINFO *pDisk = this->DiskOf(this->sDirectory);
	if(!pDisk)
	{
		sText[0] = '\0';
	}
	else if(pDisk->bReadOnly)
	{
		snprintf(sText, sizeof(sText), "%c: %s, read-only", pDisk->cLetter,
			(pDisk->uType == DISKTYPE_CD) ? "CD" : (pDisk->uType == DISKTYPE_BOOT) ? "boot disk" : pDisk->sName);
	}
	else{
		char sFree[24];
		FileSizeText(sFree, sizeof(sFree), pDisk->uFree);
		snprintf(sText, sizeof(sText), "%c: %s free", pDisk->cLetter, sFree);
	}
	this->Status.SetPanelText(this->iDiskPanel, sText);
}

void ExploreForm::OnListSelect(Component *pSender)
{
	this->UpdateStatus();
}

void ExploreForm::OnListActivate(Component *pSender)
{
	this->Open(this->List.SelectedIndex());
}

bool ExploreForm::TreeIsSource(void)
{
	return this->Tree.Focused();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The commands:

//Only what can be done is enabled.
void ExploreForm::OnFileOpening(Component *pSender)
{
	const bool bTree = this->TreeIsSource();
	const bool bReadOnly = this->IsReadOnly();
	char **sSources = NULL;
	const int iSources = this->GetSources(&sSources);
	const bool bZips = this->AreZips(sSources, iSources);
	this->FreePaths(sSources, iSources);
	const bool bHasSource = iSources > 0;
	const bool bOne = iSources == 1;	//Rename works on one item, and Open in the list.
	//One file, not a directory.
	const int iItem = this->List.SelectedIndex();
	const bool bFile = !bTree && bOne && this->List.SelectedCount() == 1 && iItem >= 0 && iItem < this->iItemCount
		&& !(this->pItems[iItem].uAttributes & FILEATTRIB_DIRECTORY);
	char sFile[MAX_PATH_SIZE];
	if(bFile)
	{
		JoinPath(sFile, this->sDirectory, this->pItems[iItem].sName);
	}
	for(int iMenu = 0; iMenu < 2; iMenu++)
	{
		this->OpenWith[iMenu].SetFile(this, bFile ? sFile : NULL);
		this->OpenItem[iMenu]->SetEnabled(bTree || (bOne && this->List.SelectedCount() == 1));
		this->NewDirectoryItem[iMenu]->SetEnabled(!bReadOnly);
		this->RenameItem[iMenu]->SetEnabled(!bReadOnly && bOne);
		this->DeleteItem[iMenu]->SetEnabled(!bReadOnly && bHasSource);
		this->CopyItem[iMenu]->SetEnabled(bHasSource);
		this->CutItem[iMenu]->SetEnabled(!bReadOnly && bHasSource);
		this->PasteItem[iMenu]->SetEnabled(!bReadOnly && Clipboard::HasFiles());
		this->ExtractItem[iMenu]->SetEnabled(!bReadOnly && bZips);
		this->AddToZipItem[iMenu]->SetEnabled(!bReadOnly && bHasSource);
	}
}

void ExploreForm::OnEditOpening(Component *pSender)
{
	this->OnFileOpening(pSender);
}

void ExploreForm::OnOpen(Component *pSender)
{
	if(this->TreeIsSource())
	{
		TreeNode *pNode = this->Tree.SelectedNode();
		if(pNode)
		{
			pNode->Toggle();
		}
		return;
	}
	this->Open(this->List.SelectedIndex());
}

void ExploreForm::OnOpenWith(Component *pSender)
{
	OpenWithMenu *pChosen = (OpenWithMenu *)pSender;
	char sArguments[PATH_ARGUMENT_SIZE] = "";
	(void)AddArgument(sArguments, sizeof(sArguments), pChosen->File());
	this->StartWith(pChosen->ApplicationPath(), sArguments);
}

void ExploreForm::OnNewDirectory(Component *pSender)
{
	if(!this->IsReadOnly())
	{
		this->NewDirectory();
	}
}

void ExploreForm::OnRename(Component *pSender)
{
	if(!this->IsReadOnly())
	{
		this->Rename();
	}
}

void ExploreForm::OnDelete(Component *pSender)
{
	if(!this->IsReadOnly())
	{
		this->Delete();
	}
}

void ExploreForm::OnExit(Component *pSender)
{
	this->Close();
}

void ExploreForm::OnCopy(Component *pSender)
{
	this->ToClipboard(false);
}

void ExploreForm::OnCut(Component *pSender)
{
	if(!this->IsReadOnly())
	{
		this->ToClipboard(true);
	}
}

void ExploreForm::OnPaste(Component *pSender)
{
	if(!this->IsReadOnly())
	{
		this->Paste(this->sDirectory);
	}
}

void ExploreForm::OnExtract(Component *pSender)
{
	if(!this->IsReadOnly())
	{
		this->ExtractHere();
	}
}

void ExploreForm::OnAddToZip(Component *pSender)
{
	if(!this->IsReadOnly())
	{
		this->AddToZip();
	}
}

void ExploreForm::OnUp(Component *pSender)
{
	this->GoUp();
}

void ExploreForm::OnRefresh(Component *pSender)
{
	this->Refresh();
}

void ExploreForm::OnKeys(Component *pSender)
{
	MessageBox::Show(this, "Enter opens, Backspace goes up, F2 renames, Del deletes, F5 refreshes. Ctrl+X, Ctrl+C and "
		"Ctrl+V cut, copy and paste files.", "Keys", MB_OK, ICON_INFORMATION);
}

void ExploreForm::OnAbout(Component *pSender)
{
	char sVerBlurb[255];
	char sVerTitle[255];

	snprintf(sVerBlurb, sizeof(sVerBlurb), "%s v%s by %s\n\n%s", TOS_APP_NAME, TOS_APP_VERSION, TOS_APP_COMPANY, TOS_APP_DESCRIPTION);
	snprintf(sVerTitle, sizeof(sVerTitle), "About %s", TOS_APP_NAME);

	MessageBox::Show(this, sVerBlurb, sVerTitle, MB_OK, ICON_INFORMATION);
}

bool ExploreForm::OnKeyDown(const KEYPRESS *pKey)
{
	if(pKey->uKey == KEY_BACKSPACE && !(pKey->uModifiers & (KEYMOD_CTRL | KEYMOD_ALT)))
	{
		this->GoUp();
		return true;
	}
	return Form::OnKeyDown(pKey);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
