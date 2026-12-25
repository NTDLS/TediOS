////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _EXPLORE_EXPLOREFORM_CPP_
#define _EXPLORE_EXPLOREFORM_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The form of Explore: the menus, the tree of disks and directories, the list of the current directory and the status
        bar. See ExploreForm.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Application/API.h"

#include "../../../Common/FileTools/Shortcut.h"
#include "ExploreForm.h"
#include "TOSVersion.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

enum{
	COLUMN_NAME,
	COLUMN_SIZE,
	COLUMN_TYPE,
	COLUMN_MODIFIED,
	COLUMNS
};

#define MIN_TREE_WIDTH	80
#define MIN_LIST_WIDTH	160

//The names in Settings.yaml. The first column gets the rest of the width.
static const char *gWidthSettings[COLUMNS] = { "", "sizeWidth", "typeWidth", "modifiedWidth" };
static const int gWidths[COLUMNS] = { 0, 90, 110, 0 };

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ExploreForm::ExploreForm(void)
{
	this->sDirectory[0] = '\0';
	this->pItems = NULL;
	this->iItemCount = 0;
	this->iDiskCount = 0;
	this->bSyncing = false;
	this->sListed[0] = '\0';
	this->uSettingChecked = GetTickCount();
	this->SetText("Explore");
	this->SetSize(800, 540);
	this->SetMinimumSize(480, 300);

	//The menus. The commands for files are the same ones on the menu bar and on the menus of the right button.
	this->Files.SetView(this);
	ContextMenu *pFile = this->Menu.Add("&File");
	this->Files.AddTo(pFile, FILECOMMAND_OPEN | FILECOMMAND_OPEN_WITH | FILECOMMAND_NEW_DIRECTORY | FILECOMMAND_RENAME | FILECOMMAND_DELETE
		| FILECOMMAND_EXTRACT | FILECOMMAND_ADD_TO_ZIP | FILECOMMAND_DISK_PROPERTIES, true);
	pFile->AddSeparator();
	pFile->Add("E&xit", this, &ExploreForm::OnExit);

	ContextMenu *pEdit = this->Menu.Add("&Edit");
	this->Files.AddTo(pEdit, FILECOMMAND_CUT | FILECOMMAND_COPY | FILECOMMAND_PASTE | FILECOMMAND_COPY_NAME | FILECOMMAND_COPY_PATH, true);

	ContextMenu *pView = this->Menu.Add("&View");
	pView->Opening.Add(this, &ExploreForm::OnViewOpening);
	pView->Add("&Up one directory", this, &ExploreForm::OnUp);
	pView->Add("&Go to a path", this, &ExploreForm::OnAddress)->SetShortcut(KEY_L, KEYMOD_CTRL);
	pView->Add("&Refresh", this, &ExploreForm::OnRefresh)->SetShortcut(KEY_F5, 0);
	pView->AddSeparator();
	this->pExtensionsItem = pView->Add("&Extensions of shortcuts", this, &ExploreForm::OnShowExtensions);

	ContextMenu *pHelp = this->Menu.Add("&Help");
	pHelp->Add("&Keys", this, &ExploreForm::OnKeys)->SetShortcut(KEY_F1, 0);
	pHelp->AddSeparator();
	pHelp->Add("&About " TOS_APP_NAME, this, &ExploreForm::OnAbout);
	this->SetMainMenu(&this->Menu);

	this->Files.AddTo(&this->ItemMenu, FILECOMMANDS_ITEM, false);
	this->Files.AddTo(&this->DiskMenu, FILECOMMAND_OPEN | FILECOMMAND_PASTE | FILECOMMAND_COPY_PATH | FILECOMMAND_NEW_DIRECTORY
		| FILECOMMAND_DISK_PROPERTIES, false);

	this->Status.SetText("Ready");
	this->iCountPanel = this->Status.AddPanel(110);
	this->iDiskPanel = this->Status.AddPanel(170);
	this->SetStatusBar(&this->Status);

	//The bar with Up, Refresh and the path, then the tree and the list.
	const Rect rContent = this->ContentRect();
	this->Up.SetText("&Up");
	this->Up.SetBounds(rContent.iX + 6, rContent.iY + 4, 60, 24);
	this->Up.SetTabStop(false);
	this->Up.Click.Add(this, &ExploreForm::OnUp);
	this->Reload.SetText("&Refresh");
	this->Reload.SetBounds(rContent.iX + 70, rContent.iY + 4, 72, 24);
	this->Reload.SetTabStop(false);
	this->Reload.Click.Add(this, &ExploreForm::OnRefresh);
	this->Address.SetMaxLength(MAX_PATH_SIZE - 1);

	AppSettings Settings("Explore");
	this->iTreeWidth = Settings.Get("treeWidth", TREE_WIDTH);
	this->Bar.Moved.Add(this, &ExploreForm::OnBar);
	this->Tree.AfterSelect.Add(this, &ExploreForm::OnTreeSelect);
	this->DiskTimer.Tick.Add(this, &ExploreForm::OnDiskTimer);
	this->DiskTimer.SetInterval(DISK_TIME);
	this->DiskTimer.Start();
	this->Tree.BeforeExpand.Add(this, &ExploreForm::OnTreeExpand);
	this->Tree.SetContextMenu(&this->ItemMenu);
	this->Tree.SetAllowDropFiles(true);
	this->Tree.SetMultiSelect(true);
	this->Tree.ItemDrag.Add(this, &ExploreForm::OnItemDrag);
	this->Tree.DragOver.Add(this, &ExploreForm::OnDragOver);
	this->Tree.DragDrop.Add(this, &ExploreForm::OnDragDrop);
	const int iTimeWidth = Painter::TextWidth("0") * (Application::Prefs()->FileTimeWidth() + 2) + 8;
	this->List.AddColumn("Name", 0);
	this->List.AddColumn("Size", Settings.Get(gWidthSettings[COLUMN_SIZE], gWidths[COLUMN_SIZE]), true);
	this->List.AddColumn("Type", Settings.Get(gWidthSettings[COLUMN_TYPE], gWidths[COLUMN_TYPE]));
	this->List.AddColumn("Modified", Settings.Get(gWidthSettings[COLUMN_MODIFIED], iTimeWidth));
	this->List.SetColumnUnits(COLUMN_SIZE);
	const int iSort = Settings.Get("sortColumn", COLUMN_NAME);
	this->List.SetSort((iSort >= 0 && iSort < COLUMNS) ? iSort : COLUMN_NAME, Settings.Get("sortDown", 0) != 0);
	this->List.SelectedRowChanged.Add(this, &ExploreForm::OnListSelect);
	this->List.RowActivated.Add(this, &ExploreForm::OnListActivate);
	this->List.SortClicked.Add(this, &ExploreForm::OnListSort);
	this->List.ColumnResized.Add(this, &ExploreForm::OnColumnResized);
	this->List.SetContextMenu(&this->ItemMenu);
	this->List.SetMultiSelect(true);
	this->List.SetAllowDropFiles(true);
	this->List.ItemDrag.Add(this, &ExploreForm::OnItemDrag);
	this->List.DragOver.Add(this, &ExploreForm::OnDragOver);
	this->List.DragDrop.Add(this, &ExploreForm::OnDragDrop);

	this->Add(&this->Up);
	this->Add(&this->Reload);
	this->Add(&this->Address);
	this->Add(&this->Tree);
	this->Add(&this->Bar);
	this->Add(&this->List);
	this->PlaceControls();
	this->StartWatching();
}

ExploreForm::~ExploreForm(void)
{
	free(this->pItems);
}

void ExploreForm::PlaceControls(void)
{
	const Rect rContent = this->ContentRect();
	const int iTop = rContent.iY + TOOLBAR_HEIGHT;
	const int iHeight = rContent.iHeight - TOOLBAR_HEIGHT;
	const int iMost = rContent.iWidth - MIN_LIST_WIDTH - SPLITTER_SIZE;
	int iTree = (this->iTreeWidth > iMost) ? iMost : this->iTreeWidth;
	iTree = (iTree < MIN_TREE_WIDTH) ? MIN_TREE_WIDTH : iTree;
	this->Address.SetBounds(rContent.iX + 150, rContent.iY + 4, rContent.iWidth - 156, 24);
	this->Tree.SetBounds(rContent.iX, iTop, iTree, iHeight);
	this->Bar.SetLimits(rContent.iX + MIN_TREE_WIDTH, rContent.iX + iMost);
	this->Bar.SetBounds(rContent.iX + iTree, iTop, SPLITTER_SIZE, iHeight);
	const int iLeft = iTree + SPLITTER_SIZE;
	this->List.SetBounds(rContent.iX + iLeft, iTop, rContent.iWidth - iLeft, iHeight);
}

void ExploreForm::OnResize(void)
{
	Form::OnResize();
	this->PlaceControls();
}

void ExploreForm::OnBar(Component *pSender)
{
	this->iTreeWidth = this->Bar.Position() - this->ContentRect().iX;
	this->PlaceControls();
	this->SaveView();
}

void ExploreForm::OnColumnResized(Component *pSender)
{
	this->SaveView();
}

void ExploreForm::SaveView(void)
{
	AppSettings Settings("Explore");
	Settings.Set("treeWidth", this->iTreeWidth);
	for(int iColumn = COLUMN_SIZE; iColumn < COLUMNS; iColumn++)
	{
		Settings.Set(gWidthSettings[iColumn], this->List.ColumnWidth(iColumn));
	}
	Settings.Set("sortColumn", this->List.SortColumn());
	Settings.Set("sortDown", this->List.SortDown() ? 1 : 0);
	(void)Settings.Save();	//On a CD it can not be kept.
}

void ExploreForm::Start(const char *sStart)
{
	this->UpdateDisks();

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
	FilePaths::Join(sOut, sParent, pNode->Text());
	free(sParent);
}

static TreeNode *FindChild(TreeNode *pNode, const char *sName)
{
	TreeNode *pChild = pNode->FirstChild();
	while(pChild && strcmpi(pChild->Text(), sName) != 0)
	{
		pChild = pChild->Next();
	}
	return pChild;
}

//With bRead, directories that the tree does not have yet are read. The tree is only right about those that are open.
TreeNode *ExploreForm::FindNode(const char *sPath, bool bRead)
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

		TreeNode *pChild = FindChild(pNode, sName);
		if(!pChild && bRead)
		{
			this->UpdateDirectories(pNode);
			pChild = FindChild(pNode, sName);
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
		this->UpdateDirectories(pNode); //Also if it was open before: it can have changed since.
	}
}

void ExploreForm::OnTreeSelect(Component *pSender)
{
	TreeNode *pNode = this->Tree.SelectedNode();
	this->Tree.SetContextMenu((pNode && !pNode->Parent()) ? &this->DiskMenu : &this->ItemMenu);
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

//With bQuiet, it does not say why it failed.
bool ExploreForm::Navigate(const char *sPath, bool bQuiet)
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
		if(!bQuiet)
		{
			this->Fail("Could not open", sNew);
		}
		return false;
	}

	strcpy(this->sDirectory, sNew);
	this->Address.SetText(this->sDirectory);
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
		this->UpdateDirectories(pNode); //For the "+", which it only has with directories in it.
		this->Tree.EnsureVisible(pNode);
	}
	this->bSyncing = false;
	this->UpdateStatus();
	return true;
}

//What is in the current directory, in the order of the list. False if it could not be read. Free *pOut.
bool ExploreForm::ReadItems(SYSFILEINFO **pOut, int *iOut)
{
	SYSFILEINFO *pItems = NULL;
	int iItemCount = 0;
	int iSpace = 0;
	bool bResult = true;

	SYSFILEINFO Batch[8];
	uint uPosition = 0;
	while(true)
	{
		const uint uCount = FileSystem::ReadDirectory(this->sDirectory, &uPosition, Batch, 8);
		if(uCount == 0 || uCount == FILE_ERROR)
		{
			bResult = (uCount == 0);
			break;
		}
		for(uint uItem = 0; uItem < uCount; uItem++)
		{
			if(iItemCount >= iSpace)
			{
				SYSFILEINFO *pNew = (SYSFILEINFO *)realloc(pItems, (iSpace + 64) * sizeof(SYSFILEINFO));
				if(!pNew)
				{
					break;
				}
				iSpace += 64;
				pItems = pNew;
			}
			pItems[iItemCount++] = Batch[uItem];
		}
	}
	if(!bResult)
	{
		free(pItems);
		pItems = NULL;
		iItemCount = 0;
	}
	this->SortItems(pItems, iItemCount);
	*pOut = pItems;
	*iOut = iItemCount;
	return bResult;
}

static int CompareTimes(const SYSFILETIME *pA, const SYSFILETIME *pB)
{
	const int iA[6] = { pA->uYear, pA->uMonth, pA->uDay, pA->uHour, pA->uMinute, pA->uSecond };
	const int iB[6] = { pB->uYear, pB->uMonth, pB->uDay, pB->uHour, pB->uMinute, pB->uSecond };
	int iPart = 0;
	while(iPart < 5 && iA[iPart] == iB[iPart])
	{
		iPart++;
	}
	return iA[iPart] - iB[iPart];
}

//Directories first, then by the column that the user chose, and items that are the same there by name.
bool ExploreForm::Before(const SYSFILEINFO *pA, const SYSFILEINFO *pB)
{
	const bool bDirectoryA = (pA->uAttributes & FILEATTRIB_DIRECTORY) != 0;
	const bool bDirectoryB = (pB->uAttributes & FILEATTRIB_DIRECTORY) != 0;
	if(bDirectoryA != bDirectoryB)
	{
		return bDirectoryA;
	}
	int iCompare = 0;
	const int iColumn = this->List.SortColumn();
	if(iColumn == COLUMN_SIZE)
	{
		iCompare = (pA->uSize < pB->uSize) ? -1 : (pA->uSize > pB->uSize) ? 1 : 0;
	}
	else if(iColumn == COLUMN_TYPE)
	{
		char sA[FILE_MAX_NAME + 8];
		char sB[FILE_MAX_NAME + 8];
		FilePaths::TypeText(pA, sA, sizeof(sA));
		FilePaths::TypeText(pB, sB, sizeof(sB));
		iCompare = strcmpi(sA, sB);
	}
	else if(iColumn == COLUMN_MODIFIED)
	{
		iCompare = CompareTimes(&pA->Modified, &pB->Modified);
	}
	if(iCompare == 0)
	{
		const int iNames = strcmpi(pA->sName, pB->sName);
		return (iColumn == COLUMN_NAME && this->List.SortDown()) ? iNames > 0 : iNames < 0;
	}
	return this->List.SortDown() ? iCompare > 0 : iCompare < 0;
}

//A merge sort: pieces of one, two, four and so on that are in order become one that is.
void ExploreForm::SortItems(SYSFILEINFO *pFiles, int iCount)
{
	SYSFILEINFO *pOther = (iCount > 1) ? (SYSFILEINFO *)malloc(iCount * sizeof(SYSFILEINFO)) : NULL;
	if(!pOther)
	{
		return;
	}
	for(int iPiece = 1; iPiece < iCount; iPiece *= 2)
	{
		for(int iStart = 0; iStart < iCount; iStart += 2 * iPiece)
		{
			const int iMiddle = (iStart + iPiece < iCount) ? iStart + iPiece : iCount;
			const int iEnd = (iStart + 2 * iPiece < iCount) ? iStart + 2 * iPiece : iCount;
			int iLeft = iStart;
			int iRight = iMiddle;
			for(int iTo = iStart; iTo < iEnd; iTo++)
			{
				const bool bRight = iLeft >= iMiddle || (iRight < iEnd && this->Before(&pFiles[iRight], &pFiles[iLeft]));
				pOther[iTo] = bRight ? pFiles[iRight++] : pFiles[iLeft++];
			}
		}
		memcpy(pFiles, pOther, iCount * sizeof(SYSFILEINFO));
	}
	free(pOther);
}

void ExploreForm::FillList(void)
{
	char sText[FILE_MAX_NAME + 8];
	this->List.SetRowCount(this->iItemCount);
	for(int iItem = 0; iItem < this->iItemCount; iItem++)
	{
		const SYSFILEINFO *pInfo = &this->pItems[iItem];
		const bool bDirectory = (pInfo->uAttributes & FILEATTRIB_DIRECTORY) != 0;
		this->List.SetRowIcon(iItem, bDirectory ? ICON_DIRECTORY : FilePaths::IsApplication(pInfo->sName) ? ICON_APPLICATION : ICON_FILE);
		if(bDirectory)
		{
			strcpy(sText, pInfo->sName);
		}
		else{
			FilePaths::DisplayName(pInfo->sName, sText);
		}
		this->List.SetCell(iItem, COLUMN_NAME, sText);
		sText[0] = '\0';
		if(!bDirectory)
		{
			FileSizeText(sText, sizeof(sText), pInfo->uSize);
		}
		this->List.SetCell(iItem, COLUMN_SIZE, sText);
		FilePaths::TypeText(pInfo, sText, sizeof(sText));
		this->List.SetCell(iItem, COLUMN_TYPE, sText);
		Application::Prefs()->FormatFileTime(&pInfo->Modified, sText, sizeof(sText));
		this->List.SetCell(iItem, COLUMN_MODIFIED, sText);
	}
}

//The same files, in another order.
void ExploreForm::OnListSort(Component *pSender)
{
	(void)this->UpdateList();
	this->SaveView();
}

//The current directory is another one.
void ExploreForm::LoadList(void)
{
	free(this->pItems);
	this->pItems = NULL;
	this->iItemCount = 0;
	(void)this->ReadItems(&this->pItems, &this->iItemCount);
	strcpy(this->sListed, this->sDirectory);

	this->List.SetRowCount(0);
	this->FillList();
	if(this->iItemCount > 0)
	{
		this->List.SetSelectedRow(0);
	}
}

void ExploreForm::SelectName(const char *sName)
{
	for(int iItem = 0; iItem < this->iItemCount; iItem++)
	{
		if(strcmpi(this->pItems[iItem].sName, sName) == 0)
		{
			this->List.SetSelectedRow(iItem);
			return;
		}
	}
}

void ExploreForm::UpdateStatus(void)
{
	char sText[MAX_PATH_SIZE];
	const int iCount = this->List.SelectedCount();
	const int iSelected = this->List.SelectedRow();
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
	this->UpdatePanels();
}

//How many items there are, and the disk.
void ExploreForm::UpdatePanels(void)
{
	char sText[MAX_PATH_SIZE];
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
	this->Open(this->List.SelectedRow());
}

bool ExploreForm::TreeIsSource(void)
{
	return this->Tree.Focused();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The commands:

void ExploreForm::OnViewOpening(Component *pSender)
{
	this->pExtensionsItem->SetChecked(Shortcut::ShowExtensions());
}

//For Desktop too: the setting is one of its own.
void ExploreForm::OnShowExtensions(Component *pSender)
{
	if(!Shortcut::SetShowExtensions(!Shortcut::ShowExtensions()))
	{
		this->Fail("Could not write", "AppData\\Desktop\\Settings.yaml");
		return;
	}
	this->FillList();
}

void ExploreForm::OnAddress(Component *pSender)
{
	this->Address.Focus();
	this->Address.SelectAll();
}

void ExploreForm::OnExit(Component *pSender)
{
	this->Close();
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
		"Ctrl+V cut, copy and paste files, Ctrl+Shift+C copies their paths. Ctrl+L goes to the path at the top, where you can type another one.", "Keys", MB_OK, ICON_INFORMATION);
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
	if(this->Address.Focused() && pKey->uKey == KEY_RETURN)
	{
		this->OpenAddress();
		return true;
	}
	if(this->Address.Focused() && pKey->uKey == KEY_ESCAPE)
	{
		this->Address.SetText(this->sDirectory);
		this->List.Focus();
		return true;
	}
	if(pKey->uKey == KEY_BACKSPACE && !(pKey->uModifiers & (KEYMOD_CTRL | KEYMOD_ALT)))
	{
		this->GoUp();
		return true;
	}
	return Form::OnKeyDown(pKey);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
