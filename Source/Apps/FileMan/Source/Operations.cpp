////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _OPERATIONS_CPP_
#define _OPERATIONS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What File Manager does to files and directories: open, rename, delete, new directory, copy, cut and paste.

    Directories are copied and deleted with everything in them. These functions call themselves for each directory, so they
        keep paths on the heap: the stack of an application is only 64 KB.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/Application/API.h"

#include "FileManager.h"
#include "TOSVersion.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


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

//FILEOPERATION.OnProgress, while copying.
static bool CopyProgress(FILEOPERATION *pOperation)
{
	FileManager *pOwner = (FileManager *)pOperation->pUserData;
	pOwner->ShowProgress("Copying", NameOf(pOperation->sPath), pOperation->uDone, pOperation->uTotal);
	return !pOwner->Cancelled();
}

//The same while deleting, where the name of each file is not displayed.
static bool DeleteProgress(FILEOPERATION *pOperation)
{
	return !((FileManager *)pOperation->pUserData)->Cancelled();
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

void FileManager::ShowAbout(void)
{
	char sVerBlurb[255];
	char sVerTitle[255];

	snprintf(sVerBlurb, sizeof(sVerBlurb), "%s v%s by %s\n\n%s", TOS_APP_NAME, TOS_APP_VERSION, TOS_APP_COMPANY, TOS_APP_DESCRIPTION);
	snprintf(sVerTitle, sizeof(sVerTitle), "About %s", TOS_APP_NAME);

	this->Message(sVerTitle, sVerBlurb);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::DoAction(FILEMANAGERACTION Action, int iListItem)
{
	if(!this->IsEnabled(Action))
	{
		return;
	}
	this->bDirty = true;

	switch(Action)
	{
		case ACTION_OPEN:
			if(this->iFocus == FOCUS_TREE && this->iTreeCursor >= 0)
			{
				if(this->pNodes[this->iTreeCursor].bExpanded)
				{
					this->Collapse(this->iTreeCursor);
				}
				else{
					this->Expand(this->iTreeCursor);
				}
			}
			else{
				this->Open((iListItem >= 0) ? iListItem : this->iCursor);
			}
			break;
		case ACTION_UP:			this->GoUp(); break;
		case ACTION_NEWDIRECTORY:	this->NewDirectory(); break;
		case ACTION_RENAME:		this->Rename(); break;
		case ACTION_DELETE:		this->Delete(); break;
		case ACTION_COPY:		this->ToClipboard(false); break;
		case ACTION_CUT:		this->ToClipboard(true); break;
		case ACTION_REFRESH:	this->Refresh(); break;
		case ACTION_ABOUT:		this->ShowAbout(); break;
		case ACTION_EXIT:		this->bExit = true; break;
		case ACTION_PASTE:
			if(iListItem >= 0 && iListItem < this->iItemCount && (this->pItems[iListItem].Info.uAttributes & FILEATTRIB_DIRECTORY))
			{
				char sTarget[MAX_PATH_SIZE];
				JoinPath(sTarget, this->sDirectory, this->pItems[iListItem].Info.sName);
				this->Paste(sTarget); //Into the directory that was right-clicked.
			}
			else{
				this->Paste(this->sDirectory);
			}
			break;
		default:
			break;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The menu of the right mouse button. Only displays what can be done.
void FileManager::ShowContextMenu(int iX, int iY, int iListItem)
{
	static const FILEMANAGERACTION TreeActions[] = { ACTION_OPEN, ACTION_COPY, ACTION_CUT, ACTION_PASTE, ACTION_RENAME,
		ACTION_DELETE, ACTION_NEWDIRECTORY, ACTION_REFRESH };
	static const FILEMANAGERACTION ItemActions[] = { ACTION_OPEN, ACTION_COPY, ACTION_CUT, ACTION_PASTE, ACTION_RENAME,
		ACTION_DELETE };
	static const FILEMANAGERACTION EmptyActions[] = { ACTION_PASTE, ACTION_NEWDIRECTORY, ACTION_REFRESH, ACTION_UP };

	const FILEMANAGERACTION *pAll = EmptyActions;
	int iAll = sizeof(EmptyActions) / sizeof(EmptyActions[0]);
	if(this->iFocus == FOCUS_TREE)
	{
		pAll = TreeActions;
		iAll = sizeof(TreeActions) / sizeof(TreeActions[0]);
	}
	else if(iListItem >= 0)
	{
		pAll = ItemActions;
		iAll = sizeof(ItemActions) / sizeof(ItemActions[0]);
	}

	FILEMANAGERACTION Actions[16];
	int iCount = 0;
	for(int iAction = 0; iAction < iAll; iAction++)
	{
		if(this->IsEnabled(pAll[iAction]))
		{
			Actions[iCount++] = pAll[iAction];
		}
	}
	if(iCount == 0)
	{
		return;
	}

	this->Draw(); //Display the selection that the right click made.
	const FILEMANAGERACTION Action = this->ContextMenu(iX, iY, Actions, iCount);
	this->bDirty = true;
	this->DoAction(Action, iListItem);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::Open(int iItem)
{
	if(iItem < 0 || iItem >= this->iItemCount)
	{
		return;
	}

	char sPath[MAX_PATH_SIZE];
	JoinPath(sPath, this->sDirectory, this->pItems[iItem].Info.sName);

	if(this->pItems[iItem].Info.uAttributes & FILEATTRIB_DIRECTORY)
	{
		this->Navigate(sPath);
		return;
	}

	const char *sName = this->pItems[iItem].Info.sName;
	const int iDot = LastIndexOf(sName, '.');
	if(iDot >= 0 && strcmpi(sName + iDot, APPLICATION_EXTENSION) == 0)
	{
		this->RunApplication(sPath, "", false);
	}
	else{
		this->EditFile(sPath);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Every other file opens in Edit, found in PATH like the shell finds it, or else next to File Manager.
void FileManager::EditFile(const char *sPath)
{
	char sDirectory[MAX_PATH_SIZE];
	char sEdit[MAX_PATH_SIZE];
	char sArguments[MAX_PATH_SIZE + 2];
	SYSFILEINFO Info;

	if(!FindApplication("EDIT", sEdit))
	{
		ParentOf(GetApplicationPath(), sDirectory);
		JoinPath(sEdit, sDirectory, "EDIT" APPLICATION_EXTENSION);
		if(!FileSystem::GetFileInfo(sEdit, &Info))
		{
			this->Message("Open", "Files open in Edit, but EDIT" APPLICATION_EXTENSION " is not in PATH or next to File Manager.");
			return;
		}
	}

	snprintf(sArguments, sizeof(sArguments), "\"%s\"", sPath);
	this->RunApplication(sEdit, sArguments, true);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The application starts in text mode, File Manager comes back when it exits.
void FileManager::RunApplication(const char *sPath, const char *sArguments, bool bGraphical)
{
	Mouse::HidePointer();
	Graphics::Stop();
	Console::Clear();
	SetCurrentDirectory(this->sDirectory);

	const uint uResult = ::RunApplication(sPath, sArguments);
	switch(uResult)
	{
		case PROCESS_EXITED:		break;
		case PROCESS_CRASHED:		break; //The kernel has already displayed why.
		case PROCESS_FILE_ERROR:	printf("\n%s could not be read: %s.", sPath, FileSystem::LastErrorText()); break;
		case PROCESS_WRONG_VERSION:	printf("\n%s was built for another version of TediOS.", sPath); break;
		default:					printf("\n%s could not start.", sPath); break;
	}

	//A graphical application leaves nothing on the screen, unless it could not start.
	if(!bGraphical || uResult != PROCESS_EXITED)
	{
		printf("\n\nPress any key to return to File Manager.");
		Keyboard::GetKey();
	}
	Keyboard::KillCommand(false);

	Graphics::Start(this->iWidth, this->iHeight);
	Mouse::ShowPointer();
	this->Refresh(); //The application may have changed files.
	this->Draw();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::GoUp(void)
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
	this->Navigate(sParent);

	//Select the directory that we came from.
	for(int iItem = 0; iItem < this->iItemCount; iItem++)
	{
		if(strcmpi(this->pItems[iItem].Info.sName, sChild) == 0)
		{
			this->iCursor = iItem;
			this->iAnchor = iItem;
			this->SelectOnly(iItem);
			this->KeepCursorVisible();
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::NewDirectory(void)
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

	while(true)
	{
		if(!this->InputText("New directory", "Name of the new directory:", sName, sizeof(sName)))
		{
			return;
		}
		if(IsValidName(sName))
		{
			break;
		}
		this->Message("New directory", "A name can not contain \\, / or :.");
	}

	JoinPath(sPath, this->sDirectory, sName);
	if(!FileSystem::CreateDirectory(sPath))
	{
		this->Fail("Could not create", sPath);
		return;
	}

	this->Refresh();
	this->iFocus = FOCUS_LIST;
	for(int iItem = 0; iItem < this->iItemCount; iItem++)
	{
		if(strcmpi(this->pItems[iItem].Info.sName, sName) == 0)
		{
			this->iCursor = iItem;
			this->iAnchor = iItem;
			this->SelectOnly(iItem);
			this->KeepCursorVisible();
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::Rename(void)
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

	while(true)
	{
		if(!this->InputText("Rename", "New name:", sName, sizeof(sName)))
		{
			return;
		}
		if(IsValidName(sName))
		{
			break;
		}
		this->Message("Rename", "A name can not contain \\, / or :.");
	}
	if(strcmp(sName, NameOf(sOld)) == 0)
	{
		return; //Not changed.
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

	if(this->iFocus == FOCUS_TREE)
	{
		strcpy(this->sDirectory, sNew); //Keep displaying the same directory, under its new name.
		this->Refresh();
		return;
	}

	this->Refresh();
	for(int iItem = 0; iItem < this->iItemCount; iItem++)
	{
		if(strcmpi(this->pItems[iItem].Info.sName, sName) == 0)
		{
			this->iCursor = iItem;
			this->iAnchor = iItem;
			this->SelectOnly(iItem);
			this->KeepCursorVisible();
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::Delete(void)
{
	char **sSources = NULL;
	const int iCount = this->GetSources(&sSources);
	if(iCount == 0)
	{
		return;
	}

	char sQuestion[FILE_MAX_NAME + 64];
	SYSFILEINFO Info;
	if(iCount == 1)
	{
		const bool bDirectory = Exists(sSources[0], &Info) && (Info.uAttributes & FILEATTRIB_DIRECTORY);
		snprintf(sQuestion, sizeof(sQuestion), "Delete \"%s\"%s?", NameOf(sSources[0]), bDirectory ? " and everything in it" : "");
	}
	else{
		snprintf(sQuestion, sizeof(sQuestion), "Delete these %d items, and everything in the directories?", iCount);
	}

	if(this->Confirm("Delete", sQuestion))
	{
		this->UI.ResetCancel();
		for(int iSource = 0; iSource < iCount; iSource++)
		{
			this->ShowProgress("Deleting", NameOf(sSources[iSource]), iSource, iCount);
			if(!this->DeleteTree(sSources[iSource]) || this->Cancelled())
			{
				break;
			}
		}
		this->Refresh();
	}

	this->FreePaths(sSources, iCount);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::ToClipboard(bool bCut)
{
	this->FreePaths(this->sClipboard, this->iClipCount);
	this->iClipCount = this->GetSources(&this->sClipboard);
	this->bClipCut = bCut;
	this->bDirty = true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::Paste(const char *sDirectory)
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
void FileManager::Transfer(char **sSources, int iCount, const char *sDirectory, bool bMove)
{
	const bool bSameDisk = iCount > 0 && ToUpper(sSources[0][0]) == ToUpper(sDirectory[0]);
	const bool bRename = bMove && bSameDisk;
	static const char *sReplaceButtons[] = { "Replace", "Skip", "Cancel" };

	this->UI.ResetCancel();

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

	for(int iSource = 0; iSource < iCount && !this->Cancelled(); iSource++)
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
				const int iAnswer = this->Ask("Replace", sText, sReplaceButtons, 3);
				if(iAnswer == 1)
				{
					continue;
				}
				if(iAnswer != 0 || !this->DeleteTree(sTarget))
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
		if(!bResult)
		{
			break;
		}
	}

	free(sTarget);
	free(sParent);
	free(sText);
	this->Refresh();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//What the action works on: the selected items in the list, or the current directory if the tree has the focus.
int FileManager::GetSources(char ***sOut)
{
	*sOut = NULL;
	const bool bTree = (this->iFocus == FOCUS_TREE);
	const int iCount = bTree ? ((strlen(this->sDirectory) > 3) ? 1 : 0) : this->SelectedCount();
	if(iCount == 0 || !(*sOut = (char **)calloc(iCount, sizeof(char *))))
	{
		return 0;
	}

	int iFound = 0;
	if(bTree)
	{
		if(((*sOut)[0] = (char *)malloc(MAX_PATH_SIZE)) != NULL)
		{
			strcpy((*sOut)[iFound++], this->sDirectory);
		}
	}
	else{
		for(int iItem = 0; iItem < this->iItemCount && iFound < iCount; iItem++)
		{
			if(this->pItems[iItem].bSelected && ((*sOut)[iFound] = (char *)malloc(MAX_PATH_SIZE)) != NULL)
			{
				JoinPath((*sOut)[iFound++], this->sDirectory, this->pItems[iItem].Info.sName);
			}
		}
	}
	return iFound;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::FreePaths(char **sPaths, int iCount)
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
char **FileManager::ReadNames(const char *sDirectory, int *iCount)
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
bool FileManager::DeleteTree(const char *sPath)
{
	FILEOPERATION Operation;
	memset(&Operation, 0, sizeof(Operation));
	Operation.OnProgress = DeleteProgress;
	Operation.pUserData = this;
	if(!FileSystem::DeleteTree(sPath, &Operation))
	{
		this->Fail(&Operation);
		return false;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::Fail(const char *sWhat, const char *sPath)
{
	char sText[MAX_PATH_SIZE + 128];
	snprintf(sText, sizeof(sText), "%s %s:\n%s.", sWhat, sPath, FileSystem::LastErrorText());
	this->Message("Error", sText);
}

void FileManager::Fail(const FILEOPERATION *pOperation)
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
