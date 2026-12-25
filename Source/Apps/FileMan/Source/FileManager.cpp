////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILEMANAGER_CPP_
#define _FILEMANAGER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The layout, the drawing and the input of File Manager, and reading the disks, the directory tree and the file list.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/Application/API.h"

#include "FileManager.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static int Min(int iA, int iB) { return (iA < iB) ? iA : iB; }
static int Max(int iA, int iB) { return (iA > iB) ? iA : iB; }

//Directories first, then by name.
static int CompareItems(const LISTITEM *pA, const LISTITEM *pB)
{
	const bool bDirectoryA = (pA->Info.uAttributes & FILEATTRIB_DIRECTORY) != 0;
	const bool bDirectoryB = (pB->Info.uAttributes & FILEATTRIB_DIRECTORY) != 0;
	if(bDirectoryA != bDirectoryB)
	{
		return bDirectoryA ? -1 : 1;
	}
	return strcmpi(pA->Info.sName, pB->Info.sName);
}

static void SortItems(LISTITEM *pItems, int iCount)
{
	//Shell sort: no recursion, and fast enough for a few thousand files.
	for(int iGap = iCount / 2; iGap > 0; iGap /= 2)
	{
		for(int iItem = iGap; iItem < iCount; iItem++)
		{
			LISTITEM Item = pItems[iItem];
			int iPos = iItem;
			for(; iPos >= iGap && CompareItems(&pItems[iPos - iGap], &Item) > 0; iPos -= iGap)
			{
				pItems[iPos] = pItems[iPos - iGap];
			}
			pItems[iPos] = Item;
		}
	}
}

static void SortNames(char **sNames, int iCount)
{
	for(int iGap = iCount / 2; iGap > 0; iGap /= 2)
	{
		for(int iItem = iGap; iItem < iCount; iItem++)
		{
			char *sName = sNames[iItem];
			int iPos = iItem;
			for(; iPos >= iGap && strcmpi(sNames[iPos - iGap], sName) > 0; iPos -= iGap)
			{
				sNames[iPos] = sNames[iPos - iGap];
			}
			sNames[iPos] = sName;
		}
	}
}

//True if sPath is sDirectory, or is inside of it.
static bool IsInside(const char *sPath, const char *sDirectory)
{
	const uint uLength = strlen(sDirectory);
	if(strnicmp(sPath, sDirectory, uLength) != 0)
	{
		return false;
	}
	return sPath[uLength] == '\0' || sPath[uLength] == '\\' || (uLength > 0 && sDirectory[uLength - 1] == '\\');
}

static bool IsApplication(const char *sName)
{
	const int iDot = LastIndexOf(sName, '.');
	return iDot >= 0 && strcmpi(sName + iDot, APPLICATION_EXTENSION) == 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FileManager::Initialize(int iWidth, int iHeight, const char *sStartDirectory)
{
	this->pPrefs = new Preferences();
	this->iWidth = iWidth;
	this->iHeight = iHeight;
	this->pItems = NULL;
	this->iItemCount = 0;
	this->iItemSpace = 0;
	this->sClipboard = NULL;
	this->iClipCount = 0;
	this->bClipCut = false;
	this->bDragging = false;
	this->bDragShown = false;
	this->bPressPending = false;
	this->iLastClickItem = -1;
	this->uLastClickTicks = 0;
	this->iFocus = FOCUS_LIST;
	this->iTreeCursor = -1;
	this->iTreeTop = 0;
	this->iDropNode = -1;
	this->iDropItem = -1;

	this->pNodes = (TREENODE *)calloc(MAX_TREE_NODES, sizeof(TREENODE));
	this->pDragSave = (uint *)calloc(MAX_DRAG_WIDTH * LABEL_HEIGHT, sizeof(uint));
	if(!this->pNodes || !this->pDragSave || !this->Screen.Initialize(iWidth, iHeight))
	{
		return false;
	}
	this->UI.Initialize(&this->Screen);

	this->Layout();
	this->LoadDisks();
	this->BuildTree();

	//Start on the first hard disk, there is always at least the boot disk.
	char sStart[4] = "X:\\";
	for(int iDisk = this->iDiskCount - 1; iDisk >= 0; iDisk--)
	{
		if(this->Disks[iDisk].uType == DISKTYPE_HARD || sStart[0] == 'X')
		{
			sStart[0] = this->Disks[iDisk].cLetter;
		}
	}
	if(!sStartDirectory[0] || !this->Navigate(sStartDirectory))
	{
		this->Navigate(sStart);
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::Destroy(void)
{
	delete this->pPrefs;
	this->pPrefs = NULL;
	this->FreePaths(this->sClipboard, this->iClipCount);
	this->sClipboard = NULL;
	this->iClipCount = 0;
	free(this->pItems);
	free(this->pNodes);
	free(this->pDragSave);
	this->pItems = NULL;
	this->pNodes = NULL;
	this->pDragSave = NULL;
	this->Screen.Destroy();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::Run(void)
{
	Keyboard::KillCommand(false);
	Mouse::ShowPointer();
	this->bExit = false;
	this->Draw();

	while(!this->bExit)
	{
		WaitForInput();

		//CTRL+C is not a key in TediOS, it only sets this.
		if(Keyboard::KillCommand())
		{
			Keyboard::KillCommand(false);
			this->DoAction(ACTION_COPY, -1);
		}

		KEYPRESS Key;
		while(!this->bExit && Keyboard::TryGetKey(&Key))
		{
			this->HandleKey(&Key);
		}

		MOUSEEVENT Event;
		while(!this->bExit && Mouse::TryGetEvent(&Event))
		{
			this->HandleMouse(&Event);
		}

		if(this->bDirty && !this->bExit)
		{
			this->Draw();
		}
	}

	Mouse::HidePointer();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Layout and drawing:

void FileManager::Layout(void)
{
	this->iPaneTop = TITLE_HEIGHT + TOOLBAR_HEIGHT;
	this->iPaneBottom = this->iHeight - STATUS_HEIGHT;
	this->iTreeWidth = this->iWidth * 28 / 100;
	this->iListX = this->iTreeWidth + 4;
	this->iListRowsTop = this->iPaneTop + HEADER_HEIGHT;
	this->iTreeRows = (this->iPaneBottom - this->iPaneTop - 4) / ROW_HEIGHT;
	this->iListRows = (this->iPaneBottom - this->iListRowsTop - 4) / ROW_HEIGHT;

	const int iListRight = this->iWidth - SCROLL_WIDTH;
	this->iDateX = iListRight - 8 - (int)this->pPrefs->FileTimeWidth() * GRAPHICS_FONT_WIDTH;
	this->iSizeRight = this->iDateX - 24;
	this->iNameWidth = this->iSizeRight - 12 * GRAPHICS_FONT_WIDTH - (this->iListX + 26);

	static const struct { const char *sText; FILEMANAGERACTION Action; } Toolbar[] = {
		{"Up", ACTION_UP}, {"New directory", ACTION_NEWDIRECTORY}, {"Rename", ACTION_RENAME}, {"Delete", ACTION_DELETE},
		{"Copy", ACTION_COPY}, {"Cut", ACTION_CUT}, {"Paste", ACTION_PASTE}, {"Refresh", ACTION_REFRESH},
		{"About", ACTION_ABOUT}, {"Exit", ACTION_EXIT}
	};

	int iX = 6;
	this->iButtonCount = sizeof(Toolbar) / sizeof(Toolbar[0]);
	for(int iButton = 0; iButton < this->iButtonCount; iButton++)
	{
		this->Buttons[iButton].sText = Toolbar[iButton].sText;
		this->Buttons[iButton].Action = Toolbar[iButton].Action;
		this->Buttons[iButton].iX = iX;
		this->Buttons[iButton].iWidth = strlen(Toolbar[iButton].sText) * GRAPHICS_FONT_WIDTH + 18; //All of them fit in 640 pixels.
		iX += this->Buttons[iButton].iWidth + 3;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::Draw(void)
{
	this->DrawTitle();
	this->DrawToolbar();
	this->DrawTree();
	this->DrawList();
	this->DrawStatus();
	this->Screen.Show();

	this->bDirty = false;
	this->bDragShown = false; //It has been drawn over.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::DrawTitle(void)
{
	char sText[MAX_PATH_SIZE + 16];
	snprintf(sText, sizeof(sText), "File Manager - %s", this->sDirectory);

	this->Screen.FillRect(0, 0, this->iWidth, TITLE_HEIGHT, COLOR_TITLE);
	this->Screen.DrawTextFit(8, (TITLE_HEIGHT - GRAPHICS_FONT_HEIGHT) / 2, sText, COLOR_TITLE_TEXT, this->iWidth - 16);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::DrawButton(int iX, int iY, int iWidth, int iHeight, const char *sText, bool bEnabled, bool bPressed)
{
	this->UI.DrawButton(iX, iY, iWidth, iHeight, sText, bEnabled, bPressed);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::DrawToolbar(void)
{
	this->Screen.FillRect(0, TITLE_HEIGHT, this->iWidth, TOOLBAR_HEIGHT, COLOR_FACE);
	this->Screen.FillRect(0, this->iPaneTop - 1, this->iWidth, 1, COLOR_BORDER);

	for(int iButton = 0; iButton < this->iButtonCount; iButton++)
	{
		const TOOLBUTTON *pButton = &this->Buttons[iButton];
		this->DrawButton(pButton->iX, TITLE_HEIGHT + 4, pButton->iWidth, TOOLBAR_HEIGHT - 9, pButton->sText,
			this->IsEnabled(pButton->Action), false);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::DrawScrollBar(int iX, int iY, int iHeight, int iTotal, int iVisible, int iTop)
{
	this->Screen.FillRect(iX, iY, SCROLL_WIDTH, iHeight, COLOR_SCROLL);
	if(iTotal <= iVisible)
	{
		return;
	}

	const int iThumb = Max(20, iHeight * iVisible / iTotal);
	const int iThumbY = iY + (iHeight - iThumb) * iTop / (iTotal - iVisible);
	this->Screen.FillRect(iX + 3, iThumbY, SCROLL_WIDTH - 6, iThumb, COLOR_THUMB);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::DrawIcon(int iX, int iY, const SYSFILEINFO *pInfo)
{
	if(pInfo->uAttributes & FILEATTRIB_DIRECTORY)
	{
		this->Screen.FillRect(iX, iY + 3, 7, 3, RGB(224, 168, 40));
		this->Screen.FillRect(iX, iY + 5, 16, 10, RGB(255, 204, 72));
		this->Screen.DrawRect(iX, iY + 5, 16, 10, RGB(200, 140, 20));
		return;
	}

	this->Screen.FillRect(iX + 2, iY + 1, 12, 14, RGB(255, 255, 255));
	this->Screen.DrawRect(iX + 2, iY + 1, 12, 14, COLOR_GRAY_TEXT);
	if(IsApplication(pInfo->sName))
	{
		this->Screen.FillRect(iX + 4, iY + 3, 8, 3, COLOR_SELECT);
		this->Screen.FillRect(iX + 4, iY + 8, 8, 5, RGB(96, 160, 224));
	}
	else{
		for(int iLine = 0; iLine < 3; iLine++)
		{
			this->Screen.FillRect(iX + 4, iY + 5 + iLine * 3, 8, 1, COLOR_THUMB);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::DrawDiskIcon(int iX, int iY, const SYSDISKINFO *pDisk)
{
	if(pDisk->uType == DISKTYPE_CD)
	{
		this->Screen.DrawCircle(iX + 8, iY + 8, 7, COLOR_GRAY_TEXT);
		this->Screen.DrawCircle(iX + 8, iY + 8, 2, COLOR_GRAY_TEXT);
		return;
	}

	const uint uColor = (pDisk->uType == DISKTYPE_BOOT) ? RGB(150, 180, 220) : RGB(190, 190, 190);
	this->Screen.FillRect(iX, iY + 4, 16, 9, uColor);
	this->Screen.DrawRect(iX, iY + 4, 16, 9, COLOR_GRAY_TEXT);
	this->Screen.FillRect(iX + 11, iY + 9, 3, 2, RGB(0, 176, 0));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::DrawTree(void)
{
	const int iRowWidth = this->iTreeWidth - SCROLL_WIDTH;
	this->Screen.FillRect(0, this->iPaneTop, this->iTreeWidth, this->iPaneBottom - this->iPaneTop, COLOR_WINDOW);
	this->Screen.FillRect(this->iTreeWidth, this->iPaneTop, this->iListX - this->iTreeWidth, this->iPaneBottom - this->iPaneTop, COLOR_FACE);

	for(int iRow = 0; iRow < this->iTreeRows; iRow++)
	{
		const int iNode = this->iTreeTop + iRow;
		if(iNode >= this->iNodeCount)
		{
			break;
		}
		const TREENODE *pNode = &this->pNodes[iNode];
		const int iY = this->iPaneTop + 2 + iRow * ROW_HEIGHT;
		const int iX = 4 + pNode->uDepth * TREE_INDENT;

		uint uText = COLOR_TEXT;
		if(iNode == this->iDropNode)
		{
			this->Screen.FillRect(0, iY, iRowWidth, ROW_HEIGHT, COLOR_DROP);
		}
		else if(iNode == this->iTreeCursor)
		{
			const bool bFocus = (this->iFocus == FOCUS_TREE);
			this->Screen.FillRect(0, iY, iRowWidth, ROW_HEIGHT, bFocus ? COLOR_SELECT : COLOR_SELECT_DIM);
			uText = bFocus ? COLOR_SELECT_TEXT : COLOR_TEXT;
		}

		if(!pNode->bEmpty)
		{
			this->Screen.DrawChar(iX, iY + 1, pNode->bExpanded ? 0x1F : 0x10, (uText == COLOR_TEXT) ? COLOR_GRAY_TEXT : uText, 1);
		}

		char sText[FILE_MAX_NAME + 16];
		if(pNode->uDepth == 0)
		{
			const SYSDISKINFO *pDisk = &this->Disks[pNode->iDisk];
			this->DrawDiskIcon(iX + 12, iY + 1, pDisk);
			snprintf(sText, sizeof(sText), "%s %s", pNode->sName,
				(pDisk->uType == DISKTYPE_CD) ? "CD" : (pDisk->uType == DISKTYPE_BOOT) ? "Boot disk" : "Hard disk");
		}
		else{
			SYSFILEINFO Info;
			Info.uAttributes = FILEATTRIB_DIRECTORY;
			this->DrawIcon(iX + 12, iY + 1, &Info);
			strcpy(sText, pNode->sName);
		}
		this->Screen.DrawTextFit(iX + 32, iY + 1, sText, uText, iRowWidth - (iX + 32) - 2);
	}

	this->DrawScrollBar(this->iTreeWidth - SCROLL_WIDTH, this->iPaneTop, this->iPaneBottom - this->iPaneTop,
		this->iNodeCount, this->iTreeRows, this->iTreeTop);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::DrawList(void)
{
	const int iRowWidth = this->iWidth - SCROLL_WIDTH - this->iListX;
	this->Screen.FillRect(this->iListX, this->iPaneTop, this->iWidth - this->iListX, this->iPaneBottom - this->iPaneTop, COLOR_WINDOW);

	this->Screen.FillRect(this->iListX, this->iPaneTop, iRowWidth, HEADER_HEIGHT, COLOR_HEADER);
	this->Screen.FillRect(this->iListX, this->iListRowsTop - 1, iRowWidth, 1, COLOR_BORDER);
	this->Screen.DrawText(this->iListX + 26, this->iPaneTop + 2, "Name", COLOR_TEXT, 1);
	this->Screen.DrawText(this->iSizeRight - 4 * GRAPHICS_FONT_WIDTH, this->iPaneTop + 2, "Size", COLOR_TEXT, 1);
	this->Screen.DrawText(this->iDateX, this->iPaneTop + 2, "Modified", COLOR_TEXT, 1);

	if(this->sListError[0])
	{
		this->Screen.DrawTextFit(this->iListX + 8, this->iListRowsTop + 8, this->sListError, COLOR_ERROR, iRowWidth - 16);
	}
	else if(this->iItemCount == 0)
	{
		this->Screen.DrawText(this->iListX + 8, this->iListRowsTop + 8, "This directory is empty.", COLOR_GRAY_TEXT, 1);
	}

	for(int iRow = 0; iRow < this->iListRows; iRow++)
	{
		const int iItem = this->iListTop + iRow;
		if(iItem >= this->iItemCount)
		{
			break;
		}
		const LISTITEM *pItem = &this->pItems[iItem];
		const int iY = this->iListRowsTop + 2 + iRow * ROW_HEIGHT;

		uint uText = COLOR_TEXT;
		if(iItem == this->iDropItem)
		{
			this->Screen.FillRect(this->iListX, iY, iRowWidth, ROW_HEIGHT, COLOR_DROP);
		}
		else if(pItem->bSelected)
		{
			const bool bFocus = (this->iFocus == FOCUS_LIST);
			this->Screen.FillRect(this->iListX, iY, iRowWidth, ROW_HEIGHT, bFocus ? COLOR_SELECT : COLOR_SELECT_DIM);
			uText = bFocus ? COLOR_SELECT_TEXT : COLOR_TEXT;
		}
		if(iItem == this->iCursor && this->iFocus == FOCUS_LIST)
		{
			this->Screen.DrawRect(this->iListX, iY, iRowWidth, ROW_HEIGHT, pItem->bSelected ? COLOR_SELECT_DIM : COLOR_SELECT);
		}

		this->DrawIcon(this->iListX + 6, iY + 1, &pItem->Info);
		this->Screen.DrawTextFit(this->iListX + 26, iY + 1, pItem->Info.sName, uText, this->iNameWidth);

		char sText[32];
		if(!(pItem->Info.uAttributes & FILEATTRIB_DIRECTORY))
		{
			FriendlySize(sText, sizeof(sText), pItem->Info.uSize, (pItem->Info.uSize < 1024) ? 0 : 1);
			this->Screen.DrawText(this->iSizeRight - (int)strlen(sText) * GRAPHICS_FONT_WIDTH, iY + 1, sText, uText, 1);
		}

		char sModified[PREFERENCES_TEXT_SIZE];
		this->pPrefs->FormatFileTime(&pItem->Info.Modified, sModified, sizeof(sModified));
		this->Screen.DrawText(this->iDateX, iY + 1, sModified, uText, 1);
	}

	this->DrawScrollBar(this->iWidth - SCROLL_WIDTH, this->iListRowsTop, this->iPaneBottom - this->iListRowsTop,
		this->iItemCount, this->iListRows, this->iListTop);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::DrawStatus(void)
{
	const int iY = this->iPaneBottom + (STATUS_HEIGHT - GRAPHICS_FONT_HEIGHT) / 2;
	this->Screen.FillRect(0, this->iPaneBottom, this->iWidth, STATUS_HEIGHT, COLOR_FACE);
	this->Screen.FillRect(0, this->iPaneBottom, this->iWidth, 1, COLOR_BORDER);

	char sLeft[96];
	char sSize[32];
	int iDirectories = 0;
	int iSelected = 0;
	ui64 uSelectedBytes = 0;
	for(int iItem = 0; iItem < this->iItemCount; iItem++)
	{
		const LISTITEM *pItem = &this->pItems[iItem];
		iDirectories += (pItem->Info.uAttributes & FILEATTRIB_DIRECTORY) ? 1 : 0;
		if(pItem->bSelected)
		{
			iSelected++;
			uSelectedBytes += pItem->Info.uSize;
		}
	}

	if(iSelected > 0)
	{
		FriendlySize(sSize, sizeof(sSize), uSelectedBytes, 2);
		snprintf(sLeft, sizeof(sLeft), "%d selected (%s)", iSelected, sSize);
	}
	else{
		snprintf(sLeft, sizeof(sLeft), "%d directories, %d files", iDirectories, this->iItemCount - iDirectories);
	}
	if(this->iClipCount > 0)
	{
		const int iLength = strlen(sLeft);
		snprintf(sLeft + iLength, sizeof(sLeft) - iLength, "    %d %s to paste", this->iClipCount,
			this->bClipCut ? "cut" : "copied");
	}
	this->Screen.DrawText(8, iY, sLeft, COLOR_TEXT, 1);

	char sRight[96];
	const SYSDISKINFO *pDisk = this->CurrentDisk();
	if(!pDisk)
	{
		sRight[0] = '\0';
	}
	else if(pDisk->uType == DISKTYPE_HARD)
	{
		char sCapacity[32];
		FriendlySize(sSize, sizeof(sSize),pDisk->uFree, 2);
		FriendlySize(sCapacity, sizeof(sCapacity), pDisk->uCapacity, 2);
		snprintf(sRight, sizeof(sRight), "%c: %s free of %s", pDisk->cLetter, sSize, sCapacity);
	}
	else{
		snprintf(sRight, sizeof(sRight), "%c: %s, read-only", pDisk->cLetter, (pDisk->uType == DISKTYPE_CD) ? "CD" : "boot disk");
	}
	this->Screen.DrawText(this->iWidth - 8 - (int)strlen(sRight) * GRAPHICS_FONT_WIDTH, iY, sRight, COLOR_TEXT, 1);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FileManager::IsEnabled(FILEMANAGERACTION Action)
{
	const bool bTree = (this->iFocus == FOCUS_TREE);
	const bool bIsRoot = strlen(this->sDirectory) <= 3;
	const int iSelected = this->SelectedCount();
	const bool bHasSource = bTree ? !bIsRoot : (iSelected > 0);

	switch(Action)
	{
		case ACTION_UP:			return !bIsRoot;
		case ACTION_OPEN:		return bTree || (this->iCursor >= 0 && this->iCursor < this->iItemCount);
		case ACTION_NEWDIRECTORY:	return !this->IsReadOnly();
		case ACTION_PASTE:		return !this->IsReadOnly() && this->iClipCount > 0;
		case ACTION_RENAME:		return !this->IsReadOnly() && (bTree ? !bIsRoot : (iSelected == 1));
		case ACTION_DELETE:
		case ACTION_CUT:		return !this->IsReadOnly() && bHasSource;
		case ACTION_COPY:		return bHasSource;
		default:				return true;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Keyboard:

void FileManager::HandleKey(const KEYPRESS *pKey)
{
	const bool bCtrl = (pKey->uModifiers & KEYMOD_CTRL) != 0;
	const bool bShift = (pKey->uModifiers & KEYMOD_SHIFT) != 0;
	const bool bAlt = (pKey->uModifiers & KEYMOD_ALT) != 0;

	this->bDirty = true;

	if(bCtrl)
	{
		switch(pKey->uKey)
		{
			case KEY_X:	this->DoAction(ACTION_CUT, -1); break;
			case KEY_V:	this->DoAction(ACTION_PASTE, -1); break;
			case KEY_N:	if(bShift) this->DoAction(ACTION_NEWDIRECTORY, -1); break;
			case KEY_A:
				for(int iItem = 0; iItem < this->iItemCount; iItem++)
				{
					this->pItems[iItem].bSelected = true;
				}
				this->iFocus = FOCUS_LIST;
				break;
		}
		return;
	}
	if(bAlt)
	{
		if(pKey->uKey == KEY_ARROWUP)
		{
			this->DoAction(ACTION_UP, -1);
		}
		else if(pKey->uKey == KEY_F4)
		{
			this->bExit = true;
		}
		return;
	}

	switch(pKey->uKey)
	{
		case KEY_TAB:		this->iFocus = (this->iFocus == FOCUS_TREE) ? FOCUS_LIST : FOCUS_TREE; return;
		case KEY_ESCAPE:	this->bExit = true; return;
		case KEY_F2:		this->DoAction(ACTION_RENAME, -1); return;
		case KEY_F5:		this->DoAction(ACTION_REFRESH, -1); return;
		case KEY_F7:		this->DoAction(ACTION_NEWDIRECTORY, -1); return;
		case KEY_DELETE:	this->DoAction(ACTION_DELETE, -1); return;
		case KEY_BACKSPACE:	this->DoAction(ACTION_UP, -1); return;
	}

	if(this->iFocus == FOCUS_TREE)
	{
		this->HandleTreeKey(pKey);
	}
	else{
		this->HandleListKey(pKey);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::HandleTreeKey(const KEYPRESS *pKey)
{
	int iNode = this->iTreeCursor;
	if(iNode < 0)
	{
		return;
	}
	char sPath[MAX_PATH_SIZE];

	switch(pKey->uKey)
	{
		case KEY_ARROWUP:	iNode--; break;
		case KEY_ARROWDOWN:	iNode++; break;
		case KEY_PAGEUP:	iNode -= this->iTreeRows - 1; break;
		case KEY_PAGEDOWN:	iNode += this->iTreeRows - 1; break;
		case KEY_HOME:		iNode = 0; break;
		case KEY_END:		iNode = this->iNodeCount - 1; break;
		case KEY_RETURN:
			if(this->pNodes[iNode].bExpanded)
			{
				this->Collapse(iNode);
			}
			else{
				this->Expand(iNode);
			}
			return;
		case KEY_ARROWRIGHT:
			if(!this->pNodes[iNode].bExpanded)
			{
				this->Expand(iNode);
				return;
			}
			if(iNode + 1 >= this->iNodeCount || this->pNodes[iNode + 1].uDepth <= this->pNodes[iNode].uDepth)
			{
				return; //It has no directories.
			}
			iNode++;
			break;
		case KEY_ARROWLEFT:
			if(this->pNodes[iNode].bExpanded && !this->pNodes[iNode].bEmpty)
			{
				this->Collapse(iNode);
				return;
			}
			iNode = this->ParentNode(iNode);
			break;
		default:
			return;
	}

	iNode = Max(0, Min(iNode, this->iNodeCount - 1));
	if(iNode != this->iTreeCursor)
	{
		this->NodePath(iNode, sPath);
		this->Navigate(sPath);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::HandleListKey(const KEYPRESS *pKey)
{
	const bool bShift = (pKey->uModifiers & KEYMOD_SHIFT) != 0;
	const bool bMoves = pKey->uKey == KEY_ARROWUP || pKey->uKey == KEY_ARROWDOWN
		|| pKey->uKey == KEY_PAGEUP || pKey->uKey == KEY_PAGEDOWN;

	if(bMoves && this->iCursor < 0)
	{
		this->MoveCursor(0, bShift); //Nothing had the focus yet, so start at the top.
		return;
	}

	switch(pKey->uKey)
	{
		case KEY_ARROWUP:	this->MoveCursor(this->iCursor - 1, bShift); return;
		case KEY_ARROWDOWN:	this->MoveCursor(this->iCursor + 1, bShift); return;
		case KEY_PAGEUP:	this->MoveCursor(this->iCursor - (this->iListRows - 1), bShift); return;
		case KEY_PAGEDOWN:	this->MoveCursor(this->iCursor + (this->iListRows - 1), bShift); return;
		case KEY_HOME:		this->MoveCursor(0, bShift); return;
		case KEY_END:		this->MoveCursor(this->iItemCount - 1, bShift); return;
		case KEY_RETURN:	this->DoAction(ACTION_OPEN, -1); return;
		case KEY_SPACE:
			if(this->iCursor >= 0 && this->iCursor < this->iItemCount)
			{
				this->pItems[this->iCursor].bSelected = !this->pItems[this->iCursor].bSelected;
				this->iAnchor = this->iCursor;
			}
			return;
	}

	if(pKey->cCharacter > ' ')
	{
		this->JumpToLetter(pKey->cCharacter);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::MoveCursor(int iItem, bool bExtend)
{
	if(this->iItemCount == 0)
	{
		return;
	}
	this->iCursor = Max(0, Min(iItem, this->iItemCount - 1));
	if(bExtend)
	{
		this->SelectRange(this->iAnchor, this->iCursor);
	}
	else{
		this->SelectOnly(this->iCursor);
		this->iAnchor = this->iCursor;
	}
	this->KeepCursorVisible();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::SelectOnly(int iSelect)
{
	for(int iItem = 0; iItem < this->iItemCount; iItem++)
	{
		this->pItems[iItem].bSelected = (iItem == iSelect);
	}
	this->bDirty = true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::SelectRange(int iFrom, int iTo)
{
	if(iFrom < 0)
	{
		iFrom = iTo;
	}
	const int iFirst = Min(iFrom, iTo);
	const int iLast = Max(iFrom, iTo);
	for(int iItem = 0; iItem < this->iItemCount; iItem++)
	{
		this->pItems[iItem].bSelected = (iItem >= iFirst && iItem <= iLast);
	}
	this->bDirty = true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Typing a letter goes to the next name that starts with it.
void FileManager::JumpToLetter(char cLetter)
{
	for(int iStep = 1; iStep <= this->iItemCount; iStep++)
	{
		const int iItem = (this->iCursor + iStep) % this->iItemCount; //From the first item when none has the focus.
		if(ToUpper(this->pItems[iItem].Info.sName[0]) == ToUpper(cLetter))
		{
			this->MoveCursor(iItem, false);
			return;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::ScrollList(int iRows)
{
	this->iListTop = Max(0, Min(this->iListTop + iRows, this->iItemCount - this->iListRows));
	this->bDirty = true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::ScrollTree(int iRows)
{
	this->iTreeTop = Max(0, Min(this->iTreeTop + iRows, this->iNodeCount - this->iTreeRows));
	this->bDirty = true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::KeepCursorVisible(void)
{
	if(this->iCursor < this->iListTop)
	{
		this->iListTop = Max(this->iCursor, 0);
	}
	else if(this->iCursor >= this->iListTop + this->iListRows)
	{
		this->iListTop = this->iCursor - this->iListRows + 1;
	}
	this->bDirty = true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::KeepTreeVisible(void)
{
	if(this->iTreeCursor < 0)
	{
		return;
	}
	if(this->iTreeCursor < this->iTreeTop)
	{
		this->iTreeTop = this->iTreeCursor;
	}
	else if(this->iTreeCursor >= this->iTreeTop + this->iTreeRows)
	{
		this->iTreeTop = this->iTreeCursor - this->iTreeRows + 1;
	}
	this->bDirty = true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Mouse:

int FileManager::TreeRowAt(int iX, int iY)
{
	if(iX < 0 || iX >= this->iTreeWidth - SCROLL_WIDTH || iY < this->iPaneTop + 2 || iY >= this->iPaneBottom)
	{
		return -1;
	}
	const int iNode = this->iTreeTop + (iY - this->iPaneTop - 2) / ROW_HEIGHT;
	return (iNode < this->iNodeCount) ? iNode : -1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int FileManager::ListRowAt(int iX, int iY)
{
	if(iX < this->iListX || iX >= this->iWidth - SCROLL_WIDTH || iY < this->iListRowsTop + 2 || iY >= this->iPaneBottom)
	{
		return -1;
	}
	const int iRow = (iY - this->iListRowsTop - 2) / ROW_HEIGHT;
	const int iItem = this->iListTop + iRow;
	return (iRow < this->iListRows && iItem < this->iItemCount) ? iItem : -1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

FILEMANAGERACTION FileManager::ButtonAt(int iX, int iY)
{
	if(iY < TITLE_HEIGHT + 4 || iY >= TITLE_HEIGHT + TOOLBAR_HEIGHT - 5)
	{
		return ACTION_NONE;
	}
	for(int iButton = 0; iButton < this->iButtonCount; iButton++)
	{
		if(iX >= this->Buttons[iButton].iX && iX < this->Buttons[iButton].iX + this->Buttons[iButton].iWidth)
		{
			return this->Buttons[iButton].Action;
		}
	}
	return ACTION_NONE;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::HandleMouse(const MOUSEEVENT *pEvent)
{
	this->uDragModifiers = pEvent->uModifiers;
	this->HandleMove(pEvent);

	if(pEvent->iWheel)
	{
		this->HandleWheel(pEvent);
	}
	if(pEvent->uChanged & MOUSEBUTTON_LEFT)
	{
		if(pEvent->uButtons & MOUSEBUTTON_LEFT)
		{
			this->HandleLeftDown(pEvent);
		}
		else{
			this->HandleLeftUp(pEvent);
		}
	}
	if(pEvent->uChanged & MOUSEBUTTON_RIGHT)
	{
		if(pEvent->uButtons & MOUSEBUTTON_RIGHT)
		{
			this->HandleRightDown(pEvent);
		}
		else if(this->bDragging && this->bRightDrag)
		{
			this->EndDrag(pEvent->iX, pEvent->iY, true);
		}
		else if(this->bPressPending && this->bPressRight)
		{
			this->bPressPending = false;
			this->ShowContextMenu(pEvent->iX, pEvent->iY, (this->iPressArea == PRESS_LIST) ? this->iPressItem : -1);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::HandleLeftDown(const MOUSEEVENT *pEvent)
{
	const int iX = pEvent->iX;
	const int iY = pEvent->iY;
	const bool bCtrl = (pEvent->uModifiers & KEYMOD_CTRL) != 0;
	const bool bShift = (pEvent->uModifiers & KEYMOD_SHIFT) != 0;
	const uint uTicks = GetTickCount();
	this->bPressPending = false;

	if(iY >= TITLE_HEIGHT && iY < this->iPaneTop)
	{
		const FILEMANAGERACTION Action = this->ButtonAt(iX, iY);
		if(Action != ACTION_NONE && this->IsEnabled(Action))
		{
			this->DoAction(Action, -1);
		}
		return;
	}
	if(iY < this->iPaneTop || iY >= this->iPaneBottom)
	{
		return;
	}

	//The scroll bars jump to where they are clicked.
	if(iX >= this->iTreeWidth - SCROLL_WIDTH && iX < this->iTreeWidth)
	{
		const int iHeight = this->iPaneBottom - this->iPaneTop;
		this->iTreeTop = 0;
		this->ScrollTree((iY - this->iPaneTop) * this->iNodeCount / iHeight - this->iTreeRows / 2);
		return;
	}
	if(iX >= this->iWidth - SCROLL_WIDTH)
	{
		const int iHeight = this->iPaneBottom - this->iListRowsTop;
		this->iListTop = 0;
		this->ScrollList((iY - this->iListRowsTop) * this->iItemCount / iHeight - this->iListRows / 2);
		return;
	}

	if(iX < this->iTreeWidth)
	{
		const int iNode = this->TreeRowAt(iX, iY);
		if(iNode < 0)
		{
			return;
		}
		this->iFocus = FOCUS_TREE;
		this->bDirty = true;

		const int iArrowX = 4 + this->pNodes[iNode].uDepth * TREE_INDENT;
		const bool bDouble = this->bLastClickTree && this->iLastClickItem == iNode && uTicks - this->uLastClickTicks < this->pPrefs->DoubleClickTime();
		this->bLastClickTree = true;
		this->iLastClickItem = bDouble ? -1 : iNode;
		this->uLastClickTicks = uTicks;

		if((iX >= iArrowX && iX < iArrowX + 12) || bDouble)
		{
			if(this->pNodes[iNode].bExpanded)
			{
				this->Collapse(iNode);
			}
			else{
				this->Expand(iNode);
			}
			return;
		}

		char sPath[MAX_PATH_SIZE];
		this->NodePath(iNode, sPath);
		this->Navigate(sPath);
		return;
	}

	if(iX < this->iListX)
	{
		return;
	}

	this->iFocus = FOCUS_LIST;
	this->bDirty = true;
	const int iItem = this->ListRowAt(iX, iY);
	if(iItem < 0)
	{
		if(!bCtrl)
		{
			this->SelectOnly(-1);
		}
		return;
	}

	const bool bDouble = !this->bLastClickTree && this->iLastClickItem == iItem && uTicks - this->uLastClickTicks < this->pPrefs->DoubleClickTime();
	this->bLastClickTree = false;
	this->iLastClickItem = bDouble ? -1 : iItem;
	this->uLastClickTicks = uTicks;
	if(bDouble && !bCtrl && !bShift)
	{
		this->iCursor = iItem;
		this->Open(iItem);
		return;
	}

	this->bSelectOnUp = false;
	this->bDeselectOnUp = false;
	if(bCtrl)
	{
		//Adding happens now, so that it can be dragged. Removing waits: it may be the start of dragging the selection.
		if(this->pItems[iItem].bSelected)
		{
			this->bDeselectOnUp = true;
		}
		this->pItems[iItem].bSelected = true;
		this->iAnchor = iItem;
	}
	else if(bShift)
	{
		this->SelectRange(this->iAnchor, iItem);
	}
	else if(this->pItems[iItem].bSelected)
	{
		this->bSelectOnUp = true; //It may be the start of dragging all of the selected items.
		this->iAnchor = iItem;
	}
	else{
		this->SelectOnly(iItem);
		this->iAnchor = iItem;
	}
	this->iCursor = iItem;

	this->bPressPending = true;
	this->bPressRight = false;
	this->iPressArea = PRESS_LIST;
	this->iPressItem = iItem;
	this->iPressX = iX;
	this->iPressY = iY;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::HandleLeftUp(const MOUSEEVENT *pEvent)
{
	if(this->bDragging && !this->bRightDrag)
	{
		this->EndDrag(pEvent->iX, pEvent->iY, false);
		return;
	}
	if(this->bPressPending && !this->bPressRight && this->bSelectOnUp)
	{
		this->SelectOnly(this->iPressItem);
	}
	else if(this->bPressPending && !this->bPressRight && this->bDeselectOnUp)
	{
		this->pItems[this->iPressItem].bSelected = false;
		this->bDirty = true;
	}
	this->bPressPending = false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::HandleRightDown(const MOUSEEVENT *pEvent)
{
	const int iX = pEvent->iX;
	const int iY = pEvent->iY;
	this->bPressPending = false;
	this->bDirty = true;

	const int iNode = this->TreeRowAt(iX, iY);
	const int iItem = this->ListRowAt(iX, iY);

	if(iNode >= 0)
	{
		char sPath[MAX_PATH_SIZE];
		this->NodePath(iNode, sPath);
		this->Navigate(sPath);
		this->iFocus = FOCUS_TREE;
		this->iPressArea = PRESS_TREE;
	}
	else if(iX >= this->iListX && iX < this->iWidth - SCROLL_WIDTH && iY >= this->iPaneTop && iY < this->iPaneBottom)
	{
		this->iFocus = FOCUS_LIST;
		this->iPressArea = PRESS_LIST;
		if(iItem >= 0 && !this->pItems[iItem].bSelected)
		{
			this->SelectOnly(iItem);
			this->iAnchor = iItem;
		}
		else if(iItem < 0)
		{
			this->SelectOnly(-1);
		}
		if(iItem >= 0)
		{
			this->iCursor = iItem;
		}
	}
	else{
		return;
	}

	this->bPressPending = true;
	this->bPressRight = true;
	this->bSelectOnUp = false;
	this->bDeselectOnUp = false;
	this->iPressItem = iItem;
	this->iPressX = iX;
	this->iPressY = iY;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::HandleMove(const MOUSEEVENT *pEvent)
{
	if(this->bDragging)
	{
		this->MoveDrag(pEvent->iX, pEvent->iY);
		return;
	}

	//Dragging starts once the pointer has moved a little with a button down on a selected item.
	if(this->bPressPending && this->iPressArea == PRESS_LIST && this->iPressItem >= 0
		&& this->iPressItem < this->iItemCount && this->pItems[this->iPressItem].bSelected
		&& (pEvent->uButtons & (this->bPressRight ? MOUSEBUTTON_RIGHT : MOUSEBUTTON_LEFT)))
	{
		const int iDistanceX = pEvent->iX - this->iPressX;
		const int iDistanceY = pEvent->iY - this->iPressY;
		if(iDistanceX * iDistanceX + iDistanceY * iDistanceY >= DRAG_DISTANCE * DRAG_DISTANCE)
		{
			this->StartDrag(pEvent->iX, pEvent->iY);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::HandleWheel(const MOUSEEVENT *pEvent)
{
	if(pEvent->iX < this->iTreeWidth)
	{
		this->ScrollTree(pEvent->iWheel * this->pPrefs->WheelLines());
	}
	else{
		this->ScrollList(pEvent->iWheel * this->pPrefs->WheelLines());
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Drag and drop:

void FileManager::StartDrag(int iX, int iY)
{
	this->bDragging = true;
	this->bRightDrag = this->bPressRight;
	this->bPressPending = false;
	this->bSelectOnUp = false;
	this->bDeselectOnUp = false;
	this->iDropNode = -1;
	this->iDropItem = -1;
	this->sDropTarget[0] = '\0';
	this->Draw();
	this->MoveDrag(iX, iY);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::MoveDrag(int iX, int iY)
{
	const int iOldNode = this->iDropNode;
	const int iOldItem = this->iDropItem;

	this->DropTarget(iX, iY, this->sDropTarget);
	this->HideDragLabel();
	if(iOldNode != this->iDropNode || iOldItem != this->iDropItem)
	{
		this->Draw(); //Only to display where it would be dropped.
	}
	this->DrawDragLabel(iX, iY);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::EndDrag(int iX, int iY, bool bAsk)
{
	this->HideDragLabel();
	this->bDragging = false;
	this->bPressPending = false;

	char sTarget[MAX_PATH_SIZE];
	const bool bTarget = this->DropTarget(iX, iY, sTarget);
	this->iDropNode = -1;
	this->iDropItem = -1;
	this->bDirty = true;
	if(!bTarget)
	{
		return;
	}

	const bool bSameDisk = ToUpper(sTarget[0]) == ToUpper(this->sDirectory[0]);
	bool bMove = bSameDisk && !this->IsReadOnly();
	if(this->uDragModifiers & KEYMOD_CTRL)
	{
		bMove = false;
	}
	else if((this->uDragModifiers & KEYMOD_SHIFT) && !this->IsReadOnly())
	{
		bMove = true;
	}

	if(bAsk)
	{
		this->Draw();
		FILEMANAGERACTION Actions[2] = { ACTION_COPYHERE, ACTION_MOVEHERE };
		const FILEMANAGERACTION Action = this->ContextMenu(iX, iY, Actions, this->IsReadOnly() ? 1 : 2);
		if(Action == ACTION_NONE)
		{
			return;
		}
		bMove = (Action == ACTION_MOVEHERE);
	}

	char **sSources = NULL;
	const int iCount = this->GetSources(&sSources);
	this->Transfer(sSources, iCount, sTarget, bMove);
	this->FreePaths(sSources, iCount);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::DrawDragLabel(int iX, int iY)
{
	char sText[FILE_MAX_NAME + 32];
	const int iSelected = this->SelectedCount();
	char sWhat[FILE_MAX_NAME + 16];

	if(iSelected == 1)
	{
		for(int iItem = 0; iItem < this->iItemCount; iItem++)
		{
			if(this->pItems[iItem].bSelected)
			{
				strcpy(sWhat, this->pItems[iItem].Info.sName);
			}
		}
	}
	else{
		snprintf(sWhat, sizeof(sWhat), "%d items", iSelected);
	}

	if(this->sDropTarget[0])
	{
		const bool bSameDisk = ToUpper(this->sDropTarget[0]) == ToUpper(this->sDirectory[0]);
		bool bMove = bSameDisk && !this->IsReadOnly();
		bMove = (this->uDragModifiers & KEYMOD_CTRL) ? false : (this->uDragModifiers & KEYMOD_SHIFT) ? !this->IsReadOnly() : bMove;
		snprintf(sText, sizeof(sText), "%s %s", this->bRightDrag ? "Drop" : bMove ? "Move" : "Copy", sWhat);
	}
	else{
		strcpy(sText, sWhat);
	}

	this->iDragX = iX + 14;
	this->iDragY = iY + 14;
	this->iDragWidth = Min((int)strlen(sText) * GRAPHICS_FONT_WIDTH + 12, MAX_DRAG_WIDTH);

	this->Screen.SaveRect(this->iDragX, this->iDragY, this->iDragWidth, LABEL_HEIGHT, this->pDragSave);
	this->Screen.FillRect(this->iDragX, this->iDragY, this->iDragWidth, LABEL_HEIGHT, COLOR_FACE);
	this->Screen.DrawRect(this->iDragX, this->iDragY, this->iDragWidth, LABEL_HEIGHT, COLOR_SELECT);
	this->Screen.DrawTextFit(this->iDragX + 6, this->iDragY + 2, sText, COLOR_TEXT, this->iDragWidth - 12);
	this->Screen.Show(this->iDragX, this->iDragY, this->iDragWidth, LABEL_HEIGHT);
	this->bDragShown = true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::HideDragLabel(void)
{
	if(!this->bDragShown)
	{
		return;
	}
	this->Screen.RestoreRect(this->iDragX, this->iDragY, this->iDragWidth, LABEL_HEIGHT, this->pDragSave);
	this->Screen.Show(this->iDragX, this->iDragY, this->iDragWidth, LABEL_HEIGHT);
	this->bDragShown = false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//A disk or directory in the tree, or a directory in the list that is not being dragged itself.
bool FileManager::DropTarget(int iX, int iY, char *sOut)
{
	this->iDropNode = -1;
	this->iDropItem = -1;
	sOut[0] = '\0';

	char sTarget[MAX_PATH_SIZE];
	const int iNode = this->TreeRowAt(iX, iY);
	const int iItem = this->ListRowAt(iX, iY);

	if(iNode >= 0)
	{
		this->NodePath(iNode, sTarget);
	}
	else if(iItem >= 0 && (this->pItems[iItem].Info.uAttributes & FILEATTRIB_DIRECTORY) && !this->pItems[iItem].bSelected)
	{
		snprintf(sTarget, sizeof(sTarget), "%s%s%s", this->sDirectory, (strlen(this->sDirectory) > 3) ? "\\" : "",
			this->pItems[iItem].Info.sName);
	}
	else{
		return false;
	}

	//Not into the directory it is already in, not onto a disk that can not be written, and not into itself.
	if(strcmpi(sTarget, this->sDirectory) == 0)
	{
		return false;
	}
	for(int iDisk = 0; iDisk < this->iDiskCount; iDisk++)
	{
		if(this->Disks[iDisk].cLetter == ToUpper(sTarget[0]) && this->Disks[iDisk].bReadOnly)
		{
			return false;
		}
	}
	for(int iSelected = 0; iSelected < this->iItemCount; iSelected++)
	{
		if(this->pItems[iSelected].bSelected)
		{
			char sSource[MAX_PATH_SIZE];
			snprintf(sSource, sizeof(sSource), "%s%s%s", this->sDirectory, (strlen(this->sDirectory) > 3) ? "\\" : "",
				this->pItems[iSelected].Info.sName);
			if(IsInside(sTarget, sSource))
			{
				return false;
			}
		}
	}

	this->iDropNode = iNode;
	this->iDropItem = (iNode >= 0) ? -1 : iItem;
	strcpy(sOut, sTarget);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Disks, tree and list:

void FileManager::LoadDisks(void)
{
	this->iDiskCount = FileSystem::ListDisks(this->Disks, MAX_DISKS);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::BuildTree(void)
{
	this->iNodeCount = 0;
	this->iTreeCursor = -1;
	for(int iDisk = 0; iDisk < this->iDiskCount && this->iNodeCount < MAX_TREE_NODES; iDisk++)
	{
		TREENODE *pNode = &this->pNodes[this->iNodeCount++];
		memset(pNode, 0, sizeof(TREENODE));
		pNode->sName[0] = this->Disks[iDisk].cLetter;
		pNode->sName[1] = ':';
		pNode->iDisk = iDisk;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int FileManager::ParentNode(int iNode)
{
	const int iDepth = this->pNodes[iNode].uDepth;
	for(int iOther = iNode - 1; iOther >= 0; iOther--)
	{
		if(this->pNodes[iOther].uDepth < iDepth)
		{
			return iOther;
		}
	}
	return (iDepth == 0) ? iNode : 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::NodePath(int iNode, char *sOut)
{
	const TREENODE *pNode = &this->pNodes[iNode];
	if(pNode->uDepth == 0)
	{
		snprintf(sOut, MAX_PATH_SIZE, "%s\\", pNode->sName);
		return;
	}

	this->NodePath(this->ParentNode(iNode), sOut);
	const uint uLength = strlen(sOut);
	snprintf(sOut + uLength, MAX_PATH_SIZE - uLength, "%s%s", (sOut[uLength - 1] == '\\') ? "" : "\\", pNode->sName);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Reads the directories in it, and puts them below it in the tree.
void FileManager::Expand(int iNode)
{
	TREENODE *pNode = &this->pNodes[iNode];
	if(pNode->bExpanded)
	{
		return;
	}

	char sPath[MAX_PATH_SIZE];
	this->NodePath(iNode, sPath);

	int iCount = 0;
	char **sNames = this->ReadNames(sPath, &iCount);
	int iDirectories = 0;
	for(int iName = 0; iName < iCount; iName++)
	{
		//ReadNames() marks directories with a '\' at the end.
		const int iLength = strlen(sNames[iName]);
		if(iLength > 0 && sNames[iName][iLength - 1] == '\\')
		{
			sNames[iName][iLength - 1] = '\0';
			sNames[iDirectories++] = sNames[iName];
		}
		else{
			free(sNames[iName]);
		}
	}
	SortNames(sNames, iDirectories);

	const int iAllDirectories = iDirectories;
	iDirectories = Min(iDirectories, MAX_TREE_NODES - this->iNodeCount);
	memmove(&this->pNodes[iNode + 1 + iDirectories], &this->pNodes[iNode + 1], (this->iNodeCount - iNode - 1) * sizeof(TREENODE));
	for(int iDirectory = 0; iDirectory < iDirectories; iDirectory++)
	{
		TREENODE *pChild = &this->pNodes[iNode + 1 + iDirectory];
		memset(pChild, 0, sizeof(TREENODE));
		strncpy(pChild->sName, sNames[iDirectory], FILE_MAX_NAME - 1);
		pChild->iDisk = pNode->iDisk;
		pChild->uDepth = pNode->uDepth + 1;
	}
	this->iNodeCount += iDirectories;
	if(this->iTreeCursor > iNode)
	{
		this->iTreeCursor += iDirectories;
	}

	pNode->bExpanded = true;
	pNode->bEmpty = (iDirectories == 0);
	this->FreePaths(sNames, iAllDirectories);
	this->bDirty = true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::Collapse(int iNode)
{
	int iEnd = iNode + 1;
	while(iEnd < this->iNodeCount && this->pNodes[iEnd].uDepth > this->pNodes[iNode].uDepth)
	{
		iEnd++;
	}

	const int iRemoved = iEnd - iNode - 1;
	memmove(&this->pNodes[iNode + 1], &this->pNodes[iEnd], (this->iNodeCount - iEnd) * sizeof(TREENODE));
	this->iNodeCount -= iRemoved;
	this->pNodes[iNode].bExpanded = false;

	if(this->iTreeCursor > iNode && this->iTreeCursor < iEnd)
	{
		//The current directory is no longer visible, so display the one that was collapsed.
		char sPath[MAX_PATH_SIZE];
		this->NodePath(iNode, sPath);
		this->Navigate(sPath);
	}
	else if(this->iTreeCursor >= iEnd)
	{
		this->iTreeCursor -= iRemoved;
	}

	this->iTreeTop = Max(0, Min(this->iTreeTop, this->iNodeCount - this->iTreeRows));
	this->bDirty = true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int FileManager::FindNode(const char *sPath)
{
	int iNode = -1;
	for(int iDisk = 0; iDisk < this->iNodeCount; iDisk++)
	{
		if(this->pNodes[iDisk].uDepth == 0 && this->pNodes[iDisk].sName[0] == ToUpper(sPath[0]))
		{
			iNode = iDisk;
		}
	}
	if(iNode < 0)
	{
		return -1;
	}

	const char *sPos = sPath + 2;
	while(true)
	{
		while(*sPos == '\\')
		{
			sPos++;
		}
		if(*sPos == '\0')
		{
			return iNode;
		}

		char sName[FILE_MAX_NAME];
		int iLength = 0;
		while(*sPos != '\0' && *sPos != '\\' && iLength < FILE_MAX_NAME - 1)
		{
			sName[iLength++] = *sPos++;
		}
		sName[iLength] = '\0';

		this->Expand(iNode);
		int iFound = -1;
		const int iDepth = this->pNodes[iNode].uDepth;
		for(int iChild = iNode + 1; iChild < this->iNodeCount && this->pNodes[iChild].uDepth > iDepth; iChild++)
		{
			if(this->pNodes[iChild].uDepth == iDepth + 1 && strcmpi(this->pNodes[iChild].sName, sName) == 0)
			{
				iFound = iChild;
				break;
			}
		}
		if(iFound < 0)
		{
			return -1;
		}
		iNode = iFound;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Displays the contents of a directory, like "C:\" or "C:\Folder". Returns false if it could not be read.
bool FileManager::Navigate(const char *sPath)
{
	char sNew[MAX_PATH_SIZE];
	strncpy(sNew, sPath, MAX_PATH_SIZE - 1);
	sNew[MAX_PATH_SIZE - 1] = '\0';

	int iLength = strlen(sNew);
	while(iLength > 3 && sNew[iLength - 1] == '\\')
	{
		sNew[--iLength] = '\0';
	}
	if(iLength == 2)
	{
		strcat(sNew, "\\");
	}
	sNew[0] = ToUpper(sNew[0]);
	strcpy(this->sDirectory, sNew);

	this->LoadList();
	this->iCursor = -1; //Nothing has the focus yet, the first arrow key goes to the first item.
	this->iAnchor = -1;
	this->iListTop = 0;

	const int iNode = this->FindNode(this->sDirectory);
	if(iNode >= 0)
	{
		this->iTreeCursor = iNode;
		this->Expand(iNode); //Display its directories too, like Windows.
		this->KeepTreeVisible();
	}

	this->bDirty = true;
	return this->sListError[0] == '\0';
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::LoadList(void)
{
	this->iItemCount = 0;
	this->sListError[0] = '\0';

	SYSFILEINFO Batch[16];
	uint uPosition = 0;
	while(true)
	{
		const uint uCount = FileSystem::ReadDirectory(this->sDirectory, &uPosition, Batch, 16);
		if(uCount == FILE_ERROR)
		{
			snprintf(this->sListError, sizeof(this->sListError), "%s.", FileSystem::LastErrorText());
			break;
		}
		if(uCount == 0)
		{
			break;
		}

		if(this->iItemCount + (int)uCount > this->iItemSpace)
		{
			const int iSpace = this->iItemSpace + 256;
			LISTITEM *pNew = (LISTITEM *)realloc(this->pItems, iSpace * sizeof(LISTITEM));
			if(!pNew)
			{
				strcpy(this->sListError, "Not enough memory for all files.");
				break;
			}
			this->pItems = pNew;
			this->iItemSpace = iSpace;
		}
		for(uint uItem = 0; uItem < uCount; uItem++)
		{
			LISTITEM *pItem = &this->pItems[this->iItemCount++];
			memcpy(&pItem->Info, &Batch[uItem], sizeof(SYSFILEINFO));
			pItem->bSelected = false;
		}
	}

	SortItems(this->pItems, this->iItemCount);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//After a change: reads everything again, keeps the expanded directories and the selection where they still exist.
void FileManager::Refresh(void)
{
	char sDirectory[MAX_PATH_SIZE];
	strcpy(sDirectory, this->sDirectory);
	const int iOldTreeTop = this->iTreeTop;
	const int iOldListTop = this->iListTop;
	const int iOldFocus = this->iFocus;

	//What was selected, by name.
	int iSelected = 0;
	char **sSelected = (char **)calloc(this->iItemCount + 1, sizeof(char *));
	char sCursor[FILE_MAX_NAME] = "";
	for(int iItem = 0; sSelected && iItem < this->iItemCount; iItem++)
	{
		if(this->pItems[iItem].bSelected && (sSelected[iSelected] = (char *)malloc(FILE_MAX_NAME)) != NULL)
		{
			strcpy(sSelected[iSelected++], this->pItems[iItem].Info.sName);
		}
	}
	if(this->iCursor >= 0 && this->iCursor < this->iItemCount)
	{
		strcpy(sCursor, this->pItems[this->iCursor].Info.sName);
	}

	//The expanded directories, parents before their directories.
	int iExpanded = 0;
	char **sExpanded = (char **)calloc(this->iNodeCount + 1, sizeof(char *));
	for(int iNode = 0; sExpanded && iNode < this->iNodeCount; iNode++)
	{
		if(this->pNodes[iNode].bExpanded && (sExpanded[iExpanded] = (char *)malloc(MAX_PATH_SIZE)) != NULL)
		{
			this->NodePath(iNode, sExpanded[iExpanded++]);
		}
	}

	this->LoadDisks();
	this->BuildTree();
	for(int iPath = 0; iPath < iExpanded; iPath++)
	{
		const int iNode = this->FindNode(sExpanded[iPath]);
		if(iNode >= 0)
		{
			this->Expand(iNode);
		}
	}

	//Go up until the directory exists, it may have been moved or deleted.
	SYSFILEINFO Info;
	while(strlen(sDirectory) > 3 && (!FileSystem::GetFileInfo(sDirectory, &Info) || !(Info.uAttributes & FILEATTRIB_DIRECTORY)))
	{
		const int iSlash = LastIndexOf(sDirectory, '\\');
		sDirectory[(iSlash > 2) ? iSlash : 3] = '\0';
	}
	const bool bSameDirectory = strcmpi(sDirectory, this->sDirectory) == 0;
	this->Navigate(sDirectory);

	if(bSameDirectory)
	{
		for(int iItem = 0; iItem < this->iItemCount; iItem++)
		{
			for(int iName = 0; iName < iSelected; iName++)
			{
				if(strcmpi(this->pItems[iItem].Info.sName, sSelected[iName]) == 0)
				{
					this->pItems[iItem].bSelected = true;
				}
			}
			if(strcmpi(this->pItems[iItem].Info.sName, sCursor) == 0)
			{
				this->iCursor = iItem;
				this->iAnchor = iItem;
			}
		}
		this->iListTop = Max(0, Min(iOldListTop, this->iItemCount - this->iListRows));
		this->KeepCursorVisible();
	}
	this->iTreeTop = Max(0, Min(iOldTreeTop, this->iNodeCount - this->iTreeRows));
	this->KeepTreeVisible();
	this->iFocus = iOldFocus;

	this->FreePaths(sSelected, iSelected);
	this->FreePaths(sExpanded, iExpanded);
	this->bDirty = true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const SYSDISKINFO *FileManager::CurrentDisk(void)
{
	for(int iDisk = 0; iDisk < this->iDiskCount; iDisk++)
	{
		if(this->Disks[iDisk].cLetter == ToUpper(this->sDirectory[0]))
		{
			return &this->Disks[iDisk];
		}
	}
	return NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FileManager::IsReadOnly(void)
{
	const SYSDISKINFO *pDisk = this->CurrentDisk();
	return !pDisk || pDisk->bReadOnly;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int FileManager::SelectedCount(void)
{
	int iCount = 0;
	for(int iItem = 0; iItem < this->iItemCount; iItem++)
	{
		iCount += this->pItems[iItem].bSelected ? 1 : 0;
	}
	return iCount;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
