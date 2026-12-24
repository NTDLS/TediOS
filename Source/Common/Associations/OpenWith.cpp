////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _ASSOCIATIONS_OPENWITH_CPP_
#define _ASSOCIATIONS_OPENWITH_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The form and the menu to choose an application for a file, see OpenWith.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"
#include "OpenWith.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CLIENT_WIDTH	400
#define CLIENT_HEIGHT	312
#define MARGIN			12
#define BUTTON_WIDTH	88

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static const char *NameOf(const char *sPath)
{
	return sPath + LastIndexOf(sPath, '\\') + 1;
}

//"PAINT" of "C:\Apps\PAINT.BXE". sOut must have room for FILE_MAX_NAME characters.
static void ShownName(const char *sApplication, char *sOut)
{
	snprintf(sOut, FILE_MAX_NAME, "%s", NameOf(sApplication));
	const int iDot = LastIndexOf(sOut, '.');
	if(iDot > 0)
	{
		sOut[iDot] = '\0';
	}
}

static char *CopyOf(const char *sText)
{
	char *sCopy = (char *)malloc(strlen(sText) + 1);
	if(sCopy)
	{
		strcpy(sCopy, sText);
	}
	return sCopy;
}

//The directory of this application, where the others are too.
static void ApplicationDirectory(char *sOut)
{
	strcpy(sOut, GetApplicationPath());
	sOut[LastIndexOf(sOut, '\\') + 1] = '\0';
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

OpenWithDialog::OpenWithDialog(const char *sFile, const DataDocument *pDocument, bool bCanKeep)
{
	char sText[FILE_MAX_NAME + 48];
	this->SetText("Open with");
	this->SetShowInTaskbar(false);
	this->SetCanMinimize(false);
	this->SetClientSize(CLIENT_WIDTH, CLIENT_HEIGHT);
	this->SetMinimumSize(320, 260);

	snprintf(sText, sizeof(sText), "Choose an app to open %s:", NameOf(sFile));
	this->Question.SetAutoSize(false);
	this->Question.SetText(sText);
	this->Question.SetBounds(MARGIN, MARGIN, CLIENT_WIDTH - 2 * MARGIN, Painter::LineHeight());
	this->Question.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT);

	this->Apps.SetBounds(MARGIN, 36, CLIENT_WIDTH - 2 * MARGIN, 164);
	this->Apps.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT | ANCHOR_BOTTOM);
	this->Apps.SelectedIndexChanged.Add(this, &OpenWithDialog::OnSelected);
	this->Apps.ItemActivated.Add(this, &OpenWithDialog::OnActivated);

	this->Search.SetText("&Search for app...");
	this->Search.SetBounds(MARGIN, 208, 160, 26);
	this->Search.SetAnchor(ANCHOR_LEFT | ANCHOR_BOTTOM);
	this->Search.Click.Add(this, &OpenWithDialog::OnSearch);

	//Only what has an extension can be remembered, and applications start by themselves.
	const char *sExtension = FileAssociations::ExtensionOf(sFile);
	const bool bKind = sExtension[0] && strcmpi(sExtension, APPLICATION_EXTENSION + 1) != 0;
	if(bKind)
	{
		snprintf(sText, sizeof(sText), "Always use this app for .%s files", sExtension);
	}
	else{
		snprintf(sText, sizeof(sText), "Always use this app");
	}
	this->Always.SetText(sText);
	this->Always.SetLocation(MARGIN, 246);
	this->Always.SetAnchor(ANCHOR_LEFT | ANCHOR_BOTTOM);
	this->Always.SetEnabled(bKind && bCanKeep);

	this->Ok.SetText("&Open");
	this->Ok.SetLocation(CLIENT_WIDTH - MARGIN - 2 * BUTTON_WIDTH - 8, 274);
	this->Ok.SetAnchor(ANCHOR_RIGHT | ANCHOR_BOTTOM);
	this->Ok.SetDialogResult(DIALOG_OK);
	this->Ok.SetEnabled(false);
	this->Cancel.SetText("Cancel");
	this->Cancel.SetLocation(CLIENT_WIDTH - MARGIN - BUTTON_WIDTH, 274);
	this->Cancel.SetAnchor(ANCHOR_RIGHT | ANCHOR_BOTTOM);
	this->Cancel.SetDialogResult(DIALOG_CANCEL);

	this->Add(&this->Apps);
	this->Add(&this->Question);
	this->Add(&this->Search);
	this->Add(&this->Always);
	this->Add(&this->Ok);
	this->Add(&this->Cancel);
	this->SetAcceptButton(&this->Ok);
	this->SetCancelButton(&this->Cancel);

	//The applications for this kind of file first, then those for the others.
	this->AddApps(FileAssociations::ApplicationsFor(pDocument, sFile));
	const DataNode *pList = pDocument->Find("associations");
	for(const DataNode *pItem = pList ? pList->First() : NULL; pItem; pItem = pItem->Next())
	{
		this->AddApps(pItem->Child("applications"));
	}
	if(this->Apps.Count() > 0)
	{
		this->Apps.SetSelectedIndex(0);
	}
}

OpenWithDialog::~OpenWithDialog(void)
{
	for(int iApp = 0; iApp < this->Apps.Count(); iApp++)
	{
		free(this->Apps.ItemTag(iApp));
	}
}

int OpenWithDialog::AddApp(const char *sName)
{
	char sPath[APPLICATION_MAX_PATH];
	char sShown[FILE_MAX_NAME];
	if(!FindInstalledApplication(sName, sPath))
	{
		return -1;
	}
	for(int iApp = 0; iApp < this->Apps.Count(); iApp++)
	{
		if(FileAssociations::SameApplication((const char *)this->Apps.ItemTag(iApp), sName))
		{
			return iApp;
		}
	}
	char *sKept = CopyOf(sName);
	if(!sKept)
	{
		return -1;
	}
	ShownName(sName, sShown);
	const int iApp = this->Apps.Add(sShown, sKept, ICON_APPLICATION);
	if(iApp < 0)
	{
		free(sKept);
	}
	return iApp;
}

void OpenWithDialog::AddApps(const DataNode *pApplications)
{
	for(const DataNode *pValue = FileAssociations::FirstValue(pApplications); pValue; pValue = FileAssociations::NextValue(pApplications, pValue))
	{
		if(pValue->Text())
		{
			this->AddApp(pValue->Text());
		}
	}
}

void OpenWithDialog::OnSelected(Component *pSender)
{
	this->Ok.SetEnabled(this->Apps.SelectedIndex() >= 0);
}

void OpenWithDialog::OnActivated(Component *pSender)
{
	this->SetDialogResult(DIALOG_OK);
}

void OpenWithDialog::OnSearch(Component *pSender)
{
	char sDirectory[APPLICATION_MAX_PATH];
	ApplicationDirectory(sDirectory);
	OpenFileDialog Dialog;
	Dialog.SetText("Search for app");
	Dialog.SetDirectory(sDirectory);
	Dialog.SetExtension(APPLICATION_EXTENSION);
	if(Dialog.ShowDialog(this) != DIALOG_OK)
	{
		return;
	}
	const char *sPath = Dialog.FileName();
	if(strcmpi(FileAssociations::ExtensionOf(sPath), APPLICATION_EXTENSION + 1) != 0)
	{
		MessageBox::Show(this, "Apps are " APPLICATION_EXTENSION " files.", "Search for app", MB_OK, ICON_WARNING);
		return;
	}

	//One next to this application goes by its name alone, which also works when TediOS is on another disk.
	char sName[FILE_MAX_NAME];
	ShownName(sPath, sName);
	const uint uDirectory = NameOf(sPath) - sPath;
	char sItsDirectory[APPLICATION_MAX_PATH];
	memcpy(sItsDirectory, sPath, uDirectory);
	sItsDirectory[uDirectory] = '\0';
	const int iApp = this->AddApp((strcmpi(sDirectory, sItsDirectory) == 0) ? sName : sPath);
	if(iApp >= 0)
	{
		this->Apps.SetSelectedIndex(iApp);
		this->Apps.EnsureVisible(iApp);
		this->Apps.Focus();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool OpenWithDialog::AskWith(Form *pOwner, const char *sFile, const DataDocument *pDocument, bool bCanKeep, char *sOut)
{
	OpenWithDialog Dialog(sFile, pDocument, bCanKeep);
	if(Dialog.ShowDialog(pOwner) != DIALOG_OK || !Dialog.Selected() || !FindInstalledApplication(Dialog.Selected(), sOut))
	{
		return false;
	}
	char sWhy[ASSOCIATIONS_WHY_SIZE];
	if(Dialog.Always.Checked() && !FileAssociations::SetDefault(sFile, Dialog.Selected(), sWhy))
	{
		char sText[ASSOCIATIONS_WHY_SIZE + 48];
		snprintf(sText, sizeof(sText), "The choice could not be saved.\n\n%s", sWhy);
		MessageBox::Show(pOwner, sText, "Open with", MB_OK, ICON_WARNING);
	}
	return true;
}

bool OpenWithDialog::Ask(Form *pOwner, const char *sFile, char *sOut)
{
	DataDocument Document;
	char sWhy[ASSOCIATIONS_WHY_SIZE];
	const bool bLoaded = FileAssociations::Load(&Document, sWhy);
	if(!bLoaded)
	{
		MessageBox::Show(pOwner, sWhy, "Open with", MB_OK, ICON_WARNING);
	}
	return AskWith(pOwner, sFile, &Document, bLoaded, sOut);
}

bool OpenWithDialog::Find(Form *pOwner, const char *sFile, char *sOut)
{
	char sWhy[ASSOCIATIONS_WHY_SIZE];
	if(FileAssociations::Find(sFile, sOut, sWhy))
	{
		return true;
	}
	DataDocument Document;
	char sUnused[ASSOCIATIONS_WHY_SIZE];
	const bool bLoaded = FileAssociations::Load(&Document, sUnused);
	if(sWhy[0])
	{
		MessageBox::Show(pOwner, sWhy, "Open", MB_OK, ICON_WARNING);
	}
	return AskWith(pOwner, sFile, &Document, bLoaded, sOut);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

OpenWithMenu::OpenWithMenu(void)
{
	this->pOwner = NULL;
	this->pApplications = NULL;
	this->pApplicationsItem = NULL;
	this->pAskItem = NULL;
	this->sFile[0] = '\0';
	this->sApplication[0] = '\0';
	this->uCount = 0;
}

OpenWithMenu::~OpenWithMenu(void)
{
	//The menu itself may be gone already, only the paths are left to free.
	this->FreeProcesses();
}

void OpenWithMenu::FreeProcesses(void)
{
	for(uint uApplication = 0; uApplication < this->uCount; uApplication++)
	{
		free(this->sPaths[uApplication]);
	}
	this->uCount = 0;
}

void OpenWithMenu::AddTo(ContextMenu *pMenu)
{
	this->pApplications = pMenu->AddSubMenu("Open &with");
	for(this->pApplicationsItem = pMenu->First(); this->pApplicationsItem->SubMenu() != this->pApplications;
		this->pApplicationsItem = pMenu->Next(this->pApplicationsItem))
	{
	}
	this->pAskItem = pMenu->Add("Open wit&h...", this, &OpenWithMenu::OnAsk);
	this->SetFile(NULL, NULL);
}

void OpenWithMenu::SetFile(Form *pOwner, const char *sFile)
{
	this->pOwner = pOwner;
	snprintf(this->sFile, sizeof(this->sFile), "%s", sFile ? sFile : "");
	this->pApplications->Clear();
	this->FreeProcesses();
	if(this->sFile[0])
	{
		DataDocument Document;
		char sWhy[ASSOCIATIONS_WHY_SIZE];
		FileAssociations::Load(&Document, sWhy);	//With a mistake in it there are none. "Open with..." says what it is.
		const DataNode *pNames = FileAssociations::ApplicationsFor(&Document, this->sFile);
		for(const DataNode *pName = FileAssociations::FirstValue(pNames); pName; pName = FileAssociations::NextValue(pNames, pName))
		{
			if(pName->Text())
			{
				this->AddApplication(pName->Text());
			}
		}
	}
	this->pApplicationsItem->SetEnabled(this->pApplications->First() != NULL);
	this->pAskItem->SetEnabled(this->sFile[0] != '\0');
}

void OpenWithMenu::AddApplication(const char *sName)
{
	char sShown[FILE_MAX_NAME];
	char sPath[APPLICATION_MAX_PATH];
	if(this->uCount == OPENWITH_MAX_APPLICATIONS)
	{
		return;
	}
	char *sKept = FindInstalledApplication(sName, sPath) ? CopyOf(sPath) : NULL;
	ShownName(sName, sShown);
	MenuItem *pItem = this->pApplications->Add(sShown, this, &OpenWithMenu::OnApplication);
	pItem->SetEnabled(sKept != NULL);	//One that is not there is gray.
	if(sKept)
	{
		pItem->SetTag(sKept);
		this->sPaths[this->uCount++] = sKept;
	}
}

void OpenWithMenu::OnApplication(Component *pSender)
{
	strcpy(this->sApplication, (const char *)((MenuItem *)pSender)->Tag());
	this->Chosen.Raise(this);
}

void OpenWithMenu::OnAsk(Component *pSender)
{
	if(OpenWithDialog::Ask(this->pOwner, this->sFile, this->sApplication))
	{
		this->Chosen.Raise(this);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
