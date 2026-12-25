////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILETOOLS_SHORTCUT_CPP_
#define _FILETOOLS_SHORTCUT_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Shortcuts, and opening files. See Shortcut.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"
#include "../Text/Text.h"
#include "../Associations/OpenWith.h"

#include "Shortcut.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_LINKS			8	//Shortcuts that open shortcuts.
#define EXTENSION_SETTING	"showShortcutExtensions"

//The setting, as it was read the last time.
static bool gShowExtensions;
static bool gRead;
static ui64 gSettingsSize;
static SYSFILETIME gSettingsTime;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void CopyText(char *sOut, uint uSize, const char *sText)
{
	strncpy(sOut, sText ? sText : "", uSize - 1);
	sOut[uSize - 1] = '\0';
}

Shortcut::Shortcut(void)
{
	this->sName[0] = '\0';
	this->sFile[0] = '\0';
	this->sApplication[0] = '\0';
	this->sArguments = NULL;
	this->sDirectory[0] = '\0';
	this->sIcon[0] = '\0';
}

Shortcut::~Shortcut(void)
{
	free(this->sArguments);
}

bool Shortcut::Load(const char *sPath, char *sError, uint uErrorSize)
{
	DataDocument Document;
	if(!Document.Load(sPath))
	{
		if(Document.ErrorLine())
		{
			snprintf(sError, uErrorSize, "%s: %s, line %u.", sPath, Document.ErrorText(), Document.ErrorLine());
		}
		else{
			snprintf(sError, uErrorSize, "%s: %s.", sPath, Document.ErrorText());
		}
		return false;
	}
	CopyText(this->sName, sizeof(this->sName), Document.GetText("name", ""));
	CopyText(this->sFile, sizeof(this->sFile), Document.GetText("file", ""));
	CopyText(this->sApplication, sizeof(this->sApplication), Document.GetText("application", ""));
	free(this->sArguments);
	this->sArguments = DuplicateText(Document.GetText("arguments", ""));
	if(!this->sArguments)
	{
		snprintf(sError, uErrorSize, "%s: there is not enough memory.", sPath);
		return false;
	}
	CopyText(this->sDirectory, sizeof(this->sDirectory), Document.GetText("directory", ""));
	CopyText(this->sIcon, sizeof(this->sIcon), Document.GetText("icon", ""));
	Trim(this->sApplication);
	Trim(this->sFile);
	if(!this->sApplication[0] && !this->sFile[0])
	{
		snprintf(sError, uErrorSize, "%s does not say what to open: it needs \"application:\" or \"file:\".", sPath);
		return false;
	}
	return true;
}

//In double quotes, for YAML.
static void Quote(char *sOut, uint uSize, const char *sText)
{
	uint uAt = 0;
	sOut[uAt++] = '"';
	for(; *sText && uAt + 3 < uSize; sText++)
	{
		if(*sText == '"' || *sText == '\\')
		{
			sOut[uAt++] = '\\';
		}
		sOut[uAt++] = *sText;
	}
	sOut[uAt++] = '"';
	sOut[uAt] = '\0';
}

bool Shortcut::Create(const char *sTarget, const char *sDirectory, char *sName)
{
	//Named after the target: "Notes.txt.lnk", but an application without its extension.
	char sBase[FILE_MAX_NAME];
	char sPath[APPLICATION_MAX_PATH];
	const bool bApplication = FilePaths::IsApplication(sTarget);
	const bool bShortcut = FilePaths::IsShortcut(sTarget);
	CopyText(sBase, FILE_MAX_NAME - 10, FilePaths::NameOf(sTarget));	//Room for the number and the extension.
	if(!sBase[0])
	{
		snprintf(sBase, sizeof(sBase), "Disk %c", sTarget[0]);
	}
	const int iDot = LastIndexOf(sBase, '.');
	if((bApplication || bShortcut) && iDot > 0)
	{
		sBase[iDot] = '\0';
	}
	snprintf(sName, FILE_MAX_NAME, "%s" SHORTCUT_EXTENSION, sBase);
	FilePaths::Join(sPath, sDirectory, sName);
	for(int iNumber = 2; FilePaths::Exists(sPath) && iNumber < 100; iNumber++)
	{
		snprintf(sName, FILE_MAX_NAME, "%s (%d)" SHORTCUT_EXTENSION, sBase, iNumber);
		FilePaths::Join(sPath, sDirectory, sName);
	}
	if(bShortcut)
	{
		return FileSystem::CopyFile(sTarget, sPath);
	}

	const uint uSize = 2 * APPLICATION_MAX_PATH + 32;
	char *sText = (char *)malloc(uSize);
	if(!sText)
	{
		return false;
	}
	strcpy(sText, bApplication ? "application: " : "file: ");
	Quote(sText + strlen(sText), uSize - 32, sTarget);
	strcat(sText, "\r\n");
	File Output;
	const uint uLength = strlen(sText);
	const bool bSaved = Output.Open(sPath, FILE_WRITE | FILE_CREATE) && Output.Write(sText, uLength) == uLength;
	free(sText);
	return bSaved;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Shortcut::CheckSetting(void)
{
	char sPath[APPLICATION_MAX_PATH];
	SYSFILEINFO Info;
	AppSettings::GetPath("Desktop", "Settings.yaml", sPath);
	if(!FileSystem::GetFileInfo(sPath, &Info))
	{
		memset(&Info, 0, sizeof(Info));
	}
	if(gRead && Info.uSize == gSettingsSize && memcmp(&Info.Modified, &gSettingsTime, sizeof(gSettingsTime)) == 0)
	{
		return false;
	}
	const bool bOld = gShowExtensions;
	DataDocument Settings;
	gShowExtensions = Info.uSize && Settings.Load(sPath) && Settings.GetBool(EXTENSION_SETTING, false);
	gRead = true;
	gSettingsSize = Info.uSize;
	gSettingsTime = Info.Modified;
	return gShowExtensions != bOld;
}

bool Shortcut::ShowExtensions(void)
{
	if(!gRead)
	{
		(void)CheckSetting();
	}
	return gShowExtensions;
}

bool Shortcut::SetShowExtensions(bool bShow)
{
	char sPath[APPLICATION_MAX_PATH];
	AppSettings::GetPath("Desktop", "Settings.yaml", sPath);
	const SETTING Setting = { EXTENSION_SETTING, bShow ? "true" : "false" };
	if(!SettingsFile::Write(sPath, &Setting, 1))
	{
		return false;
	}
	gRead = false;
	(void)CheckSetting();
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool Refuse(Form *pOwner, const char *sText)
{
	MessageBox::Show(pOwner, sText, "Open", MB_OK, ICON_ERROR);
	return false;
}

//Starts an application at the same time: one with forms opens them on this desktop, a text application gets a console of its own.
static bool Start(const char *sApplication, const char *sArguments, const char *sDirectory, Form *pOwner, uint *pId)
{
	char sPath[APPLICATION_MAX_PATH];
	char sText[APPLICATION_MAX_PATH + 96];
	*pId = 0;
	if(!FindApplication(sApplication, sPath))
	{
		snprintf(sText, sizeof(sText), "There is no application \"%s\".", sApplication);
		return Refuse(pOwner, sText);
	}

	char sKept[APPLICATION_MAX_PATH];
	CopyText(sKept, sizeof(sKept), GetCurrentDirectory());
	const bool bDirectory = sDirectory && sDirectory[0];
	if(bDirectory && !SetCurrentDirectory(sDirectory))
	{
		snprintf(sText, sizeof(sText), "The directory %s is not there.", sDirectory);
		return Refuse(pOwner, sText);
	}
	const uint uResult = StartApplication(sPath, sArguments, pId);
	if(bDirectory && sKept[0])
	{
		SetCurrentDirectory(sKept);
	}
	if(uResult != PROCESS_EXITED)
	{
		snprintf(sText, sizeof(sText), "%s %s.", sPath, StartErrorText(uResult));
		return Refuse(pOwner, sText);
	}
	return true;
}

//uLinks is how many shortcuts led to it.
static bool OpenPath(const char *sPath, const char *sDirectory, Form *pOwner, uint *pId, uint uLinks)
{
	char sText[APPLICATION_MAX_PATH + 96];
	SYSFILEINFO Info;
	*pId = 0;
	if(!FileSystem::GetFileInfo(sPath, &Info))
	{
		snprintf(sText, sizeof(sText), "Could not find %s:\n%s.", sPath, FileSystem::LastErrorText());
		return Refuse(pOwner, sText);
	}
	if(Info.uAttributes & FILEATTRIB_DIRECTORY)
	{
		return FileOpener::OpenWith("Explore", sPath, sDirectory, pOwner, pId);
	}
	if(FilePaths::IsApplication(sPath))
	{
		return Start(sPath, "", sDirectory, pOwner, pId);
	}
	if(FilePaths::IsShortcut(sPath))
	{
		if(uLinks >= MAX_LINKS)
		{
			snprintf(sText, sizeof(sText), "%s opens itself.", sPath);
			return Refuse(pOwner, sText);
		}
		Shortcut *pShortcut = new Shortcut();
		bool bStarted = false;
		if(!pShortcut->Load(sPath, sText, sizeof(sText)))
		{
			(void)Refuse(pOwner, sText);
		}
		else if(pShortcut->sApplication[0])
		{
			bStarted = Start(pShortcut->sApplication, pShortcut->sArguments, pShortcut->sDirectory[0] ? pShortcut->sDirectory : sDirectory,
				pOwner, pId);
		}
		else{
			bStarted = OpenPath(pShortcut->sFile, sDirectory, pOwner, pId, uLinks + 1);
		}
		delete pShortcut;
		return bStarted;
	}
	char sApplication[APPLICATION_MAX_PATH];
	return OpenWithDialog::Find(pOwner, sPath, sApplication) && FileOpener::OpenWith(sApplication, sPath, sDirectory, pOwner, pId);
}

bool FileOpener::Open(const char *sPath, const char *sDirectory, Form *pOwner, uint *pId)
{
	return OpenPath(sPath, sDirectory, pOwner, pId, 0);
}

bool FileOpener::OpenWith(const char *sApplication, const char *sFile, const char *sDirectory, Form *pOwner, uint *pId)
{
	char sArguments[PATH_ARGUMENT_SIZE] = "";
	(void)AddArgument(sArguments, sizeof(sArguments), sFile);
	return Start(sApplication, sArguments, sDirectory, pOwner, pId);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
