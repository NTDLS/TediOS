////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DESKTOP_SHORTCUT_CPP_
#define _DESKTOP_SHORTCUT_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The files that Desktop displays, see Desktop.h: shortcuts, applications, directories and other files, and opening them.
    A shortcut is a text file in YAML or JSON with the extension .lnk:

        name: Computer
        program: explore
        arguments: C:\Files
        folder: C:\Files
        icon: Computer
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Data/Data.h"
#include "Desktop.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define FILES_PER_READ	16	//Much faster than one at a time.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool HasExtension(const char *sName, const char *sExtension)
{
	const uint uName = strlen(sName);
	const uint uExtension = strlen(sExtension);
	return uName > uExtension && strcmpi(sName + uName - uExtension, sExtension) == 0;
}

static void CopyText(char *sOut, uint uSize, const char *sText)
{
	strncpy(sOut, sText ? sText : "", uSize - 1);
	sOut[uSize - 1] = '\0';
}

//The directory that a path is in, without the \ at the end: "C:\Apps" of "C:\Apps\DESKTOP.BXE", "C:" of "C:\File".
static void ParentFolder(const char *sPath, char *sOut, uint uSize)
{
	CopyText(sOut, uSize, sPath);
	const int iSlash = LastIndexOf(sOut, '\\');
	sOut[(iSlash >= 0) ? iSlash : 0] = '\0';
}

//"#306080" as RGB(0x30, 0x60, 0x80), or the default if it is something else.
static uint ParseColor(const char *sText, uint uDefault)
{
	sText += (*sText == '#') ? 1 : 0;
	uint uColor = 0;
	for(uint uChar = 0; uChar < 6; uChar++)
	{
		const char cDigit = sText[uChar];
		const char cLetter = cDigit | 0x20;
		if(cDigit >= '0' && cDigit <= '9')
		{
			uColor = uColor * 16 + (cDigit - '0');
		}
		else if(cLetter >= 'a' && cLetter <= 'f')
		{
			uColor = uColor * 16 + (cLetter - 'a' + 10);
		}
		else{
			return uDefault;
		}
	}
	return sText[6] ? uDefault : uColor;
}

uint DesktopFiles::Color(void)
{
	char sPath[PROGRAM_MAX_PATH];
	DesktopFiles::Folder(DESKTOP_SETTINGS, sPath);
	DataDocument Settings;
	return Settings.Load(sPath) ? ParseColor(Settings.GetText("color", ""), COLOR_DESKTOP) : COLOR_DESKTOP;
}

void DesktopFiles::Folder(const char *sSub, char *sOut)
{
	//The disk and directory above the directory of Desktop: "C:" of "C:\Apps\DESKTOP.BXE".
	char sApps[PROGRAM_MAX_PATH];
	char sRoot[PROGRAM_MAX_PATH];
	ParentFolder(GetProgramPath(), sApps, sizeof(sApps));
	ParentFolder(sApps, sRoot, sizeof(sRoot));
	snprintf(sOut, PROGRAM_MAX_PATH, "%s\\AppData\\Desktop", sRoot);

	SYSFILEINFO Info;
	if(!FileSystem::GetFileInfo(sOut, &Info))
	{
		strcpy(sOut, "C:\\AppData\\Desktop");
	}
	if(sSub)
	{
		strncat(sOut, "\\", PROGRAM_MAX_PATH - strlen(sOut) - 1);
		strncat(sOut, sSub, PROGRAM_MAX_PATH - strlen(sOut) - 1);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool DesktopFiles::LoadShortcut(const char *sPath, Shortcut *pOut, char *sError, uint uErrorSize)
{
	memset(pOut, 0, sizeof(Shortcut));
	DataDocument Document;
	if(!Document.Load(sPath))
	{
		if(Document.ErrorLine())
		{
			snprintf(sError, uErrorSize, "%s: %s, line %u.", sPath, Document.ErrorText(), Document.ErrorLine());
		}
		else
		{
			snprintf(sError, uErrorSize, "%s: %s.", sPath, Document.ErrorText());
		}
		return false;
	}
	CopyText(pOut->sName, sizeof(pOut->sName), Document.GetText("name", ""));
	CopyText(pOut->sProgram, sizeof(pOut->sProgram), Document.GetText("program", ""));
	CopyText(pOut->sArguments, sizeof(pOut->sArguments), Document.GetText("arguments", ""));
	CopyText(pOut->sFolder, sizeof(pOut->sFolder), Document.GetText("folder", ""));
	CopyText(pOut->sIcon, sizeof(pOut->sIcon), Document.GetText("icon", ""));
	Trim(pOut->sProgram);
	if(!pOut->sProgram[0])
	{
		snprintf(sError, uErrorSize, "%s does not say which application to start: it needs \"program:\".", sPath);
		return false;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//An icon of System\Icons. Not all have every size: then it is the large one, and who draws it makes it fit.
static const Image *FindIcon(const char *sName, int iSize)
{
	const Image *pIcon = Icons::Get(sName, iSize);
	return pIcon ? pIcon : Icons::Get(sName, ICONS_LARGE);
}

//The icon that a shortcut names: one of System\Icons, or a PNG file, complete or next to the shortcut.
static void ShortcutIcon(DesktopEntry *pEntry, const char *sIcon, int iSize)
{
	if(!sIcon[0])
	{
		return;
	}
	if(!HasExtension(sIcon, ".png")) //A name can have a directory of System\Icons before it.
	{
		pEntry->pIcon = FindIcon(sIcon, iSize);
		return;
	}
	char sPath[PROGRAM_MAX_PATH];
	if(sIcon[0] && sIcon[1] == ':')
	{
		CopyText(sPath, sizeof(sPath), sIcon);
	}
	else
	{
		char sFolder[PROGRAM_MAX_PATH];
		ParentFolder(pEntry->sPath, sFolder, sizeof(sFolder));
		snprintf(sPath, sizeof(sPath), "%s\\%s", sFolder, sIcon);
	}
	Image *pImage = new Image();
	if(pImage->Load(sPath))
	{
		pEntry->pOwnIcon = pImage;
		pEntry->pIcon = pImage;
	}
	else
	{
		delete pImage;
	}
}

//Fills in what an entry is, how it is called and its icon.
static void Describe(DesktopEntry *pEntry, const SYSFILEINFO *pInfo, int iIconSize)
{
	const char *sDefaultIcon = "Document";
	CopyText(pEntry->sLabel, sizeof(pEntry->sLabel), pInfo->sName);
	if(pInfo->uAttributes & FILEATTRIB_FOLDER)
	{
		pEntry->uKind = ENTRY_FOLDER;
		sDefaultIcon = "Folder";
	}
	else if(HasExtension(pInfo->sName, SHORTCUT_EXTENSION))
	{
		pEntry->uKind = ENTRY_SHORTCUT;
		sDefaultIcon = "Window";
		pEntry->sLabel[strlen(pEntry->sLabel) - strlen(SHORTCUT_EXTENSION)] = '\0';

		//A shortcut that can not be read still displays, and says why when it is opened.
		Shortcut *pShortcut = new Shortcut;
		char sError[8];
		if(DesktopFiles::LoadShortcut(pEntry->sPath, pShortcut, sError, sizeof(sError)))
		{
			if(pShortcut->sName[0])
			{
				CopyText(pEntry->sLabel, sizeof(pEntry->sLabel), pShortcut->sName);
			}
			ShortcutIcon(pEntry, pShortcut->sIcon, iIconSize);
		}
		delete pShortcut;
	}
	else if(HasExtension(pInfo->sName, PROGRAM_EXTENSION))
	{
		pEntry->uKind = ENTRY_PROGRAM;
		sDefaultIcon = "Window";
	}
	else
	{
		pEntry->uKind = ENTRY_FILE;
	}
	if(!pEntry->pIcon)
	{
		pEntry->pIcon = FindIcon(sDefaultIcon, iIconSize);
	}
}

//Directories first, then by the label.
static bool Before(const DesktopEntry *pA, const DesktopEntry *pB)
{
	const bool bFolderA = (pA->uKind == ENTRY_FOLDER);
	const bool bFolderB = (pB->uKind == ENTRY_FOLDER);
	if(bFolderA != bFolderB)
	{
		return bFolderA;
	}
	return strcmpi(pA->sLabel, pB->sLabel) < 0;
}

DesktopEntry *DesktopFiles::ReadEntries(const char *sFolder, int iIconSize, uint *pCount)
{
	*pCount = 0;
	SYSFILEINFO *pFiles = (SYSFILEINFO *)malloc(FILES_PER_READ * sizeof(SYSFILEINFO));
	if(!pFiles)
	{
		return NULL;
	}
	DesktopEntry *pEntries = NULL;
	uint uPosition = 0;
	uint uFiles;
	while((uFiles = FileSystem::ReadFolder(sFolder, &uPosition, pFiles, FILES_PER_READ)) != 0 && uFiles != FILE_ERROR)
	{
		DesktopEntry *pNew = (DesktopEntry *)realloc(pEntries, (*pCount + uFiles) * sizeof(DesktopEntry));
		if(!pNew)
		{
			break;
		}
		pEntries = pNew;
		for(uint uFile = 0; uFile < uFiles; uFile++)
		{
			const SYSFILEINFO *pInfo = &pFiles[uFile];
			DesktopEntry *pEntry = &pEntries[*pCount];
			memset(pEntry, 0, sizeof(DesktopEntry));
			snprintf(pEntry->sPath, sizeof(pEntry->sPath), "%s\\%s", sFolder, pInfo->sName);
			CopyText(pEntry->sFile, sizeof(pEntry->sFile), pInfo->sName);
			pEntry->iColumn = -1;
			pEntry->iRow = -1;
			Describe(pEntry, pInfo, iIconSize);
			(*pCount)++;
		}
	}
	free(pFiles);

	//Few entries: an insertion sort is enough.
	for(uint i = 1; i < *pCount; i++)
	{
		DesktopEntry Moving = pEntries[i];
		uint j = i;
		while(j > 0 && Before(&Moving, &pEntries[j - 1]))
		{
			pEntries[j] = pEntries[j - 1];
			j--;
		}
		pEntries[j] = Moving;
	}
	return pEntries;
}

//Adds the files in a directory to the hash, and those in its directories down to uDepth.
static uint AddSignature(const char *sFolder, uint uDepth, uint uHash)
{
	SYSFILEINFO *pFiles = (SYSFILEINFO *)malloc(FILES_PER_READ * sizeof(SYSFILEINFO));
	if(!pFiles)
	{
		return uHash;
	}
	uint uPosition = 0;
	uint uFiles;
	while((uFiles = FileSystem::ReadFolder(sFolder, &uPosition, pFiles, FILES_PER_READ)) != 0 && uFiles != FILE_ERROR)
	{
		for(uint uFile = 0; uFile < uFiles; uFile++)
		{
			const SYSFILEINFO *pInfo = &pFiles[uFile];
			for(const char *p = pInfo->sName; *p; p++)
			{
				uHash = uHash * 33 + (byte)*p;
			}
			uHash = uHash * 33 + pInfo->uSize;
			const byte *pTime = (const byte *)&pInfo->Modified;
			for(uint i = 0; i < sizeof(pInfo->Modified); i++)
			{
				uHash = uHash * 33 + pTime[i];
			}
			if(uDepth > 0 && (pInfo->uAttributes & FILEATTRIB_FOLDER))
			{
				char sPath[PROGRAM_MAX_PATH];
				snprintf(sPath, sizeof(sPath), "%s\\%s", sFolder, pInfo->sName);
				uHash = AddSignature(sPath, uDepth - 1, uHash * 33 + 1) * 33 + 2; //So that a file that moves to another directory counts.
			}
		}
	}
	free(pFiles);
	return uHash;
}

uint DesktopFiles::Signature(const char *sSub, bool bSubFolders)
{
	char sFolder[PROGRAM_MAX_PATH];
	DesktopFiles::Folder(sSub, sFolder);
	return AddSignature(sFolder, bSubFolders ? MAX_MENU_DEPTH - 1 : 0, 5381);
}

void DesktopFiles::FreeEntries(DesktopEntry *pEntries, uint uCount)
{
	for(uint i = 0; i < uCount; i++)
	{
		delete pEntries[i].pOwnIcon;
	}
	free(pEntries);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Starts an application, in sFolder when it is not "". sProgram is a name found like the shell finds it, or a path.
static bool StartIn(const char *sProgram, const char *sArguments, const char *sFolder, Form *pOwner, Taskbar *pTaskbar)
{
	char sPath[PROGRAM_MAX_PATH];
	char sText[PROGRAM_MAX_PATH + 96];
	if(!FindProgram(sProgram, sPath))
	{
		snprintf(sText, sizeof(sText), "There is no application \"%s\".", sProgram);
		MessageBox::Show(pOwner, sText, "Desktop", MB_OK, ICON_ERROR);
		return false;
	}

	char sKept[PROGRAM_MAX_PATH];
	CopyText(sKept, sizeof(sKept), GetCurrentFolder());
	if(sFolder[0] && !SetCurrentFolder(sFolder))
	{
		snprintf(sText, sizeof(sText), "The directory %s is not there.", sFolder);
		MessageBox::Show(pOwner, sText, "Desktop", MB_OK, ICON_ERROR);
		return false;
	}
	uint uId = 0;
	const uint uResult = StartProgram(sPath, sArguments, &uId);
	if(sFolder[0] && sKept[0])
	{
		SetCurrentFolder(sKept);
	}

	if(uResult != PROGRAM_EXITED)
	{
		snprintf(sText, sizeof(sText), "%s %s", sPath, (uResult == PROGRAM_WRONG_VERSION) ? "was built for another version of TediOS."
			: (uResult == PROGRAM_NO_MEMORY) ? "needs more memory than there is." : "could not be started.");
		MessageBox::Show(pOwner, sText, "Desktop", MB_OK, ICON_ERROR);
		return false;
	}
	//printf("Desktop: started %s, application %u\n", sPath, uId);
	pTaskbar->Started(uId);
	return true;
}

bool DesktopFiles::Open(const DesktopEntry *pEntry, Form *pOwner, Taskbar *pTaskbar)
{
	switch(pEntry->uKind)
	{
		case ENTRY_SHORTCUT:
		{
			//Read again: it may have changed since it was displayed.
			Shortcut *pShortcut = new Shortcut;
			char sError[PROGRAM_MAX_PATH + 96];
			bool bStarted = false;
			if(LoadShortcut(pEntry->sPath, pShortcut, sError, sizeof(sError)))
			{
				bStarted = StartIn(pShortcut->sProgram, pShortcut->sArguments, pShortcut->sFolder, pOwner, pTaskbar);
			}
			else
			{
				MessageBox::Show(pOwner, sError, "Desktop", MB_OK, ICON_ERROR);
			}
			delete pShortcut;
			return bStarted;
		}
		case ENTRY_FOLDER:
			return StartIn("EXPLORE", pEntry->sPath, "", pOwner, pTaskbar);
		case ENTRY_PROGRAM:
			return StartIn(pEntry->sPath, "", "", pOwner, pTaskbar);
	}
	char sProgram[PROGRAM_MAX_PATH];
	return OpenWithDialog::Find(pOwner, pEntry->sPath, sProgram)
		&& OpenWith(sProgram, pEntry->sPath, pOwner, pTaskbar);
}

bool DesktopFiles::OpenWith(const char *sProgram, const char *sFile, Form *pOwner, Taskbar *pTaskbar)
{
	char sArguments[PROGRAM_MAX_ARGUMENTS];
	snprintf(sArguments, sizeof(sArguments), "\"%s\"", sFile);
	return StartIn(sProgram, sArguments, "", pOwner, pTaskbar);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
