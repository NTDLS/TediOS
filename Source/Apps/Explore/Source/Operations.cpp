////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _OPERATIONS_CPP_
#define _OPERATIONS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What Explore does to files and directories: open, rename, delete, new directory, copy, cut and paste, extract and make zip files.
        Questions are message boxes, the progress is in the status bar.

    Directories are copied and deleted with everything in them. These functions call themselves for each directory, so they
        keep paths on the heap: the stack of an application is only 64 KB.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/Application/API.h"

#include "../../../Common/sprintf.H"
#include "../../../Common/Zip/ZipReader.h"
#include "../../../Common/Zip/ZipWriter.h"

#include "ExploreForm.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ZIP_EXTENSION		".zip"
#define ZIP_SHOW_TIME		100		//Milliseconds between two updates of the progress.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void JoinPath(char *sOut, const char *sDirectory, const char *sName)
{
	const uint uLength = strlen(sDirectory);
	snprintf(sOut, MAX_PATH_SIZE, "%s%s%s", sDirectory, (uLength > 0 && sDirectory[uLength - 1] == '\\') ? "" : "\\", sName);
}

static const char *NameOf(const char *sPath)
{
	return sPath + LastIndexOf(sPath, '\\') + 1;
}

//The directory that contains sPath, "C:\" for something in the root directory.
static void ParentOf(const char *sPath, char *sOut)
{
	strcpy(sOut, sPath);
	const int iSlash = LastIndexOf(sOut, '\\');
	sOut[(iSlash > 2) ? iSlash : 3] = '\0';
}

static bool IsInside(const char *sPath, const char *sDirectory)
{
	const uint uLength = strlen(sDirectory);
	return strnicmp(sPath, sDirectory, uLength) == 0 && (sPath[uLength] == '\0' || sPath[uLength] == '\\');
}

static bool Exists(const char *sPath, SYSFILEINFO *pInfo)
{
	return FileSystem::GetFileInfo(sPath, pInfo);
}

bool ExploreForm::CopyProgress(FILEOPERATION *pOperation)
{
	ExploreForm *pForm = (ExploreForm *)pOperation->pUserData;
	pForm->ShowProgress("Copying", NameOf(pOperation->sPath), pOperation->uDone, pOperation->uTotal);
	return true;
}

static bool IsValidName(const char *sName)
{
	for(; *sName; sName++)
	{
		if(*sName == '\\' || *sName == '/' || *sName == ':')
		{
			return false;
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ExploreForm::Message(const char *sCaption, const char *sText)
{
	MessageBox::Show(this, sText, sCaption, MB_OK, ICON_INFORMATION);
}

bool ExploreForm::InputName(const char *sCaption, const char *sPrompt, char *sName, int iSize)
{
	while(true)
	{
		if(!InputBox::Show(this, sCaption, sPrompt, sName, iSize))
		{
			return false;
		}
		Trim(sName);
		if(sName[0] && IsValidName(sName))
		{
			return true;
		}
		MessageBox::Show(this, "A name can not be empty or contain \\, / or :.", sCaption, MB_OK, ICON_WARNING);
	}
}

//In the status bar, drawn at once: the work goes on without handling input.
void ExploreForm::ShowProgress(const char *sWhat, const char *sName, uint uDone, uint uTotal)
{
	char sText[FILE_MAX_NAME + 64];
	const uint uPercent = (uTotal == 0) ? 0 : (uTotal > 0x1000000) ? uDone / (uTotal / 100) : uDone * 100 / uTotal;
	snprintf(sText, sizeof(sText), "%s %s... %u%%", sWhat, sName, (uPercent > 100) ? 100 : uPercent);
	this->Status.SetText(sText);
	Application::Update();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ExploreForm::Open(int iItem)
{
	if(iItem < 0 || iItem >= this->iItemCount)
	{
		return;
	}
	char sPath[MAX_PATH_SIZE];
	JoinPath(sPath, this->sDirectory, this->pItems[iItem].sName);
	if(this->pItems[iItem].uAttributes & FILEATTRIB_DIRECTORY)
	{
		this->Navigate(sPath);
		this->List.Focus();
		return;
	}

	const char *sName = this->pItems[iItem].sName;
	const int iDot = LastIndexOf(sName, '.');
	if(iDot >= 0 && strcmpi(sName + iDot, APPLICATION_EXTENSION) == 0)
	{
		this->StartWith(sPath, "");
	}
	else{
		this->OpenFile(sPath);
	}
}

//Runs at the same time: a Forms application opens its windows on this desktop, a text application gets a console of its own.
void ExploreForm::StartWith(const char *sApplication, const char *sArguments)
{
	SetCurrentDirectory(this->sDirectory);
	uint uId = 0;
	const uint uResult = StartApplication(sApplication, sArguments, &uId);
	char sText[MAX_PATH_SIZE + 96];
	switch(uResult)
	{
		case PROCESS_EXITED:
			snprintf(sText, sizeof(sText), "Started %s.", NameOf(sApplication));
			this->Status.SetText(sText);
			return;
		case PROCESS_FILE_ERROR:
			snprintf(sText, sizeof(sText), "%s could not be read: %s.", sApplication, FileSystem::LastErrorText());
			break;
		case PROCESS_WRONG_VERSION:
			snprintf(sText, sizeof(sText), "%s was built for another version of TediOS.", sApplication);
			break;
		default:
			snprintf(sText, sizeof(sText), "%s could not start.", sApplication);
			break;
	}
	MessageBox::Show(this, sText, "Open", MB_OK, ICON_ERROR);
}

//Every other file opens in the application that System\Associations.yaml has for it, or else in the one that the user chooses.
void ExploreForm::OpenFile(const char *sPath)
{
	char sApplication[APPLICATION_MAX_PATH];
	char sArguments[MAX_PATH_SIZE + 2];
	if(OpenWithDialog::Find(this, sPath, sApplication))
	{
		snprintf(sArguments, sizeof(sArguments), "\"%s\"", sPath);
		this->StartWith(sApplication, sArguments);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ExploreForm::GoUp(void)
{
	if(strlen(this->sDirectory) <= 3)
	{
		return;
	}
	char sChild[FILE_MAX_NAME];
	char sParent[MAX_PATH_SIZE];
	strncpy(sChild, NameOf(this->sDirectory), FILE_MAX_NAME - 1);
	sChild[FILE_MAX_NAME - 1] = '\0';
	ParentOf(this->sDirectory, sParent);
	if(this->Navigate(sParent))
	{
		this->SelectName(sChild); //The directory that we came from.
		this->List.Focus();
	}
}

void ExploreForm::NewDirectory(void)
{
	char sName[FILE_MAX_NAME] = "New directory";
	char sPath[MAX_PATH_SIZE];
	SYSFILEINFO Info;
	JoinPath(sPath, this->sDirectory, sName);
	for(int iNumber = 2; Exists(sPath, &Info) && iNumber < 100; iNumber++)
	{
		snprintf(sName, sizeof(sName), "New directory (%d)", iNumber);
		JoinPath(sPath, this->sDirectory, sName);
	}
	if(!this->InputName("New directory", "The name of the new directory:", sName, sizeof(sName)))
	{
		return;
	}
	JoinPath(sPath, this->sDirectory, sName);
	if(!FileSystem::CreateDirectory(sPath))
	{
		this->Fail("Could not create", sPath);
		return;
	}
	this->Refresh();
	this->SelectName(sName);
	this->List.Focus();
}

void ExploreForm::Rename(void)
{
	char **sSources = NULL;
	const int iCount = this->GetSources(&sSources);
	if(iCount != 1)
	{
		this->FreePaths(sSources, iCount);
		return;
	}
	char sOld[MAX_PATH_SIZE];
	char sName[FILE_MAX_NAME];
	strcpy(sOld, sSources[0]);
	strncpy(sName, NameOf(sOld), FILE_MAX_NAME - 1);
	sName[FILE_MAX_NAME - 1] = '\0';
	this->FreePaths(sSources, iCount);

	if(!this->InputName("Rename", "The new name:", sName, sizeof(sName)) || strcmp(sName, NameOf(sOld)) == 0)
	{
		return;
	}
	char sParent[MAX_PATH_SIZE];
	char sNew[MAX_PATH_SIZE];
	ParentOf(sOld, sParent);
	JoinPath(sNew, sParent, sName);
	if(!FileSystem::Rename(sOld, sNew))
	{
		this->Fail("Could not rename", sOld);
		return;
	}
	if(this->TreeIsSource())
	{
		strcpy(this->sDirectory, sNew); //Keep displaying the same directory, under its new name.
		this->Refresh();
		return;
	}
	this->Refresh();
	this->SelectName(sName);
}

void ExploreForm::Delete(void)
{
	char **sSources = NULL;
	const int iCount = this->GetSources(&sSources);
	if(iCount == 0)
	{
		return;
	}
	char sQuestion[FILE_MAX_NAME + 64];
	SYSFILEINFO Info;
	bool bDirectory = false; //Any of them.
	for(int iSource = 0; iSource < iCount && !bDirectory; iSource++)
	{
		bDirectory = Exists(sSources[iSource], &Info) && (Info.uAttributes & FILEATTRIB_DIRECTORY);
	}
	if(iCount > 1)
	{
		snprintf(sQuestion, sizeof(sQuestion), "Delete these %d items%s?", iCount, bDirectory ? ", and everything in the directories" : "");
	}
	else{
		snprintf(sQuestion, sizeof(sQuestion), "Delete \"%s\"%s?", NameOf(sSources[0]), bDirectory ? " and everything in it" : "");
	}
	if(MessageBox::Show(this, sQuestion, "Delete", MB_YESNO, ICON_WARNING) == DIALOG_YES)
	{
		const bool bTree = this->TreeIsSource();
		for(int iSource = 0; iSource < iCount; iSource++)
		{
			this->ShowProgress("Deleting", NameOf(sSources[iSource]), iSource, iCount);
			if(!this->DeleteTree(sSources[iSource]))
			{
				break;
			}
		}
		this->Status.SetText("");
		if(bTree)
		{
			ParentOf(sSources[0], this->sDirectory); //The directory that was displayed is gone.
		}
		this->Refresh();
	}
	this->FreePaths(sSources, iCount);
}

void ExploreForm::ToClipboard(bool bCut)
{
	this->FreePaths(this->sClipboard, this->iClipCount);
	this->iClipCount = this->GetSources(&this->sClipboard);
	this->bClipCut = bCut;
	if(this->iClipCount)
	{
		char sWhat[FILE_MAX_NAME];
		char sText[FILE_MAX_NAME + 64];
		Describe(this->sClipboard, this->iClipCount, sWhat, sizeof(sWhat));
		snprintf(sText, sizeof(sText), "%s %s, Paste puts %s in a directory.", bCut ? "Cut" : "Copied", sWhat,
			(this->iClipCount == 1) ? "it" : "them");
		this->Status.SetText(sText);
	}
}

//What a command works on: the selected item in the list, or the current directory if the tree has the focus.
int ExploreForm::GetSources(char ***sOut)
{
	*sOut = NULL;
	if(this->TreeIsSource())
	{
		//The selected directories. A disk can not be copied, moved, renamed or deleted.
		const int iSelected = this->Tree.SelectedCount();
		*sOut = (char **)calloc(iSelected ? iSelected : 1, sizeof(char *));
		char sPath[MAX_PATH_SIZE];
		int iSource = 0;
		for(TreeNode *pNode = this->Tree.NextSelected(NULL); pNode && iSource < iSelected; pNode = this->Tree.NextSelected(pNode))
		{
			this->NodePath(pNode, sPath);
			if(strlen(sPath) > 3)
			{
				(*sOut)[iSource] = (char *)malloc(MAX_PATH_SIZE);
				strcpy((*sOut)[iSource], sPath);
				iSource++;
			}
		}
		if(iSource == 0)
		{
			free(*sOut);
			*sOut = NULL;
		}
		return iSource;
	}
	const int iCount = this->List.SelectedCount();
	if(iCount == 0)
	{
		return 0;
	}
	*sOut = (char **)calloc(iCount, sizeof(char *));
	int iSource = 0;
	for(int iItem = 0; iItem < this->iItemCount && iSource < iCount; iItem++)
	{
		if(this->List.IsSelected(iItem))
		{
			(*sOut)[iSource] = (char *)malloc(MAX_PATH_SIZE);
			JoinPath((*sOut)[iSource], this->sDirectory, this->pItems[iItem].sName);
			iSource++;
		}
	}
	return iSource;
}

void ExploreForm::Describe(char **sPaths, int iCount, char *sOut, int iSize)
{
	if(iCount == 1)
	{
		snprintf(sOut, iSize, "%s", NameOf(sPaths[0]));
	}
	else{
		snprintf(sOut, iSize, "%d items", iCount);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ExploreForm::Paste(const char *sDirectory)
{
	if(this->iClipCount == 0)
	{
		return;
	}

	this->Transfer(this->sClipboard, this->iClipCount, sDirectory, this->bClipCut);

	//Like Windows: what was cut can only be pasted once, what was copied can be pasted again.
	if(this->bClipCut)
	{
		this->FreePaths(this->sClipboard, this->iClipCount);
		this->sClipboard = NULL;
		this->iClipCount = 0;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
	Copies or moves files and directories into sDirectory. Moving on the same disk only changes the directories, which is instant.
		Moving to another disk copies, and deletes the original only if the copy succeeded.
*/
//Drag and drop: like Windows, a drop on the same disk moves and on another disk copies. Ctrl copies, Shift moves.
//With the right button a menu asks.
void ExploreForm::OnItemDrag(Component *pSender)
{
	this->FreePaths(this->sDragged, this->iDragCount);
	this->iDragCount = this->GetSources(&this->sDragged);
	if(this->iDragCount)
	{
		this->DoDragDrop((Control *)pSender);
	}
}

//On a directory of the list it goes into that directory, anywhere else in the list into the current directory.
bool ExploreForm::DropDirectory(Component *pTarget, char *sOut)
{
	if(pTarget == &this->Tree)
	{
		TreeNode *pNode = this->Tree.DropNode();
		if(!pNode)
		{
			return false;
		}
		this->NodePath(pNode, sOut);
		return true;
	}
	const int iIndex = this->List.DropIndex();
	if(iIndex >= 0 && iIndex < this->iItemCount && (this->pItems[iIndex].uAttributes & FILEATTRIB_DIRECTORY))
	{
		JoinPath(sOut, this->sDirectory, this->pItems[iIndex].sName);
	}
	else{
		strcpy(sOut, this->sDirectory);
	}
	return sOut[0] != '\0';
}

uint ExploreForm::DropEffect(const char *sDirectory)
{
	if(this->iDragCount == 0)
	{
		return DRAG_NONE;
	}
	if(this->DragButton() == MOUSEBUTTON_RIGHT)
	{
		return (this->CanDrop(sDirectory, true) || this->CanDrop(sDirectory, false)) ? DRAG_COPY : DRAG_NONE; //The menu asks.
	}
	const uint uModifiers = this->DragModifiers();
	bool bMove = (ToUpper(this->sDragged[0][0]) == ToUpper(sDirectory[0]));
	bMove = (uModifiers & KEYMOD_CTRL) ? false : ((uModifiers & KEYMOD_SHIFT) ? true : bMove);
	return this->CanDrop(sDirectory, bMove) ? (bMove ? DRAG_MOVE : DRAG_COPY) : DRAG_NONE;
}

bool ExploreForm::CanDrop(const char *sDirectory, bool bMove)
{
	const SYSDISKINFO *pDisk = this->DiskOf(sDirectory);
	const SYSDISKINFO *pSourceDisk = this->DiskOf(this->sDragged[0]);
	if(!pDisk || pDisk->bReadOnly || (bMove && (!pSourceDisk || pSourceDisk->bReadOnly)))
	{
		return false;
	}

	char sParent[MAX_PATH_SIZE];
	for(int iSource = 0; iSource < this->iDragCount; iSource++)
	{
		if(IsInside(sDirectory, this->sDragged[iSource]))
		{
			return false; //Into itself.
		}
		ParentOf(this->sDragged[iSource], sParent);
		if(bMove && strcmpi(sParent, sDirectory) == 0)
		{
			return false; //It is there already.
		}
	}
	return true;
}

void ExploreForm::OnDragOver(Component *pSender)
{
	char sDirectory[MAX_PATH_SIZE];
	const uint uEffect = this->DropDirectory(pSender, sDirectory) ? this->DropEffect(sDirectory) : DRAG_NONE;
	this->SetDragEffect(uEffect);
	if(uEffect == DRAG_NONE)
	{
		this->Status.SetText("");
		return;
	}
	char sWhat[FILE_MAX_NAME];
	char sText[MAX_PATH_SIZE + 64];
	const char *sName = (strlen(sDirectory) <= 3) ? sDirectory : NameOf(sDirectory);
	const char *sVerb = (this->DragButton() == MOUSEBUTTON_RIGHT) ? "Move or copy" : (uEffect == DRAG_MOVE) ? "Move" : "Copy";
	Describe(this->sDragged, this->iDragCount, sWhat, sizeof(sWhat));
	snprintf(sText, sizeof(sText), "%s %s to %s", sVerb, sWhat, sName);
	this->Status.SetText(sText);
}

void ExploreForm::OnDragLeave(Component *pSender)
{
	this->UpdateStatus();
}

void ExploreForm::OnDragDrop(Component *pSender)
{
	char sDirectory[MAX_PATH_SIZE];
	if(!this->iDragCount || !this->DropDirectory(pSender, sDirectory))
	{
		this->DropDone();
		return;
	}
	if(this->DragButton() == MOUSEBUTTON_RIGHT)
	{
		//The menu asks, what was dragged is kept until an item is chosen.
		strcpy(this->sDropDirectory, sDirectory);
		this->DropMoveItem->SetEnabled(this->CanDrop(sDirectory, true));
		this->DropCopyItem->SetEnabled(this->CanDrop(sDirectory, false));
		this->DropMenu.Show((Control *)pSender, this->DragX(), this->DragY());
		return;
	}
	this->Transfer(this->sDragged, this->iDragCount, sDirectory, this->DragEffect() == DRAG_MOVE);
	this->DropDone();
}

void ExploreForm::OnDropMove(Component *pSender)
{
	if(this->iDragCount)
	{
		this->Transfer(this->sDragged, this->iDragCount, this->sDropDirectory, true);
	}
	this->DropDone();
}

void ExploreForm::OnDropCopy(Component *pSender)
{
	if(this->iDragCount)
	{
		this->Transfer(this->sDragged, this->iDragCount, this->sDropDirectory, false);
	}
	this->DropDone();
}

void ExploreForm::DropDone(void)
{
	this->FreePaths(this->sDragged, this->iDragCount);
	this->sDragged = NULL;
	this->iDragCount = 0;
}

void ExploreForm::Transfer(char **sSources, int iCount, const char *sDirectory, bool bMove)
{
	const bool bSameDisk = iCount > 0 && ToUpper(sSources[0][0]) == ToUpper(sDirectory[0]);
	const bool bRename = bMove && bSameDisk;

	//The total size, to display the progress of copying.
	FILEOPERATION Operation;
	memset(&Operation, 0, sizeof(Operation));
	Operation.OnProgress = CopyProgress;
	Operation.pUserData = this;
	if(!bRename)
	{
		this->ShowProgress(bMove ? "Moving" : "Copying", "Counting the files...", 0, 1);
		for(int iSource = 0; iSource < iCount; iSource++)
		{
			(void)FileSystem::CountTree(sSources[iSource], &Operation); //A failure comes again when it is copied.
		}
	}

	char *sTarget = (char *)malloc(MAX_PATH_SIZE);
	char *sParent = (char *)malloc(MAX_PATH_SIZE);
	char *sText = (char *)malloc(MAX_PATH_SIZE + 64);
	if(!sTarget || !sParent || !sText)
	{
		free(sTarget);
		free(sParent);
		free(sText);
		return;
	}

	for(int iSource = 0; iSource < iCount; iSource++)
	{
		const char *sSource = sSources[iSource];
		const char *sName = NameOf(sSource);
		SYSFILEINFO SourceInfo;
		SYSFILEINFO TargetInfo;

		if(!Exists(sSource, &SourceInfo))
		{
			this->Fail("Could not find", sSource);
			break;
		}
		if(IsInside(sDirectory, sSource))
		{
			snprintf(sText, MAX_PATH_SIZE + 64, "\"%s\" can not be %s into itself.", sName, bMove ? "moved" : "copied");
			this->Message(bMove ? "Move" : "Copy", sText);
			break;
		}

		JoinPath(sTarget, sDirectory, sName);
		ParentOf(sSource, sParent);
		const bool bSameDirectory = strcmpi(sParent, sDirectory) == 0;

		if(bSameDirectory && bMove)
		{
			continue; //It is already there.
		}
		if(bSameDirectory)
		{
			//A copy in the same directory gets another name, like Windows does.
			char sBase[FILE_MAX_NAME];
			char sExtension[FILE_MAX_NAME] = "";
			strcpy(sBase, sName);
			const int iDot = LastIndexOf(sBase, '.');
			if(iDot > 0 && !(SourceInfo.uAttributes & FILEATTRIB_DIRECTORY))
			{
				strcpy(sExtension, sBase + iDot);
				sBase[iDot] = '\0';
			}
			for(int iNumber = 1; iNumber < 100; iNumber++)
			{
				char sNew[FILE_MAX_NAME + 32];
				if(iNumber == 1)
				{
					snprintf(sNew, sizeof(sNew), "%s - Copy%s", sBase, sExtension);
				}
				else{
					snprintf(sNew, sizeof(sNew), "%s - Copy (%d)%s", sBase, iNumber, sExtension);
				}
				JoinPath(sTarget, sDirectory, sNew);
				if(!Exists(sTarget, &TargetInfo))
				{
					break;
				}
			}
		}
		else if(Exists(sTarget, &TargetInfo))
		{
			const bool bBothDirectories = (SourceInfo.uAttributes & TargetInfo.uAttributes & FILEATTRIB_DIRECTORY) != 0;
			if(!bBothDirectories || bRename)
			{
				snprintf(sText, MAX_PATH_SIZE + 64, "\"%s\" already exists in %s. Replace it?", sName, sDirectory);
				strcat(sText, " No skips it.");
				const int iAnswer = MessageBox::Show(this, sText, "Replace", MB_YESNOCANCEL, ICON_QUESTION);
				if(iAnswer == DIALOG_NO)
				{
					continue;
				}
				if(iAnswer != DIALOG_YES || !this->DeleteTree(sTarget))
				{
					break;
				}
			}
			//Two directories are merged: the copy goes into the directory that exists.
		}

		bool bResult;
		if(bRename)
		{
			bResult = FileSystem::Rename(sSource, sTarget);
			if(!bResult)
			{
				this->Fail("Could not move", sSource);
			}
		}
		else{
			bResult = FileSystem::CopyTree(sSource, sTarget, &Operation);
			if(!bResult)
			{
				this->Fail(&Operation);
			}
			else if(bMove)
			{
				bResult = this->DeleteTree(sSource);
			}
		}
		if(bResult && bMove && IsInside(this->sDirectory, sSource))
		{
			//The directory that is displayed moved: display it where it is now.
			char sMoved[MAX_PATH_SIZE];
			snprintf(sMoved, sizeof(sMoved), "%s%s", sTarget, this->sDirectory + strlen(sSource));
			strcpy(this->sDirectory, sMoved);
		}
		if(!bResult)
		{
			break;
		}
	}

	free(sTarget);
	free(sParent);
	free(sText);
	this->Status.SetText("");
	this->Refresh();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ExploreForm::FreePaths(char **sPaths, int iCount)
{
	if(!sPaths)
	{
		return;
	}
	for(int iPath = 0; iPath < iCount; iPath++)
	{
		free(sPaths[iPath]);
	}
	free(sPaths);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The names in a directory, directories end with a '\'. Displays the error and returns NULL if it could not be read.
char **ExploreForm::ReadNames(const char *sDirectory, int *iCount)
{
	*iCount = 0;
	int iSpace = 0;
	char **sNames = NULL;
	SYSFILEINFO Batch[8];
	uint uPosition = 0;

	while(true)
	{
		const uint uCount = FileSystem::ReadDirectory(sDirectory, &uPosition, Batch, 8);
		if(uCount == FILE_ERROR)
		{
			this->FreePaths(sNames, *iCount);
			*iCount = 0;
			return NULL;
		}
		if(uCount == 0)
		{
			break;
		}

		for(uint uItem = 0; uItem < uCount; uItem++)
		{
			if(*iCount >= iSpace)
			{
				iSpace += 64;
				char **sNew = (char **)realloc(sNames, iSpace * sizeof(char *));
				if(!sNew)
				{
					this->FreePaths(sNames, *iCount);
					*iCount = 0;
					return NULL;
				}
				sNames = sNew;
			}
			char *sName = (char *)malloc(FILE_MAX_NAME + 1);
			if(!sName)
			{
				continue;
			}
			strcpy(sName, Batch[uItem].sName);
			if(Batch[uItem].uAttributes & FILEATTRIB_DIRECTORY)
			{
				strcat(sName, "\\");
			}
			sNames[(*iCount)++] = sName;
		}
	}

	if(!sNames)
	{
		sNames = (char **)calloc(1, sizeof(char *)); //Empty, but not a failure.
	}
	return sNames;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Displays the error if it failed.
bool ExploreForm::DeleteTree(const char *sPath)
{
	FILEOPERATION Operation;
	memset(&Operation, 0, sizeof(Operation));
	if(!FileSystem::DeleteTree(sPath, &Operation))
	{
		this->Fail(&Operation);
		return false;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

/*
	Zip files. Like everything here it works without handling input, only CTRL+C is checked: it stops.
*/
bool ExploreForm::AreZips(char **sPaths, int iCount)
{
	SYSFILEINFO Info;
	for(int iPath = 0; iPath < iCount; iPath++)
	{
		const int iDot = LastIndexOf(NameOf(sPaths[iPath]), '.');
		if(iDot < 0 || strcmpi(NameOf(sPaths[iPath]) + iDot, ZIP_EXTENSION) != 0
			|| !Exists(sPaths[iPath], &Info) || (Info.uAttributes & FILEATTRIB_DIRECTORY))
		{
			return false;
		}
	}
	return iCount > 0;
}

bool ExploreForm::ZipProgress(void *pUser, const char *sName, uint uDone, uint uTotal)
{
	ExploreForm *pForm = (ExploreForm *)pUser;
	if(uDone == 0) //The next file.
	{
		pForm->uZipDone += pForm->uZipFile;
		pForm->uZipFile = uTotal;
	}
	if(GetTickCount() - pForm->uZipShown >= ZIP_SHOW_TIME)
	{
		char sWhat[64];
		snprintf(sWhat, sizeof(sWhat), "CTRL+C stops. %s", pForm->sZipWhat);
		pForm->ShowProgress(sWhat, NameOf(sName), pForm->uZipDone + uDone, pForm->uZipTotal);
		pForm->uZipShown = GetTickCount();
	}
	pForm->bZipStop = Keyboard::KillCommand();
	return !pForm->bZipStop;
}

//The selected zip files, into the directory that they are in.
void ExploreForm::ExtractHere(void)
{
	char **sSources = NULL;
	const int iCount = this->GetSources(&sSources);
	if(!this->AreZips(sSources, iCount))
	{
		this->FreePaths(sSources, iCount);
		return;
	}

	char sError[MAX_PATH_SIZE + 64] = ""; //The first.
	uint uFiles = 0;
	uint uFailed = 0;
	this->bZipStop = false;
	Keyboard::KillCommand(false);
	for(int iSource = 0; iSource < iCount && !this->bZipStop; iSource++)
	{
		uFiles += this->Extract(sSources[iSource], &uFailed, sError, sizeof(sError));
	}
	Keyboard::KillCommand(false); //Or it would copy.
	this->FreePaths(sSources, iCount);
	this->Refresh();

	char sText[MAX_PATH_SIZE + 160];
	snprintf(sText, sizeof(sText), "%s%u %s extracted.", this->bZipStop ? "Cancelled, " : "", uFiles, (uFiles == 1) ? "file" : "files");
	this->Status.SetText(sText);
	if(uFailed)
	{
		snprintf(sText, sizeof(sText), "%u could not be extracted%s\n%s.", uFailed, (uFailed == 1) ? ":" : ". The first:", sError);
		MessageBox::Show(this, sText, "Extract here", MB_OK, ICON_ERROR);
	}
}

uint ExploreForm::Extract(const char *sZip, uint *uFailed, char *sError, int iSize)
{
	ZipReader Zip;
	if(Zip.Open(sZip) != ZIP_OK)
	{
		if((*uFailed)++ == 0)
		{
			snprintf(sError, iSize, "%s: %s", NameOf(sZip), Zip.ErrorText());
		}
		return 0;
	}

	//Ask once for all files that exist, not for each.
	ZIPENTRY Entry;
	SYSFILEINFO Info;
	char sTarget[MAX_PATH_SIZE];
	char sText[MAX_PATH_SIZE + 128] = "";
	uint uExisting = 0;
	this->uZipTotal = 0;
	for(uint uIndex = 0; uIndex < Zip.Count(); uIndex++)
	{
		Zip.GetEntry(uIndex, &Entry);
		this->uZipTotal += Entry.uSize;
		if(!Entry.bDirectory && Zip.GetTarget(&Entry, this->sDirectory, sTarget) && Exists(sTarget, &Info)
			&& !(Info.uAttributes & FILEATTRIB_DIRECTORY) && uExisting++ == 0)
		{
			snprintf(sText, sizeof(sText), "\"%s\" already exists. Replace it? No skips it.", Entry.sName);
		}
	}
	bool bReplace = true;
	if(uExisting)
	{
		if(uExisting > 1)
		{
			snprintf(sText, sizeof(sText), "%u of the files in %s already exist. Replace them? No skips them.", uExisting, NameOf(sZip));
		}
		const int iAnswer = MessageBox::Show(this, sText, "Extract here", MB_YESNOCANCEL, ICON_QUESTION);
		if(iAnswer != DIALOG_YES && iAnswer != DIALOG_NO)
		{
			this->bZipStop = true;
			return 0;
		}
		bReplace = (iAnswer == DIALOG_YES);
	}

	uint uFiles = 0;
	this->sZipWhat = "Extracting";
	this->uZipDone = 0;
	this->uZipFile = 0;
	for(uint uIndex = 0; uIndex < Zip.Count(); uIndex++)
	{
		Zip.GetEntry(uIndex, &Entry);
		if(!bReplace && !Entry.bDirectory && Zip.GetTarget(&Entry, this->sDirectory, sTarget) && Exists(sTarget, &Info))
		{
			this->uZipDone += Entry.uSize;
			continue;
		}
		const uint uError = Zip.Extract(uIndex, this->sDirectory, ZipProgress, this);
		if(uError == ZIP_CANCELLED)
		{
			break;
		}
		if(uError != ZIP_OK)
		{
			if((*uFailed)++ == 0)
			{
				snprintf(sError, iSize, "%s: %s", Entry.sName, Zip.ErrorText());
			}
		}
		else if(!Entry.bDirectory)
		{
			uFiles++;
		}
	}
	return uFiles;
}

//What is selected, into a new zip file in the same directory.
void ExploreForm::AddToZip(void)
{
	char **sSources = NULL;
	const int iCount = this->GetSources(&sSources);
	if(iCount == 0)
	{
		return;
	}

	//Named after the file or directory, or after the directory that several are in. A number if there is one already.
	char sParent[MAX_PATH_SIZE];
	char sPath[MAX_PATH_SIZE];
	char sBase[FILE_MAX_NAME];
	char sName[FILE_MAX_NAME];
	SYSFILEINFO Info;
	ParentOf(sSources[0], sParent);
	strncpy(sBase, NameOf((iCount == 1) ? sSources[0] : sParent), sizeof(sBase) - 1);
	sBase[sizeof(sBase) - 1] = '\0';
	const int iDot = LastIndexOf(sBase, '.');
	if(iCount == 1 && iDot > 0 && Exists(sSources[0], &Info) && !(Info.uAttributes & FILEATTRIB_DIRECTORY))
	{
		sBase[iDot] = '\0';
	}
	if(!sBase[0])
	{
		strcpy(sBase, "Files"); //In the root directory.
	}
	sBase[FILE_MAX_NAME - 12] = '\0'; //Room for the number and the extension.
	snprintf(sName, sizeof(sName), "%s" ZIP_EXTENSION, sBase);
	JoinPath(sPath, sParent, sName);
	for(int iNumber = 2; Exists(sPath, &Info) && iNumber < 100; iNumber++)
	{
		snprintf(sName, sizeof(sName), "%s (%d)" ZIP_EXTENSION, sBase, iNumber);
		JoinPath(sPath, sParent, sName);
	}

	while(true)
	{
		if(!this->InputName("Add to zip", "The name of the zip file:", sName, sizeof(sName)))
		{
			this->FreePaths(sSources, iCount);
			return;
		}
		const int iLength = strlen(sName);
		const int iExtension = strlen(ZIP_EXTENSION);
		if((iLength <= iExtension || strcmpi(sName + iLength - iExtension, ZIP_EXTENSION) != 0)
			&& iLength + iExtension < FILE_MAX_NAME)
		{
			strcat(sName, ZIP_EXTENSION);
		}
		JoinPath(sPath, sParent, sName);
		if(!Exists(sPath, &Info))
		{
			break;
		}
		if(Info.uAttributes & FILEATTRIB_DIRECTORY)
		{
			MessageBox::Show(this, "There is a directory with that name.", "Add to zip", MB_OK, ICON_WARNING);
			continue;
		}
		char sQuestion[FILE_MAX_NAME + 64];
		snprintf(sQuestion, sizeof(sQuestion), "\"%s\" already exists. Replace it?", sName);
		if(MessageBox::Show(this, sQuestion, "Add to zip", MB_YESNO, ICON_QUESTION) == DIALOG_YES)
		{
			break;
		}
	}

	this->sZipWhat = "Zipping";
	this->uZipDone = 0;
	this->uZipFile = 0;
	this->Status.SetText("Counting the files...");
	Application::Update();
	Keyboard::KillCommand(false);
	FILEOPERATION Count;
	memset(&Count, 0, sizeof(Count));
	for(int iSource = 0; iSource < iCount; iSource++)
	{
		(void)FileSystem::CountTree(sSources[iSource], &Count);
	}
	this->uZipTotal = Count.uTotal;

	ZipWriter Zip;
	uint uError = Zip.Create(sPath);
	for(int iSource = 0; iSource < iCount && uError == ZIP_OK; iSource++)
	{
		uError = Zip.Add(sSources[iSource], ZipProgress, this);
	}
	if(uError == ZIP_OK)
	{
		uError = Zip.Finish();
	}
	Keyboard::KillCommand(false); //Or it would copy.
	this->FreePaths(sSources, iCount);
	this->Refresh();

	char sText[MAX_PATH_SIZE + 128];
	if(uError == ZIP_OK)
	{
		char sSize[24];
		if(!this->TreeIsSource())
		{
			this->SelectName(sName);
		}
		this->FormatSize(Zip.Size(), sSize, sizeof(sSize));
		snprintf(sText, sizeof(sText), "%s has %u %s, %s.", sName, Zip.Count(), (Zip.Count() == 1) ? "file" : "files", sSize);
		this->Status.SetText(sText);
	}
	else if(uError == ZIP_CANCELLED)
	{
		snprintf(sText, sizeof(sText), "Cancelled, %s was not made.", sName);
		this->Status.SetText(sText);
	}
	else{
		snprintf(sText, sizeof(sText), "Could not make %s:\n%s.", sName, Zip.ErrorText());
		MessageBox::Show(this, sText, "Add to zip", MB_OK, ICON_ERROR);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ExploreForm::Fail(const char *sWhat, const char *sPath)
{
	char sText[MAX_PATH_SIZE + 128];
	snprintf(sText, sizeof(sText), "%s %s:\n%s.", sWhat, sPath, FileSystem::LastErrorText());
	MessageBox::Show(this, sText, "Explore", MB_OK, ICON_ERROR);
}

void ExploreForm::Fail(const FILEOPERATION *pOperation)
{
	if(pOperation->uError != SFSERROR_CANCELED)
	{
		char sText[MAX_PATH_SIZE + 128];
		snprintf(sText, sizeof(sText), "%s %s:\n%s.", pOperation->sFailed, pOperation->sPath, FileSystem::ErrorText(pOperation->uError));
		this->Message("Error", sText);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
