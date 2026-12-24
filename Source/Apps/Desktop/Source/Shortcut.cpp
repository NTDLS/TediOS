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
#define MAX_SETTINGS_BYTES	65536
#define RESOLUTION_NAME		"resolution:"	//In Settings.yaml.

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
static void ParentDirectory(const char *sPath, char *sOut, uint uSize)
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

//The whole file, NULL if it can not be read. free() it.
static char *ReadText(const char *sPath, uint *pLength)
{
	File Input;
	if(!Input.Open(sPath, FILE_READ) || Input.Size() > MAX_SETTINGS_BYTES)
	{
		return NULL;
	}
	const uint uBytes = (uint)Input.Size();
	char *sText = (char *)malloc(uBytes + 1);
	if(sText && Input.Read(sText, uBytes) != uBytes)
	{
		free(sText);
		return NULL;
	}
	if(sText)
	{
		sText[uBytes] = '\0';
		*pLength = uBytes;
	}
	return sText;
}

//Where the line "resolution: ..." starts, the end of the text if there is none. The names of YAML have upper and lower case.
static uint FindResolution(const char *sText, uint uLength)
{
	const uint uName = strlen(RESOLUTION_NAME);
	for(uint uAt = 0; uAt < uLength; uAt++)
	{
		if((uAt == 0 || sText[uAt - 1] == '\n') && strncmp(sText + uAt, RESOLUTION_NAME, uName) == 0)
		{
			return uAt;
		}
	}
	return uLength;
}

//The new file is complete before it takes the place of the old one.
bool DesktopFiles::SaveResolution(uint uWidth, uint uHeight)
{
	char sPath[APPLICATION_MAX_PATH];
	char sNew[APPLICATION_MAX_PATH];
	DesktopFiles::Directory(DESKTOP_SETTINGS, sPath);
	DesktopFiles::Directory(DESKTOP_SETTINGS ".new", sNew);

	uint uLength = 0;
	SYSFILEINFO Info;
	const bool bExists = FileSystem::GetFileInfo(sPath, &Info);
	char *sText = bExists ? ReadText(sPath, &uLength) : NULL;
	if(bExists && !sText)
	{
		return false; //It has more than the size, which would be lost.
	}
	const uint uStart = FindResolution(sText, uLength);
	uint uEnd = uStart;
	while(uEnd < uLength && sText[uEnd] != '\r' && sText[uEnd] != '\n')
	{
		uEnd++;
	}

	char sLine[64];
	const bool bAdded = uStart == uLength;	//After the last line, which may have no end.
	snprintf(sLine, sizeof(sLine), "%s" RESOLUTION_NAME " %ux%u%s", (bAdded && uLength > 0 && sText[uLength - 1] != '\n') ? "\r\n" : "",
		uWidth, uHeight, bAdded ? "\r\n" : "");
	const uint uLine = strlen(sLine);

	FileSystem::DeleteFile(sNew);
	File Output;
	bool bSaved = Output.Open(sNew, FILE_WRITE | FILE_CREATE)
		&& (uStart == 0 || Output.Write(sText, uStart) == uStart)
		&& Output.Write(sLine, uLine) == uLine
		&& (uEnd == uLength || Output.Write(sText + uEnd, uLength - uEnd) == uLength - uEnd);
	Output.Close();
	if(sText)
	{
		free(sText);
	}
	bSaved = bSaved && (!bExists || FileSystem::DeleteFile(sPath)) && FileSystem::Rename(sNew, sPath);
	return bSaved;
}

uint DesktopFiles::Color(void)
{
	char sPath[APPLICATION_MAX_PATH];
	DesktopFiles::Directory(DESKTOP_SETTINGS, sPath);
	DataDocument Settings;
	return Settings.Load(sPath) ? ParseColor(Settings.GetText("color", ""), COLOR_DESKTOP) : COLOR_DESKTOP;
}

void DesktopFiles::Directory(const char *sSub, char *sOut)
{
	//The disk and directory above the directory of Desktop: "C:" of "C:\Apps\DESKTOP.BXE".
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

bool DesktopFiles::LoadShortcut(const char *sPath, Shortcut *pOut, char *sError, uint uErrorSize)
{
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
	CopyText(pOut->sApplication, sizeof(pOut->sApplication), Document.GetText("application", ""));
	free(pOut->sArguments);
	pOut->sArguments = DuplicateText(Document.GetText("arguments", ""));
	if(!pOut->sArguments)
	{
		snprintf(sError, uErrorSize, "%s: there is not enough memory.", sPath);
		return false;
	}
	CopyText(pOut->sDirectory, sizeof(pOut->sDirectory), Document.GetText("directory", ""));
	CopyText(pOut->sIcon, sizeof(pOut->sIcon), Document.GetText("icon", ""));
	Trim(pOut->sApplication);
	if(!pOut->sApplication[0])
	{
		snprintf(sError, uErrorSize, "%s does not say which application to start: it needs \"application:\".", sPath);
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
static void Describe(DesktopEntry *pEntry, const SYSFILEINFO *pInfo, int iIconSize)
{
	const char *sDefaultIcon = "Document";
	CopyText(pEntry->sLabel, sizeof(pEntry->sLabel), pInfo->sName);
	if(pInfo->uAttributes & FILEATTRIB_DIRECTORY)
	{
		pEntry->uKind = ENTRY_DIRECTORY;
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
	else if(HasExtension(pInfo->sName, APPLICATION_EXTENSION))
	{
		pEntry->uKind = ENTRY_APPLICATION;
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
	const bool bDirectoryA = (pA->uKind == ENTRY_DIRECTORY);
	const bool bDirectoryB = (pB->uKind == ENTRY_DIRECTORY);
	if(bDirectoryA != bDirectoryB)
	{
		return bDirectoryA;
	}
	return strcmpi(pA->sLabel, pB->sLabel) < 0;
}

DesktopEntry *DesktopFiles::ReadEntries(const char *sDirectory, int iIconSize, uint *pCount)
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

//Starts an application, in sDirectory when it is not "". sApplication is a name found like the shell finds it, or a path.
static bool StartIn(const char *sApplication, const char *sArguments, const char *sDirectory, Form *pOwner, Taskbar *pTaskbar)
{
	char sPath[APPLICATION_MAX_PATH];
	char sText[APPLICATION_MAX_PATH + 96];
	if(!FindApplication(sApplication, sPath))
	{
		snprintf(sText, sizeof(sText), "There is no application \"%s\".", sApplication);
		MessageBox::Show(pOwner, sText, "Desktop", MB_OK, ICON_ERROR);
		return false;
	}

	char sKept[APPLICATION_MAX_PATH];
	CopyText(sKept, sizeof(sKept), GetCurrentDirectory());
	if(sDirectory[0] && !SetCurrentDirectory(sDirectory))
	{
		snprintf(sText, sizeof(sText), "The directory %s is not there.", sDirectory);
		MessageBox::Show(pOwner, sText, "Desktop", MB_OK, ICON_ERROR);
		return false;
	}
	uint uId = 0;
	const uint uResult = StartApplication(sPath, sArguments, &uId);
	if(sDirectory[0] && sKept[0])
	{
		SetCurrentDirectory(sKept);
	}

	if(uResult != PROCESS_EXITED)
	{
		snprintf(sText, sizeof(sText), "%s %s.", sPath, StartErrorText(uResult));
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
			char sError[APPLICATION_MAX_PATH + 96];
			bool bStarted = false;
			if(LoadShortcut(pEntry->sPath, pShortcut, sError, sizeof(sError)))
			{
				bStarted = StartIn(pShortcut->sApplication, pShortcut->sArguments, pShortcut->sDirectory, pOwner, pTaskbar);
			}
			else
			{
				MessageBox::Show(pOwner, sError, "Desktop", MB_OK, ICON_ERROR);
			}
			delete pShortcut;
			return bStarted;
		}
		case ENTRY_DIRECTORY:
			return OpenWith("EXPLORE", pEntry->sPath, pOwner, pTaskbar);
		case ENTRY_APPLICATION:
			return StartIn(pEntry->sPath, "", "", pOwner, pTaskbar);
	}
	char sApplication[APPLICATION_MAX_PATH];
	return OpenWithDialog::Find(pOwner, pEntry->sPath, sApplication)
		&& OpenWith(sApplication, pEntry->sPath, pOwner, pTaskbar);
}

bool DesktopFiles::OpenWith(const char *sApplication, const char *sFile, Form *pOwner, Taskbar *pTaskbar)
{
	char sArguments[PATH_ARGUMENT_SIZE] = "";
	(void)AddArgument(sArguments, sizeof(sArguments), sFile);
	return StartIn(sApplication, sArguments, "", pOwner, pTaskbar);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
