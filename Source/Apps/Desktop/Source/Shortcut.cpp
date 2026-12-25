////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DESKTOP_SHORTCUT_CPP_
#define _DESKTOP_SHORTCUT_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The files that Desktop displays, see Desktop.h: shortcuts, applications, directories and other files, and opening them.
    A shortcut is a text file in YAML or JSON with the extension .lnk:

        name: Computer
        application: explore
        arguments: C:\Files
        directory: C:\Files
        icon: Computer
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Text/Text.h"
#include "Desktop.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define FILES_PER_READ	16	//Much faster than one at a time.
#define MIN_DESKTOP_WIDTH	640
#define MIN_DESKTOP_HEIGHT	480

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void CopyText(char *sOut, uint uSize, const char *sText)
{
	strncpy(sOut, sText ? sText : "", uSize - 1);
	sOut[uSize - 1] = '\0';
}

//The directory that a path is in, without the \ at the end: "C:\Apps" of "C:\Apps\Desktop.bxe", "C:" of "C:\File".
static void ParentDirectory(const char *sPath, char *sOut, uint uSize)
{
	CopyText(sOut, uSize, sPath);
	const int iSlash = LastIndexOf(sOut, '\\');
	sOut[(iSlash >= 0) ? iSlash : 0] = '\0';
}

//Reads a number of up to 4 digits, and moves behind it and the spaces after it.
static uint TakeNumber(const char **psText)
{
	const char *sText = *psText;
	uint uNumber = 0;
	for(uint uDigit = 0; uDigit < 4 && *sText >= '0' && *sText <= '9'; uDigit++)
	{
		uNumber = uNumber * 10 + (*sText++ - '0');
	}
	while(*sText == ' ')
	{
		sText++;
	}
	*psText = sText;
	return uNumber;
}

//"1920x1080", also with spaces. False if it is something else, or smaller than any screen.
static bool ParseResolution(const char *sText, uint *pWidth, uint *pHeight)
{
	const uint uWidth = TakeNumber(&sText);
	if((*sText | 0x20) != 'x')
	{
		return false;
	}
	sText++;
	while(*sText == ' ')
	{
		sText++;
	}
	const uint uHeight = TakeNumber(&sText);
	if(*sText || uWidth < MIN_DESKTOP_WIDTH || uHeight < MIN_DESKTOP_HEIGHT)
	{
		return false;
	}
	*pWidth = uWidth;
	*pHeight = uHeight;
	return true;
}

void DesktopFiles::Resolution(uint *pWidth, uint *pHeight)
{
	char sPath[APPLICATION_MAX_PATH];
	DesktopFiles::Directory(DESKTOP_SETTINGS, sPath);
	DataDocument Settings;
	if(!Settings.Load(sPath) || !ParseResolution(Settings.GetText("resolution", ""), pWidth, pHeight))
	{
		*pWidth = DESKTOP_WIDTH;
		*pHeight = DESKTOP_HEIGHT;
	}
}

//Changes one line of Settings.yaml.
static bool SaveSetting(const char *sName, const char *sValue)
{
	char sPath[APPLICATION_MAX_PATH];
	DesktopFiles::Directory(DESKTOP_SETTINGS, sPath);
	const SETTING Setting = { sName, sValue };
	return SettingsFile::Write(sPath, &Setting, 1);
}

bool DesktopFiles::SaveResolution(uint uWidth, uint uHeight)
{
	char sValue[32];
	snprintf(sValue, sizeof(sValue), "%ux%u", uWidth, uHeight);
	return SaveSetting("resolution", sValue);
}

bool DesktopFiles::SaveColor(uint uColor)
{
	char sValue[12];
	snprintf(sValue, sizeof(sValue), "#%06X", uColor);
	return SaveSetting("color", sValue);
}

void DesktopFiles::Volume(uint *pVolume, bool *pMuted)
{
	char sPath[APPLICATION_MAX_PATH];
	DesktopFiles::Directory(DESKTOP_SETTINGS, sPath);
	DataDocument Settings;
	if(Settings.Load(sPath))
	{
		const int iVolume = (int)Settings.GetInt("volume", *pVolume);
		*pVolume = (iVolume < 0) ? 0 : (iVolume > (int)SOUND_MAX_VOLUME) ? SOUND_MAX_VOLUME : (uint)iVolume;
		*pMuted = Settings.GetBool("muted", *pMuted);
	}
}

bool DesktopFiles::SaveVolume(uint uVolume, bool bMuted)
{
	char sValue[12];
	snprintf(sValue, sizeof(sValue), "%u", uVolume);
	return SaveSetting("volume", sValue) && SaveSetting("muted", bMuted ? "true" : "false");
}

uint DesktopFiles::Color(void)
{
	char sPath[APPLICATION_MAX_PATH];
	DesktopFiles::Directory(DESKTOP_SETTINGS, sPath);
	DataDocument Settings;
	uint uColor = COLOR_DESKTOP;
	if(Settings.Load(sPath))
	{
		SettingsFile::ParseColor(Settings.GetText("color", ""), &uColor); //Anything else leaves the default.
	}
	return uColor;
}

void DesktopFiles::Directory(const char *sSub, char *sOut)
{
	//The disk and directory above the directory of Desktop: "C:" of "C:\Apps\Desktop.bxe".
	char sApps[APPLICATION_MAX_PATH];
	char sRoot[APPLICATION_MAX_PATH];
	ParentDirectory(GetApplicationPath(), sApps, sizeof(sApps));
	ParentDirectory(sApps, sRoot, sizeof(sRoot));
	snprintf(sOut, APPLICATION_MAX_PATH, "%s\\AppData\\Desktop", sRoot);

	SYSFILEINFO Info;
	if(!FileSystem::GetFileInfo(sOut, &Info))
	{
		strcpy(sOut, "C:\\AppData\\Desktop");
	}
	if(sSub)
	{
		strncat(sOut, "\\", APPLICATION_MAX_PATH - strlen(sOut) - 1);
		strncat(sOut, sSub, APPLICATION_MAX_PATH - strlen(sOut) - 1);
	}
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
	if(!FilePaths::HasExtension(sIcon, ".png")) //A name can have a directory of System\Icons before it.
	{
		pEntry->pIcon = FindIcon(sIcon, iSize);
		return;
	}
	char sPath[APPLICATION_MAX_PATH];
	if(sIcon[0] && sIcon[1] == ':')
	{
		CopyText(sPath, sizeof(sPath), sIcon);
	}
	else
	{
		char sDirectory[APPLICATION_MAX_PATH];
		ParentDirectory(pEntry->sPath, sDirectory, sizeof(sDirectory));
		snprintf(sPath, sizeof(sPath), "%s\\%s", sDirectory, sIcon);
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
static void Describe(DesktopEntry *pEntry, const SYSFILEINFO *pInfo, int iIconSize, bool bExtensions)
{
	const char *sDefaultIcon = "Document";
	CopyText(pEntry->sLabel, sizeof(pEntry->sLabel), pInfo->sName);
	if(pInfo->uAttributes & FILEATTRIB_DIRECTORY)
	{
		pEntry->uKind = ENTRY_DIRECTORY;
		sDefaultIcon = "Folder";
	}
	else if(FilePaths::IsShortcut(pInfo->sName))
	{
		pEntry->uKind = ENTRY_SHORTCUT;
		sDefaultIcon = "Form";
		if(!bExtensions)
		{
			pEntry->sLabel[strlen(pEntry->sLabel) - strlen(SHORTCUT_EXTENSION)] = '\0';
		}

		//A shortcut that can not be read still displays, and says why when it is opened.
		Shortcut *pShortcut = new Shortcut;
		char sError[8];
		if(pShortcut->Load(pEntry->sPath, sError, sizeof(sError)))
		{
			if(pShortcut->sName[0] && !bExtensions)
			{
				CopyText(pEntry->sLabel, sizeof(pEntry->sLabel), pShortcut->sName);
			}
			ShortcutIcon(pEntry, pShortcut->sIcon, iIconSize);
			if(pShortcut->sFile[0] && !pShortcut->sApplication[0])
			{
				sDefaultIcon = FilePaths::IsDirectory(pShortcut->sFile) ? "Folder" : "Document";
			}
		}
		delete pShortcut;
	}
	else if(FilePaths::IsApplication(pInfo->sName))
	{
		pEntry->uKind = ENTRY_APPLICATION;
		sDefaultIcon = "Form";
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
	const bool bDirectoryA = (pA->uKind == ENTRY_DIRECTORY);
	const bool bDirectoryB = (pB->uKind == ENTRY_DIRECTORY);
	if(bDirectoryA != bDirectoryB)
	{
		return bDirectoryA;
	}
	return strcmpi(pA->sLabel, pB->sLabel) < 0;
}

DesktopEntry *DesktopFiles::ReadEntries(const char *sDirectory, int iIconSize, uint *pCount, bool bExtensions)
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
	while((uFiles = FileSystem::ReadDirectory(sDirectory, &uPosition, pFiles, FILES_PER_READ)) != 0 && uFiles != FILE_ERROR)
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
			snprintf(pEntry->sPath, sizeof(pEntry->sPath), "%s\\%s", sDirectory, pInfo->sName);
			CopyText(pEntry->sFile, sizeof(pEntry->sFile), pInfo->sName);
			pEntry->iColumn = -1;
			pEntry->iRow = -1;
			Describe(pEntry, pInfo, iIconSize, bExtensions);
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
static uint AddSignature(const char *sDirectory, uint uDepth, uint uHash)
{
	SYSFILEINFO *pFiles = (SYSFILEINFO *)malloc(FILES_PER_READ * sizeof(SYSFILEINFO));
	if(!pFiles)
	{
		return uHash;
	}
	uint uPosition = 0;
	uint uFiles;
	while((uFiles = FileSystem::ReadDirectory(sDirectory, &uPosition, pFiles, FILES_PER_READ)) != 0 && uFiles != FILE_ERROR)
	{
		for(uint uFile = 0; uFile < uFiles; uFile++)
		{
			const SYSFILEINFO *pInfo = &pFiles[uFile];
			for(const char *p = pInfo->sName; *p; p++)
			{
				uHash = uHash * 33 + (byte)*p;
			}
			uHash = uHash * 33 + (uint)pInfo->uSize;
			const byte *pTime = (const byte *)&pInfo->Modified;
			for(uint i = 0; i < sizeof(pInfo->Modified); i++)
			{
				uHash = uHash * 33 + pTime[i];
			}
			if(uDepth > 0 && (pInfo->uAttributes & FILEATTRIB_DIRECTORY))
			{
				char sPath[APPLICATION_MAX_PATH];
				snprintf(sPath, sizeof(sPath), "%s\\%s", sDirectory, pInfo->sName);
				uHash = AddSignature(sPath, uDepth - 1, uHash * 33 + 1) * 33 + 2; //So that a file that moves to another directory counts.
			}
		}
	}
	free(pFiles);
	return uHash;
}

uint DesktopFiles::Signature(const char *sSub, bool bSubDirectories)
{
	char sDirectory[APPLICATION_MAX_PATH];
	DesktopFiles::Directory(sSub, sDirectory);
	return AddSignature(sDirectory, bSubDirectories ? MAX_MENU_DEPTH - 1 : 0, 5381);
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

bool DesktopFiles::Open(const DesktopEntry *pEntry, Form *pOwner, Taskbar *pTaskbar)
{
	uint uId;
	if(!FileOpener::Open(pEntry->sPath, NULL, pOwner, &uId))
	{
		return false;
	}
	pTaskbar->Started(uId);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
