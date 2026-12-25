////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILETOOLS_FILECOMMANDS_CPP_
#define _FILETOOLS_FILECOMMANDS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The menu for files and what its commands do, see FileCommands.h. FileTransfer.cpp copies, moves and deletes, FileZips.cpp has the zip files.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"

#include "FileCommands.h"
#include "FileJob.h"
#include "Shortcut.h"
#include "DiskPropertiesForm.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Command_Text {
	uint uCommand;
	uint uGroup;			//A line is between two groups.
	const char *sText;
	uint uKey;
	uint uModifiers;
} COMMANDTEXT;

//In the order of the menu.
static const COMMANDTEXT gCommands[] = {
	{ FILECOMMAND_OPEN, 0, "&Open", 0, 0 },
	{ FILECOMMAND_OPEN_WITH, 0, NULL, 0, 0 },
	{ FILECOMMAND_CUT, 1, "Cu&t", KEY_X, KEYMOD_CTRL },
	{ FILECOMMAND_COPY, 1, "&Copy", KEY_C, KEYMOD_CTRL },
	{ FILECOMMAND_PASTE, 1, "&Paste", KEY_V, KEYMOD_CTRL },
	{ FILECOMMAND_COPY_NAME, 2, "Copy n&ame", 0, 0 },
	{ FILECOMMAND_COPY_PATH, 2, "Cop&y path", KEY_C, KEYMOD_CTRL | KEYMOD_SHIFT },
	{ FILECOMMAND_RENAME, 3, "&Rename...", KEY_F2, 0 },
	{ FILECOMMAND_DELETE, 3, "&Delete", KEY_DELETE, 0 },
	{ FILECOMMAND_EXTRACT, 4, "&Extract here", 0, 0 },
	{ FILECOMMAND_ADD_TO_ZIP, 4, "Add to &zip...", 0, 0 },
	{ FILECOMMAND_NEW_DIRECTORY, 5, "&New directory...", 0, 0 },
	{ FILECOMMAND_DISK_PROPERTIES, 6, "D&isk properties...", 0, 0 }
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

FileCommands::FileCommands(void)
{
	this->pView = NULL;
	this->uItems = 0;
	this->uOpenWith = 0;
	this->sDropDirectory[0] = '\0';
	this->pDropMove = this->DropMenu.Add("&Move here", this, &FileCommands::OnDropMove);
	this->pDropCopy = this->DropMenu.Add("&Copy here", this, &FileCommands::OnDropCopy);
	this->pDropShortcut = this->DropMenu.Add("Create &shortcut here", this, &FileCommands::OnDropShortcut);
	this->DropMenu.AddSeparator();
	this->DropMenu.Add("Cancel");
}

FileCommands::~FileCommands(void)
{
	for(uint uMenu = 0; uMenu < this->uOpenWith; uMenu++)
	{
		delete this->pOpenWith[uMenu];
	}
}

void FileCommands::AddTo(ContextMenu *pMenu, uint uCommands, bool bShortcuts)
{
	uint uGroup = 0;
	bool bAny = false;
	for(uint uIndex = 0; uIndex < sizeof(gCommands) / sizeof(gCommands[0]); uIndex++)
	{
		const COMMANDTEXT *pCommand = &gCommands[uIndex];
		if(!(uCommands & pCommand->uCommand) || this->uItems >= FILECOMMANDS_MAX_ITEMS)
		{
			continue;
		}
		if(bAny && pCommand->uGroup != uGroup)
		{
			pMenu->AddSeparator();
		}
		bAny = true;
		uGroup = pCommand->uGroup;
		if(pCommand->uCommand == FILECOMMAND_OPEN_WITH)
		{
			if(this->uOpenWith < FILECOMMANDS_MAX_MENUS)
			{
				OpenWithMenu *pNew = new OpenWithMenu();
				pNew->AddTo(pMenu);
				pNew->Chosen.Add(this, &FileCommands::OnOpenWith);
				this->pOpenWith[this->uOpenWith++] = pNew;
			}
			continue;
		}
		MenuItem *pItem = pMenu->Add(pCommand->sText, this, &FileCommands::OnItem);
		pItem->SetTag((void *)(uintptr_t)pCommand->uCommand);
		if(bShortcuts && pCommand->uKey)
		{
			pItem->SetShortcut(pCommand->uKey, pCommand->uModifiers);
		}
		this->pItems[this->uItems++] = pItem;
	}
	pMenu->Opening.Add(this, &FileCommands::OnOpening);
}

static bool AreZips(const PathList *pPaths)
{
	for(uint uPath = 0; uPath < pPaths->Count(); uPath++)
	{
		if(!FilePaths::HasExtension(pPaths->Get(uPath), ZIP_EXTENSION) || FilePaths::IsDirectory(pPaths->Get(uPath)))
		{
			return false;
		}
	}
	return pPaths->Count() > 0;
}

uint FileCommands::Usable(void)
{
	PathList Selected;
	char sDirectory[APPLICATION_MAX_PATH];
	this->pView->SelectedFiles(&Selected);
	this->pView->CurrentDirectory(sDirectory);
	const uint uCount = Selected.Count();
	uint uUsable = FILECOMMAND_COPY_NAME | FILECOMMAND_COPY_PATH | FILECOMMAND_DISK_PROPERTIES;
	uUsable |= this->pView->CanOpen(uCount) ? FILECOMMAND_OPEN : 0;
	uUsable |= (uCount == 1 && !FilePaths::IsDirectory(Selected.Get(0))) ? FILECOMMAND_OPEN_WITH : 0;
	uUsable |= uCount ? FILECOMMAND_COPY : 0;
	if(!FilePaths::IsReadOnly(sDirectory))
	{
		uUsable |= FILECOMMAND_NEW_DIRECTORY;
		uUsable |= Clipboard::HasFiles() ? FILECOMMAND_PASTE : 0;
		uUsable |= uCount ? (FILECOMMAND_CUT | FILECOMMAND_DELETE | FILECOMMAND_ADD_TO_ZIP) : 0;
		uUsable |= (uCount == 1) ? FILECOMMAND_RENAME : 0;
		uUsable |= AreZips(&Selected) ? FILECOMMAND_EXTRACT : 0;
	}
	return uUsable;
}

void FileCommands::OnOpening(Component *pSender)
{
	const uint uUsable = this->Usable();
	for(uint uItem = 0; uItem < this->uItems; uItem++)
	{
		this->pItems[uItem]->SetEnabled((uUsable & (uint)(uintptr_t)this->pItems[uItem]->Tag()) != 0);
	}
	PathList Selected;
	this->pView->SelectedFiles(&Selected);
	for(uint uMenu = 0; uMenu < this->uOpenWith; uMenu++)
	{
		this->pOpenWith[uMenu]->SetFile(this->pView->OwnerForm(), (uUsable & FILECOMMAND_OPEN_WITH) ? Selected.Get(0) : NULL);
	}
}

void FileCommands::OnItem(Component *pSender)
{
	this->Run((uint)(uintptr_t)static_cast<MenuItem *>(pSender)->Tag());
}

void FileCommands::OnOpenWith(Component *pSender)
{
	OpenWithMenu *pChosen = static_cast<OpenWithMenu *>(pSender);
	char sDirectory[APPLICATION_MAX_PATH];
	uint uId;
	this->pView->CurrentDirectory(sDirectory);
	if(FileOpener::OpenWith(pChosen->ApplicationPath(), pChosen->File(), sDirectory, this->pView->OwnerForm(), &uId))
	{
		this->pView->ProcessStarted(uId);
	}
}

void FileCommands::Run(uint uCommand)
{
	if(this->Usable() & uCommand)
	{
		this->Choose(uCommand);
	}
}

void FileCommands::Choose(uint uCommand)
{
	switch(uCommand)
	{
		case FILECOMMAND_OPEN: this->pView->OpenSelected(); break;
		case FILECOMMAND_CUT: this->ToClipboard(true); break;
		case FILECOMMAND_COPY: this->ToClipboard(false); break;
		case FILECOMMAND_PASTE: this->Paste(); break;
		case FILECOMMAND_COPY_NAME: this->CopyText(false); break;
		case FILECOMMAND_COPY_PATH: this->CopyText(true); break;
		case FILECOMMAND_RENAME: this->Rename(); break;
		case FILECOMMAND_DELETE: this->Delete(); break;
		case FILECOMMAND_EXTRACT: this->ExtractHere(); break;
		case FILECOMMAND_ADD_TO_ZIP: this->AddToZip(); break;
		case FILECOMMAND_NEW_DIRECTORY: this->NewDirectory(); break;
		case FILECOMMAND_DISK_PROPERTIES:
		{
			char sDirectory[APPLICATION_MAX_PATH];
			this->pView->CurrentDirectory(sDirectory);
			DiskPropertiesForm::Show(this->pView->OwnerForm(), sDirectory[0]);
			break;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileCommands::Fail(const char *sWhat, const char *sPath)
{
	char sText[APPLICATION_MAX_PATH + 128];
	snprintf(sText, sizeof(sText), "%s %s:\n%s.", sWhat, sPath, FileSystem::LastErrorText());
	MessageBox::Show(this->pView->OwnerForm(), sText, "Files", MB_OK, ICON_ERROR);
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

bool FileCommands::InputName(const char *sCaption, const char *sPrompt, char *sName, uint uSize)
{
	while(true)
	{
		if(!InputBox::Show(this->pView->OwnerForm(), sCaption, sPrompt, sName, uSize))
		{
			return false;
		}
		Trim(sName);
		if(sName[0] && IsValidName(sName))
		{
			return true;
		}
		MessageBox::Show(this->pView->OwnerForm(), "A name can not be empty or contain \\, / or :.", sCaption, MB_OK, ICON_WARNING);
	}
}

void FileCommands::NewDirectory(void)
{
	char sDirectory[APPLICATION_MAX_PATH];
	char sPath[APPLICATION_MAX_PATH];
	char sName[FILE_MAX_NAME] = "New directory";
	this->pView->CurrentDirectory(sDirectory);
	FilePaths::Join(sPath, sDirectory, sName);
	for(int iNumber = 2; FilePaths::Exists(sPath) && iNumber < 100; iNumber++)
	{
		snprintf(sName, sizeof(sName), "New directory (%d)", iNumber);
		FilePaths::Join(sPath, sDirectory, sName);
	}
	if(!this->InputName("New directory", "The name of the new directory:", sName, sizeof(sName)))
	{
		return;
	}
	FilePaths::Join(sPath, sDirectory, sName);
	if(!FileSystem::CreateDirectory(sPath))
	{
		this->Fail("Could not create", sPath);
		return;
	}
	this->pView->FilesChanged(sName);
}

void FileCommands::Rename(void)
{
	PathList Selected;
	this->pView->SelectedFiles(&Selected);
	if(Selected.Count() != 1)
	{
		return;
	}
	//An extension that is not displayed stays.
	const char *sOld = Selected.Get(0);
	const bool bHidden = FilePaths::IsShortcut(sOld) && !Shortcut::ShowExtensions() && !FilePaths::IsDirectory(sOld);
	char sName[FILE_MAX_NAME];
	strncpy(sName, FilePaths::NameOf(sOld), sizeof(sName) - 1);
	sName[sizeof(sName) - 1] = '\0';
	if(bHidden)
	{
		sName[strlen(sName) - strlen(SHORTCUT_EXTENSION)] = '\0';
	}
	if(!this->InputName("Rename", "The new name:", sName, bHidden ? sizeof(sName) - strlen(SHORTCUT_EXTENSION) : sizeof(sName)))
	{
		return;
	}
	char sLabel[FILE_MAX_NAME];
	strcpy(sLabel, sName);
	if(bHidden)
	{
		strcat(sName, SHORTCUT_EXTENSION);
	}
	if(strcmp(sName, FilePaths::NameOf(sOld)) == 0)
	{
		return;
	}
	char sParent[APPLICATION_MAX_PATH];
	char sNew[APPLICATION_MAX_PATH];
	FilePaths::ParentOf(sOld, sParent);
	FilePaths::Join(sNew, sParent, sName);
	if(!FileSystem::Rename(sOld, sNew))
	{
		this->Fail("Could not rename", sOld);
		return;
	}
	if(bHidden)
	{
		//The desktop displays the name that is in the shortcut, if it has one.
		Shortcut *pShortcut = new Shortcut();
		char sError[8];
		if(pShortcut->Load(sNew, sError, sizeof(sError)) && pShortcut->sName[0])
		{
			const SETTING Setting = { "name", sLabel };
			(void)SettingsFile::Write(sNew, &Setting, 1);
		}
		delete pShortcut;
	}
	this->pView->FileMoved(sOld, sNew);
	this->pView->FilesChanged(sName);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileCommands::ToClipboard(bool bCut)
{
	PathList Selected;
	this->pView->SelectedFiles(&Selected);
	if(!Selected.Count())
	{
		return;
	}
	if(!Clipboard::SetFiles(Selected.All(), Selected.Count(), bCut))
	{
		MessageBox::Show(this->pView->OwnerForm(), "These are too many for the clipboard.", bCut ? "Cut" : "Copy", MB_OK, ICON_ERROR);
		return;
	}
	char sWhat[FILE_MAX_NAME];
	char sText[FILE_MAX_NAME + 64];
	Selected.Describe(sWhat, sizeof(sWhat));
	snprintf(sText, sizeof(sText), "%s %s, Paste puts %s in a directory.", bCut ? "Cut" : "Copied", sWhat, (Selected.Count() == 1) ? "it" : "them");
	this->pView->ShowStatus(sText);
}

//The names or paths of what is selected as text, each on a line of its own. With nothing selected, of the directory.
void FileCommands::CopyText(bool bPath)
{
	PathList Selected;
	this->pView->SelectedFiles(&Selected);
	if(!Selected.Count())
	{
		char sDirectory[APPLICATION_MAX_PATH];
		this->pView->CurrentDirectory(sDirectory);
		(void)Selected.Add(sDirectory);
	}
	uint uSize = 1;
	for(uint uPath = 0; uPath < Selected.Count(); uPath++)
	{
		uSize += strlen(Selected.Get(uPath)) + 2;
	}
	char *sText = (char *)malloc(uSize);
	if(!sText)
	{
		return;
	}
	uint uAt = 0;
	for(uint uPath = 0; uPath < Selected.Count(); uPath++)
	{
		const char *sPath = Selected.Get(uPath);
		const char *sPart = (bPath || FilePaths::IsRoot(sPath)) ? sPath : FilePaths::NameOf(sPath);
		uAt += snprintf(sText + uAt, uSize - uAt, "%s%s", uPath ? "\r\n" : "", sPart);
	}
	if(Clipboard::SetText(sText, uAt))
	{
		char sStatus[APPLICATION_MAX_PATH + 32];
		if(Selected.Count() == 1)
		{
			snprintf(sStatus, sizeof(sStatus), "Copied the text %s", sText);
		}
		else{
			snprintf(sStatus, sizeof(sStatus), "Copied %u %s.", Selected.Count(), bPath ? "paths" : "names");
		}
		this->pView->ShowStatus(sStatus);
	}
	free(sText);
}

void FileCommands::Paste(void)
{
	uint uCount = 0;
	bool bMove = false;
	const uint uChange = Clipboard::Changes();
	char **sPaths = Clipboard::GetFiles(&uCount, &bMove);
	if(!sPaths)
	{
		return;
	}
	char sDirectory[APPLICATION_MAX_PATH];
	this->pView->CurrentDirectory(sDirectory);
	this->Transfer(sPaths, uCount, sDirectory, bMove);
	free(sPaths);

	//What was cut can only be pasted once, what was copied can be pasted again.
	if(bMove && Clipboard::Changes() == uChange)
	{
		Clipboard::Clear();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Drag and drop:

void FileCommands::Drag(Control *pSource)
{
	PathList Selected;
	this->pView->SelectedFiles(&Selected);
	if(Selected.Count())
	{
		pSource->FindForm()->DoDragFiles(pSource, Selected.All(), Selected.Count());
	}
}

//Without bMove, whether they can be copied.
bool FileCommands::CanDrop(const char *const *sPaths, uint uCount, const char *sDirectory, bool bMove)
{
	if(!uCount || FilePaths::IsReadOnly(sDirectory) || (bMove && FilePaths::IsReadOnly(sPaths[0])))
	{
		return false;
	}
	char sParent[APPLICATION_MAX_PATH];
	for(uint uPath = 0; uPath < uCount; uPath++)
	{
		if(FilePaths::IsInside(sDirectory, sPaths[uPath]))
		{
			return false; //Into itself.
		}
		FilePaths::ParentOf(sPaths[uPath], sParent);
		if(bMove && strcmpi(sParent, sDirectory) == 0)
		{
			return false; //It is there already.
		}
	}
	return true;
}

//They are in this directory already, and the view gives them another place in it.
bool FileCommands::IsArranging(const char *const *sPaths, uint uCount, const char *sDirectory)
{
	char sParent[APPLICATION_MAX_PATH];
	this->pView->CurrentDirectory(sParent);
	if(!this->pView->CanArrange() || strcmpi(sParent, sDirectory) != 0)
	{
		return false;
	}
	for(uint uPath = 0; uPath < uCount; uPath++)
	{
		FilePaths::ParentOf(sPaths[uPath], sParent);
		if(strcmpi(sParent, sDirectory) != 0)
		{
			return false;
		}
	}
	return uCount > 0;
}

uint FileCommands::DropEffect(Form *pForm, const char *sDirectory)
{
	const char *const *sPaths = pForm->DragFiles();
	const uint uCount = pForm->DragFileCount();
	if(!uCount || !sDirectory)
	{
		return DRAG_NONE;
	}
	const bool bArrange = this->IsArranging(sPaths, uCount, sDirectory);
	if(pForm->DragButton() == MOUSEBUTTON_RIGHT)
	{
		return (bArrange || this->CanDrop(sPaths, uCount, sDirectory, false)) ? DRAG_COPY : DRAG_NONE; //The menu asks.
	}
	//From a disk that can not be written, moving can only copy.
	if((pForm->DragModifiers() & KEYMOD_CTRL) || FilePaths::IsReadOnly(sPaths[0]))
	{
		return this->CanDrop(sPaths, uCount, sDirectory, false) ? DRAG_COPY : DRAG_NONE;
	}
	return (bArrange || this->CanDrop(sPaths, uCount, sDirectory, true)) ? DRAG_MOVE : DRAG_NONE;
}

void FileCommands::DragOver(Control *pTarget, const char *sDirectory, const char *sName)
{
	Form *pForm = pTarget->FindForm();
	const uint uEffect = this->DropEffect(pForm, sDirectory);
	pForm->SetDragEffect(uEffect);
	if(uEffect == DRAG_NONE || (uEffect == DRAG_MOVE && this->IsArranging(pForm->DragFiles(), pForm->DragFileCount(), sDirectory)))
	{
		return;
	}
	PathList Files;
	char sWhat[FILE_MAX_NAME];
	char sText[FILE_MAX_NAME + APPLICATION_MAX_PATH + 32];
	(void)Files.AddAll(pForm->DragFiles(), pForm->DragFileCount());
	Files.Describe(sWhat, sizeof(sWhat));
	const char *sVerb = (pForm->DragButton() == MOUSEBUTTON_RIGHT) ? "Move or copy" : (uEffect == DRAG_MOVE) ? "Move" : "Copy";
	snprintf(sText, sizeof(sText), "%s %s to %s", sVerb, sWhat, sName);
	pForm->SetDragText(sText);
}

void FileCommands::Drop(Control *pTarget, const char *sDirectory)
{
	Form *pForm = pTarget->FindForm();
	const uint uEffect = this->DropEffect(pForm, sDirectory);
	if(uEffect == DRAG_NONE)
	{
		return;
	}
	//The next drag replaces the paths of the form.
	this->Dropped.Clear();
	(void)this->Dropped.AddAll(pForm->DragFiles(), pForm->DragFileCount());
	strcpy(this->sDropDirectory, sDirectory);
	if(pForm->DragButton() == MOUSEBUTTON_RIGHT)
	{
		const bool bArrange = this->IsArranging(this->Dropped.All(), this->Dropped.Count(), sDirectory);
		this->pDropMove->SetEnabled(bArrange || this->CanDrop(this->Dropped.All(), this->Dropped.Count(), sDirectory, true));
		this->pDropCopy->SetEnabled(this->CanDrop(this->Dropped.All(), this->Dropped.Count(), sDirectory, false));
		this->DropMenu.Show(pTarget, pForm->DragX(), pForm->DragY());
		return;
	}
	(uEffect == DRAG_MOVE) ? this->OnDropMove(this) : this->OnDropCopy(this);
}

void FileCommands::OnDropMove(Component *pSender)
{
	if(this->IsArranging(this->Dropped.All(), this->Dropped.Count(), this->sDropDirectory))
	{
		this->pView->Arrange(this->Dropped.All(), this->Dropped.Count());
		return;
	}
	this->Transfer(this->Dropped.All(), this->Dropped.Count(), this->sDropDirectory, true);
}

void FileCommands::OnDropCopy(Component *pSender)
{
	this->Transfer(this->Dropped.All(), this->Dropped.Count(), this->sDropDirectory, false);
}

void FileCommands::OnDropShortcut(Component *pSender)
{
	char sName[FILE_MAX_NAME];
	uint uMade = 0;
	for(; uMade < this->Dropped.Count(); uMade++)
	{
		if(!Shortcut::Create(this->Dropped.Get(uMade), this->sDropDirectory, sName))
		{
			this->Fail("Could not make a shortcut to", this->Dropped.Get(uMade));
			break;
		}
	}
	if(uMade)
	{
		this->pView->FilesChanged(sName);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
