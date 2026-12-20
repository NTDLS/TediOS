////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_FILEDIALOG_CPP_
#define _FORMS_FILEDIALOG_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    OpenFileDialog and SaveFileDialog, see FileDialog.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../sprintf.H"
#include "FileDialog.h"
#include "MessageBox.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CLIENT_WIDTH	540
#define CLIENT_HEIGHT	390
#define MARGIN			12
#define TAG_FOLDER		((void *)1)
#define TAG_FILE		((void *)2)

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Directory and name: "C:\" and "A" is "C:\A", "C:\B" and "A" is "C:\B\A".
static void JoinPath(char *sOut, const char *sFolder, const char *sName)
{
	const uint uLength = strlen(sFolder);
	snprintf(sOut, PROGRAM_MAX_PATH, (uLength && sFolder[uLength - 1] == '\\') ? "%s%s" : "%s\\%s", sFolder, sName);
}

//"C:\A\B" is "C:\A", "C:\A" is "C:\", "C:\" stays.
static void ParentOf(char *sPath)
{
	int iLast = -1;
	int iFirst = -1;
	for(int iChar = 0; sPath[iChar]; iChar++)
	{
		if(sPath[iChar] == '\\')
		{
			iLast = iChar;
			iFirst = (iFirst < 0) ? iChar : iFirst;
		}
	}
	if(iLast < 0)
	{
		return;
	}
	sPath[(iLast == iFirst) ? iLast + 1 : iLast] = 0;
}

static bool IsFolder(const char *sPath)
{
	SYSFILEINFO Info;
	return FileSystem::GetFileInfo(sPath, &Info) && (Info.uAttributes & FILEATTRIB_FOLDER);
}

static bool EndsWith(const char *sName, const char *sEnd)
{
	const uint uName = strlen(sName);
	const uint uEnd = strlen(sEnd);
	return uName >= uEnd && strcmpi(sName + uName - uEnd, sEnd) == 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

FileDialog::FileDialog(bool bSave)
{
	this->bSave = bSave;
	this->bLoading = false;
	this->bLoaded = false;
	this->sExtension = NULL;
	this->sFolder[0] = 0;
	this->sResult[0] = 0;
	this->SetText(bSave ? "Save as" : "Open");
	this->SetShowInTaskbar(false);
	this->SetCanMinimize(false);
	this->SetClientSize(CLIENT_WIDTH, CLIENT_HEIGHT);
	this->SetMinimumSize(420, 300);

	this->FolderLabel.SetText("Disk:");
	this->FolderLabel.SetLocation(MARGIN, 16);
	this->Disks.SetBounds(60, 11, 72, 24);
	this->Disks.SelectedIndexChanged.Add(this, &FileDialog::OnDisk);
	this->Up.SetText("&Up");
	this->Up.SetBounds(140, 10, 56, 26);
	this->Up.Click.Add(this, &FileDialog::OnUp);
	this->Path.SetAutoSize(false);
	this->Path.SetBounds(206, 16, CLIENT_WIDTH - 206 - MARGIN, LINE_HEIGHT);
	this->Path.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT);

	this->Files.SetBounds(MARGIN, 44, CLIENT_WIDTH - 2 * MARGIN, 260);
	this->Files.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT | ANCHOR_BOTTOM);
	this->Files.SelectedIndexChanged.Add(this, &FileDialog::OnSelected);
	this->Files.ItemActivated.Add(this, &FileDialog::OnActivated);

	this->NameLabel.SetText("File name:");
	this->NameLabel.SetLocation(MARGIN, 320);
	this->NameLabel.SetAnchor(ANCHOR_LEFT | ANCHOR_BOTTOM);
	this->Name.SetBounds(100, 316, CLIENT_WIDTH - 100 - MARGIN, 24);
	this->Name.SetAnchor(ANCHOR_LEFT | ANCHOR_RIGHT | ANCHOR_BOTTOM);
	this->Name.SetMaxLength(FILE_MAX_NAME - 1);

	this->Ok.SetText(bSave ? "&Save" : "&Open");
	this->Ok.SetLocation(CLIENT_WIDTH - MARGIN - 2 * 88 - 8, 352);
	this->Ok.SetAnchor(ANCHOR_RIGHT | ANCHOR_BOTTOM);
	this->Ok.Click.Add(this, &FileDialog::OnOk);
	this->Cancel.SetText("Cancel");
	this->Cancel.SetLocation(CLIENT_WIDTH - MARGIN - 88, 352);
	this->Cancel.SetAnchor(ANCHOR_RIGHT | ANCHOR_BOTTOM);
	this->Cancel.SetDialogResult(DIALOG_CANCEL);

	this->Add(&this->FolderLabel);
	this->Add(&this->Disks);
	this->Add(&this->Up);
	this->Add(&this->Path);
	this->Add(&this->Files);
	this->Add(&this->NameLabel);
	this->Add(&this->Name);
	this->Add(&this->Ok);
	this->Add(&this->Cancel);
	this->SetAcceptButton(&this->Ok);
	this->SetCancelButton(&this->Cancel);
	this->Activated.Add(this, &FileDialog::OnShown);
}

void FileDialog::SetFolder(const char *sFolder)
{
	char sFull[PROGRAM_MAX_PATH];
	if(sFolder && FullPath(sFolder, sFull) && IsFolder(sFull))
	{
		strcpy(this->sFolder, sFull);
	}
}

void FileDialog::SetFileName(const char *sName)
{
	//Only the name: a path also sets the directory.
	const char *sOnlyName = sName ? sName : "";
	for(const char *pChar = sOnlyName; *pChar; pChar++)
	{
		if(*pChar == '\\')
		{
			sOnlyName = pChar + 1;
		}
	}
	if(sOnlyName != sName && sName)
	{
		char sFolder[PROGRAM_MAX_PATH];
		strncpy(sFolder, sName, sOnlyName - sName);
		sFolder[sOnlyName - sName] = 0;
		this->SetFolder(sFolder);
	}
	this->Name.SetText(sOnlyName);
}

void FileDialog::OnShown(Component *pSender)
{
	//Each time it is displayed: the disks may have changed.
	if(!this->bLoaded)
	{
		this->bLoaded = true;
		if(!this->sFolder[0])
		{
			strncpy(this->sFolder, GetCurrentFolder(), PROGRAM_MAX_PATH - 1);
			this->sFolder[PROGRAM_MAX_PATH - 1] = 0;
		}
		this->LoadDisks();
		this->Load(this->sFolder);
		this->Name.Focus();
		this->Name.SelectAll();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileDialog::LoadDisks(void)
{
	SYSDISKINFO Disks[FILEDIALOG_MAX_DISKS];
	uint uCount = FileSystem::ListDisks(Disks, FILEDIALOG_MAX_DISKS);
	uCount = (uCount > FILEDIALOG_MAX_DISKS) ? FILEDIALOG_MAX_DISKS : uCount;
	this->bLoading = true;
	this->Disks.Clear();
	for(uint uDisk = 0; uDisk < uCount; uDisk++)
	{
		const char sName[3] = { Disks[uDisk].cLetter, ':', 0 };
		this->cDisks[uDisk] = Disks[uDisk].cLetter;
		this->Disks.Add(sName, NULL, (Disks[uDisk].uType == DISKTYPE_CD) ? ICON_CD : ICON_DISK);
	}
	this->bLoading = false;
}

void FileDialog::Load(const char *sFolder)
{
	char sNew[PROGRAM_MAX_PATH];
	strncpy(sNew, sFolder, PROGRAM_MAX_PATH - 1);
	sNew[PROGRAM_MAX_PATH - 1] = 0;

	this->bLoading = true;
	this->Files.Clear();
	int iFolders = 0;
	uint uPosition = 0;
	SYSFILEINFO Batch[16];
	uint uCount;
	while((uCount = FileSystem::ReadFolder(sNew, &uPosition, Batch, 16)) > 0)
	{
		for(uint uItem = 0; uItem < uCount; uItem++)
		{
			const SYSFILEINFO *pInfo = &Batch[uItem];
			const bool bFolder = (pInfo->uAttributes & FILEATTRIB_FOLDER) != 0;
			if(!bFolder && this->sExtension && !EndsWith(pInfo->sName, this->sExtension))
			{
				continue;
			}
			//In order of the name, the directories first.
			int iAt = bFolder ? 0 : iFolders;
			const int iEnd = bFolder ? iFolders : this->Files.Count();
			while(iAt < iEnd && strcmpi(this->Files.ItemText(iAt), pInfo->sName) < 0)
			{
				iAt++;
			}
			const uint uIcon = bFolder ? ICON_FOLDER : EndsWith(pInfo->sName, PROGRAM_EXTENSION) ? ICON_PROGRAM : ICON_FILE;
			iAt = this->Files.Insert(iAt, pInfo->sName, bFolder ? TAG_FOLDER : TAG_FILE, uIcon);
			if(bFolder)
			{
				iFolders++;
			}
			else if(iAt >= 0)
			{
				char sSize[24];
				const uint uSize = pInfo->uSize;
				if(uSize < 10240)
				{
					snprintf(sSize, sizeof(sSize), "%u bytes", uSize);
				}
				else if(uSize < 10485760)
				{
					snprintf(sSize, sizeof(sSize), "%u KB", (uSize + 1023) / 1024);
				}
				else{
					snprintf(sSize, sizeof(sSize), "%u MB", (uSize + 1048575) / 1048576);
				}
				this->Files.SetItemDetail(iAt, sSize);
			}
		}
	}
	strcpy(this->sFolder, sNew);
	this->Path.SetText(sNew);
	for(int iDisk = 0; iDisk < this->Disks.Count(); iDisk++)
	{
		if(this->cDisks[iDisk] == sNew[0] || this->cDisks[iDisk] == sNew[0] - 'a' + 'A')
		{
			this->Disks.SetSelectedIndex(iDisk);
		}
	}
	this->bLoading = false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileDialog::OnDisk(Component *pSender)
{
	const int iDisk = this->Disks.SelectedIndex();
	if(this->bLoading || iDisk < 0)
	{
		return;
	}
	const char sRoot[4] = { this->cDisks[iDisk], ':', '\\', 0 };
	this->Load(sRoot);
}

void FileDialog::OnUp(Component *pSender)
{
	char sParent[PROGRAM_MAX_PATH];
	strcpy(sParent, this->sFolder);
	ParentOf(sParent);
	this->Load(sParent);
}

void FileDialog::OnSelected(Component *pSender)
{
	const int iItem = this->Files.SelectedIndex();
	if(!this->bLoading && iItem >= 0 && this->Files.ItemTag(iItem) == TAG_FILE)
	{
		this->Name.SetText(this->Files.ItemText(iItem));
	}
}

void FileDialog::OnActivated(Component *pSender)
{
	const int iItem = this->Files.SelectedIndex();
	if(iItem < 0)
	{
		return;
	}
	if(this->Files.ItemTag(iItem) == TAG_FOLDER)
	{
		char sPath[PROGRAM_MAX_PATH];
		JoinPath(sPath, this->sFolder, this->Files.ItemText(iItem));
		this->Load(sPath);
	}
	else{
		this->Name.SetText(this->Files.ItemText(iItem));
		this->Accept();
	}
}

void FileDialog::OnOk(Component *pSender)
{
	//With a directory selected in the list and no name: open the directory.
	const int iItem = this->Files.SelectedIndex();
	if(!this->Name.Text()[0] && iItem >= 0 && this->Files.ItemTag(iItem) == TAG_FOLDER)
	{
		this->OnActivated(NULL);
		return;
	}
	this->Accept();
}

void FileDialog::OnClosed(void)
{
	this->bLoaded = false;
	Form::OnClosed();
}

bool FileDialog::OnKeyDown(const KEYPRESS *pKey)
{
	if(pKey->uKey == KEY_BACKSPACE && !this->Name.Focused())
	{
		this->OnUp(NULL);
		return true;
	}
	return false;
}

void FileDialog::Accept(void)
{
	const char *sName = this->Name.Text();
	if(!sName[0])
	{
		return;
	}
	//A name with a disk or a "\" is a path of its own, else it is in the directory.
	char sPath[PROGRAM_MAX_PATH];
	bool bPath = false;
	for(const char *pChar = sName; *pChar; pChar++)
	{
		bPath = bPath || *pChar == ':' || *pChar == '\\';
	}
	char sJoined[PROGRAM_MAX_PATH];
	JoinPath(sJoined, this->sFolder, sName);
	if(!FullPath(bPath ? sName : sJoined, sPath))
	{
		MessageBox::Show(this, "That path is too long.", this->Text(), MB_OK, ICON_ERROR);
		return;
	}
	if(IsFolder(sPath))
	{
		this->Name.SetText("");
		this->Load(sPath);
		return;
	}
	SYSFILEINFO Info;
	const bool bExists = FileSystem::GetFileInfo(sPath, &Info);
	if(!this->bSave && !bExists)
	{
		char sMessage[PROGRAM_MAX_PATH + 48];
		snprintf(sMessage, sizeof(sMessage), "There is no file %s.", sPath);
		MessageBox::Show(this, sMessage, this->Text(), MB_OK, ICON_ERROR);
		return;
	}
	if(this->bSave && bExists)
	{
		char sMessage[PROGRAM_MAX_PATH + 48];
		snprintf(sMessage, sizeof(sMessage), "%s already exists. Replace it?", sPath);
		if(MessageBox::Show(this, sMessage, this->Text(), MB_YESNO, ICON_WARNING) != DIALOG_YES)
		{
			return;
		}
	}
	strcpy(this->sResult, sPath);
	this->SetDialogResult(DIALOG_OK);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
