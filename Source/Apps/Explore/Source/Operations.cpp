////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _OPERATIONS_CPP_
#define _OPERATIONS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What Explore does with files: opening them, the path that the user types, and what the commands that it shares with Desktop have to know.
        See FileCommands.h of the FileTools library for those.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/Application/API.h"

#include "../../../Common/sprintf.H"
#include "../../../Common/FileTools/Shortcut.h"
#include "ExploreForm.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ExploreForm::Open(int iItem)
{
	if(iItem < 0 || iItem >= this->iItemCount)
	{
		return;
	}
	char sPath[MAX_PATH_SIZE];
	FilePaths::Join(sPath, this->sDirectory, this->pItems[iItem].sName);
	if(this->pItems[iItem].uAttributes & FILEATTRIB_DIRECTORY)
	{
		this->Navigate(sPath);
		this->List.Focus();
		return;
	}
	this->OpenFile(sPath);
}

//Like a double click on the desktop, but a shortcut to a directory opens it here.
void ExploreForm::OpenFile(const char *sPath)
{
	char sText[MAX_PATH_SIZE + 32];
	if(FilePaths::IsShortcut(sPath))
	{
		Shortcut *pShortcut = new Shortcut();
		const bool bDirectory = pShortcut->Load(sPath, sText, sizeof(sText)) && !pShortcut->sApplication[0]
			&& FilePaths::IsDirectory(pShortcut->sFile);
		if(bDirectory)
		{
			this->Navigate(pShortcut->sFile);
			this->List.Focus();
		}
		delete pShortcut;
		if(bDirectory)
		{
			return;
		}
	}
	uint uId;
	if(FileOpener::Open(sPath, this->sDirectory, this, &uId))
	{
		snprintf(sText, sizeof(sText), "Opened %s.", FilePaths::NameOf(sPath));
		this->Status.SetText(sText);
	}
}

//A directory is displayed, and a file opens. The path can be in quotes, and it can start in the current directory.
void ExploreForm::OpenAddress(void)
{
	char sTyped[MAX_PATH_SIZE];
	char sPath[MAX_PATH_SIZE];
	strncpy(sTyped, this->Address.Text(), sizeof(sTyped) - 1);
	sTyped[sizeof(sTyped) - 1] = '\0';
	Trim(sTyped);
	const int iLength = strlen(sTyped);
	if(iLength >= 2 && sTyped[0] == '"' && sTyped[iLength - 1] == '"')
	{
		sTyped[iLength - 1] = '\0';
		memmove(sTyped, sTyped + 1, iLength - 1);
	}
	if(!sTyped[0])
	{
		this->Address.SetText(this->sDirectory);
		return;
	}
	(void)SetCurrentDirectory(this->sDirectory);
	if(!FullPath(sTyped, sPath))
	{
		MessageBox::Show(this, "This is not a path, like C:\\Files.", "Explore", MB_OK, ICON_WARNING);
		return;
	}
	FileSystem::RealCase(sPath);
	SYSFILEINFO Info;
	if(!FilePaths::IsRoot(sPath) && FileSystem::GetFileInfo(sPath, &Info) && !(Info.uAttributes & FILEATTRIB_DIRECTORY))
	{
		this->Address.SetText(this->sDirectory);
		this->List.Focus();
		this->OpenFile(sPath);
		return;
	}
	if(this->Navigate(sPath)) //Else what was typed stays, to correct it.
	{
		this->List.Focus();
	}
}

void ExploreForm::GoUp(void)
{
	if(strlen(this->sDirectory) <= 3)
	{
		return;
	}
	char sChild[FILE_MAX_NAME];
	char sParent[MAX_PATH_SIZE];
	strncpy(sChild, FilePaths::NameOf(this->sDirectory), FILE_MAX_NAME - 1);
	sChild[FILE_MAX_NAME - 1] = '\0';
	FilePaths::ParentOf(this->sDirectory, sParent);
	if(this->Navigate(sParent))
	{
		this->SelectName(sChild); //The directory that we came from.
		this->List.Focus();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//For FileCommands:

void ExploreForm::OpenSelected(void)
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
	this->Open(this->List.SelectedRow());
}

bool ExploreForm::CanOpen(uint uSelected)
{
	return this->TreeIsSource() || uSelected == 1;
}

void ExploreForm::CurrentDirectory(char *sOut)
{
	//A disk that can not be read is selected in the tree, but its files are not displayed.
	TreeNode *pNode = this->TreeIsSource() ? this->Tree.SelectedNode() : NULL;
	if(pNode && this->Tree.SelectedCount() == 1)
	{
		this->NodePath(pNode, sOut);
		return;
	}
	strcpy(sOut, this->sDirectory);
}

//The selected items of the list, or the selected directories if the tree has the focus.
void ExploreForm::SelectedFiles(PathList *pOut)
{
	char sPath[MAX_PATH_SIZE];
	if(this->TreeIsSource())
	{
		for(TreeNode *pNode = this->Tree.NextSelected(NULL); pNode; pNode = this->Tree.NextSelected(pNode))
		{
			this->NodePath(pNode, sPath);
			if(!FilePaths::IsRoot(sPath)) //A disk can not be copied, moved, renamed or deleted.
			{
				(void)pOut->Add(sPath);
			}
		}
		return;
	}
	for(int iItem = 0; iItem < this->iItemCount; iItem++)
	{
		if(this->List.IsSelected(iItem))
		{
			FilePaths::Join(sPath, this->sDirectory, this->pItems[iItem].sName);
			(void)pOut->Add(sPath);
		}
	}
}

//The directory that is displayed can be the one that moved, or be in it: it is displayed where it is now.
void ExploreForm::FileMoved(const char *sFrom, const char *sTo)
{
	if(!FilePaths::IsInside(this->sDirectory, sFrom))
	{
		return;
	}
	char sNow[MAX_PATH_SIZE];
	if(sTo)
	{
		snprintf(sNow, sizeof(sNow), "%s%s", sTo, this->sDirectory + strlen(sFrom));
	}
	else{
		FilePaths::ParentOf(sFrom, sNow);
	}
	strcpy(this->sDirectory, sNow);
}

void ExploreForm::FilesChanged(const char *sSelect)
{
	this->Refresh();
	if(sSelect && !this->TreeIsSource())
	{
		this->SelectName(sSelect);
	}
}

void ExploreForm::ShowStatus(const char *sText)
{
	this->Status.SetText(sText);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Drag and drop:

void ExploreForm::OnItemDrag(Component *pSender)
{
	this->Files.Drag((Control *)pSender);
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
	const int iRow = this->List.DropRow();
	if(iRow >= 0 && iRow < this->iItemCount && (this->pItems[iRow].uAttributes & FILEATTRIB_DIRECTORY))
	{
		FilePaths::Join(sOut, this->sDirectory, this->pItems[iRow].sName);
	}
	else{
		strcpy(sOut, this->sDirectory);
	}
	return sOut[0] != '\0';
}

void ExploreForm::OnDragOver(Component *pSender)
{
	char sTarget[MAX_PATH_SIZE] = "";
	const bool bAny = this->DropDirectory(pSender, sTarget);
	this->Files.DragOver((Control *)pSender, bAny ? sTarget : NULL, FilePaths::IsRoot(sTarget) ? sTarget : FilePaths::NameOf(sTarget));
}

void ExploreForm::OnDragDrop(Component *pSender)
{
	char sTarget[MAX_PATH_SIZE];
	if(this->DropDirectory(pSender, sTarget))
	{
		this->Files.Drop((Control *)pSender, sTarget);
	}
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
			this->FreeNames(sNames, *iCount);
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
					this->FreeNames(sNames, *iCount);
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

void ExploreForm::FreeNames(char **sNames, int iCount)
{
	for(int iName = 0; iName < iCount && sNames; iName++)
	{
		free(sNames[iName]);
	}
	free(sNames);
}

void ExploreForm::Fail(const char *sWhat, const char *sPath)
{
	char sText[MAX_PATH_SIZE + 128];
	snprintf(sText, sizeof(sText), "%s %s:\n%s.", sWhat, sPath, FileSystem::LastErrorText());
	MessageBox::Show(this, sText, "Explore", MB_OK, ICON_ERROR);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
