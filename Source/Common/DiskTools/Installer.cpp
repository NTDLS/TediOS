////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _INSTALLER_CPP_
#define _INSTALLER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See "Installer.h".
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../Application/API.h"
#include "../OS.h"

#include "Installer.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define BOOT_BUFFER_SIZE	(512 * 1024)	//More than any of the two boot loaders has.

//The files of INSTALL_SYSTEM_DIRECTORY that are the user's.
static const char * const gKeep[] = { "Startup.sh", "Associations.yaml", "Network.yaml", "Preferences.yaml" };

//What is going on while Install() runs.
struct INSTALLRUN {
	INSTALLPROGRESS pProgress;
	void *pUserData;
	ui64 uTotal;		//Bytes that will be copied, at most: files that are kept are counted too.
	ui64 uDone;
	char *sError;
	uint uErrorSize;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Writes the text of an error, when the caller wants one.
static void SetError(INSTALLRUN *pRun, const char *sText, const char *sMore)
{
	if(pRun->sError && pRun->uErrorSize)
	{
		snprintf(pRun->sError, pRun->uErrorSize, "%s%s%s", sText, *sMore ? ": " : "", sMore);
	}
}

//Is it a file with the extension of an application?
static bool IsApplication(const SYSFILEINFO *pInfo)
{
	const int iExtension = LastIndexOf(pInfo->sName, '.');
	return !(pInfo->uAttributes & FILEATTRIB_DIRECTORY)
		&& iExtension > 0 && strcmpi(pInfo->sName + iExtension, APPLICATION_EXTENSION) == 0;
}

//Is it a file that the user changes, so that an installation leaves it alone?
static bool IsKept(const char *sName)
{
	for(uint uFile = 0; uFile < sizeof(gKeep) / sizeof(gKeep[0]); uFile++)
	{
		if(strcmpi(sName, gKeep[uFile]) == 0)
		{
			return true;
		}
	}
	return false;
}

//Tells the caller how far it is, before a file is copied.
static void Report(INSTALLRUN *pRun, const char *sWhat)
{
	if(pRun->pProgress)
	{
		uint uPercent = pRun->uTotal ? (uint)(pRun->uDone * 100 / pRun->uTotal) : 0;
		pRun->pProgress(uPercent > 99 ? 99 : uPercent, sWhat, pRun->pUserData);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The size of all files in a directory and below it, or only the applications in it. 0 if it is not there.
static ui64 Measure(const char *sDirectory, bool bApplications)
{
	char sPath[APPLICATION_MAX_PATH];
	SYSFILEINFO Info;
	uint uPosition = 0;
	ui64 uTotal = 0;
	while(FileSystem::ReadDirectory(sDirectory, &uPosition, &Info, 1) == 1)
	{
		if(bApplications)
		{
			uTotal += IsApplication(&Info) ? Info.uSize : 0;
		}
		else if(Info.uAttributes & FILEATTRIB_DIRECTORY)
		{
			snprintf(sPath, sizeof(sPath), "%s\\%s", sDirectory, Info.sName);
			uTotal += Measure(sPath, false);
		}
		else{
			uTotal += Info.uSize;
		}
	}
	return uTotal;
}

//Copies a file.
static bool CopyOne(INSTALLRUN *pRun, const char *sSource, const char *sTarget, ui64 uSize, const char *sName)
{
	Report(pRun, sName);
	FILEOPERATION Operation;
	memset(&Operation, 0, sizeof(Operation));
	if(!FileSystem::CopyFile(sSource, sTarget, &Operation))
	{
		char sText[APPLICATION_MAX_PATH + 64];
		snprintf(sText, sizeof(sText), "%s %s", Operation.sFailed, Operation.sPath);
		SetError(pRun, sText, FileSystem::ErrorText(Operation.uError));
		return false;
	}
	pRun->uDone += uSize;
	return true;
}

//Creates the directory if it does not exist. Its parent must exist.
static bool MakeDirectory(INSTALLRUN *pRun, const char *sDirectory)
{
	SYSFILEINFO Info;
	bool bMade = false;
	if(FileSystem::GetFileInfo(sDirectory, &Info))
	{
		bMade = (Info.uAttributes & FILEATTRIB_DIRECTORY) != 0;
	}
	else{
		bMade = FileSystem::CreateDirectory(sDirectory);
	}
	if(!bMade)
	{
		char sText[APPLICATION_MAX_PATH + 32];
		snprintf(sText, sizeof(sText), "%s could not be created", sDirectory);
		SetError(pRun, sText, FileSystem::LastErrorText());
	}
	return bMade;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Copies all applications of a directory, and nothing else.
static bool CopyApplications(INSTALLRUN *pRun, const char *sSourceDirectory, const char *sTargetDirectory)
{
	char sSource[APPLICATION_MAX_PATH];
	char sTarget[APPLICATION_MAX_PATH];
	SYSFILEINFO Info;
	uint uPosition = 0;
	uint uCount;

	while((uCount = FileSystem::ReadDirectory(sSourceDirectory, &uPosition, &Info, 1)) == 1)
	{
		if(IsApplication(&Info))
		{
			snprintf(sSource, sizeof(sSource), "%s\\%s", sSourceDirectory, Info.sName);
			snprintf(sTarget, sizeof(sTarget), "%s\\%s", sTargetDirectory, Info.sName);
			if(!CopyOne(pRun, sSource, sTarget, Info.uSize, Info.sName))
			{
				return false;
			}
		}
	}
	if(uCount == FILE_ERROR)
	{
		SetError(pRun, "The applications could not be read", FileSystem::LastErrorText());
		return false;
	}
	return true;
}

//Copies a directory with all files and directories in it. The target directory is created if needed. bKeep: files that are
//	there already stay as they are. Those of gKeep always do.
static bool CopyDirectory(INSTALLRUN *pRun, const char *sSourceDirectory, const char *sTargetDirectory, bool bKeep)
{
	SYSFILEINFO Existing;
	char sSource[APPLICATION_MAX_PATH];
	char sTarget[APPLICATION_MAX_PATH];
	SYSFILEINFO Info;
	uint uPosition = 0;
	uint uCount;

	if(!MakeDirectory(pRun, sTargetDirectory))
	{
		return false;
	}
	while((uCount = FileSystem::ReadDirectory(sSourceDirectory, &uPosition, &Info, 1)) == 1)
	{
		snprintf(sSource, sizeof(sSource), "%s\\%s", sSourceDirectory, Info.sName);
		snprintf(sTarget, sizeof(sTarget), "%s\\%s", sTargetDirectory, Info.sName);

		if(Info.uAttributes & FILEATTRIB_DIRECTORY)
		{
			if(!CopyDirectory(pRun, sSource, sTarget, bKeep))
			{
				return false;
			}
		}
		else if((bKeep || IsKept(Info.sName)) && FileSystem::GetFileInfo(sTarget, &Existing))
		{
			pRun->uDone += Info.uSize;
		}
		else if(!CopyOne(pRun, sSource, sTarget, Info.uSize, Info.sName))
		{
			return false;
		}
	}
	if(uCount == FILE_ERROR)
	{
		char sText[APPLICATION_MAX_PATH + 32];
		snprintf(sText, sizeof(sText), "%s could not be read", sSourceDirectory);
		SetError(pRun, sText, FileSystem::LastErrorText());
		return false;
	}
	return true;
}

//Writes the marker, a yaml file for this application in AppData: when it was installed, on which drive and the version.
static bool WriteMarker(INSTALLRUN *pRun, char cTarget)
{
	char sPath[APPLICATION_MAX_PATH];
	char sText[256];
	SystemDate Date;
	SystemTime Time;

	snprintf(sPath, sizeof(sPath), "%c:\\%s", cTarget, INSTALL_APPDATA_DIRECTORY);
	if(!MakeDirectory(pRun, sPath))
	{
		return false;
	}
	snprintf(sPath, sizeof(sPath), "%c:\\%s", cTarget, INSTALL_MARKER_DIRECTORY);
	if(!MakeDirectory(pRun, sPath))
	{
		return false;
	}

	GetDate(&Date);
	GetTime(&Time);
	const int iLength = snprintf(sText, sizeof(sText), "Installed: %04d-%02d-%02d %02d:%02d:%02d\r\nDrive: %c\r\nVersion: %s\r\n",
		Date.Year, Date.Month, Date.Date, Time.Hour, Time.Minute, Time.Second, cTarget, OS_VERSION);

	snprintf(sPath, sizeof(sPath), "%c:\\%s", cTarget, INSTALL_MARKER_FILE);
	File Marker(sPath, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE);
	const bool bMarked = Marker.IsOpen() && Marker.Write(sText, (uint)iLength) == (uint)iLength;
	Marker.Close();
	if(!bMarked)
	{
		SetError(pRun, "The installation could not be marked as done", FileSystem::LastErrorText());
	}
	return bMarked;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Reads a whole file that fits in the buffer. Returns its size, or 0 if it failed.
static uint ReadSmallFile(const char *sPath, byte *pBuffer)
{
	File Input(sPath, FILE_READ);
	if(!Input.IsOpen())
	{
		return 0;
	}

	uint uSize = 0;
	uint uBytes;
	while((uBytes = Input.Read(pBuffer + uSize, BOOT_BUFFER_SIZE - uSize)) != 0)
	{
		if(uBytes == FILE_ERROR || (uSize += uBytes) == BOOT_BUFFER_SIZE)
		{
			uSize = (uBytes == FILE_ERROR || Input.Read(pBuffer, 1) != 0) ? 0 : uSize;
			break;
		}
	}
	return uSize;
}

//Can this PC start from the disk? A PC with UEFI needs room on it that formatting leaves, but older versions of TediOS did not.
static bool HasBootRoom(INSTALLRUN *pRun, const char *sDisk)
{
	if(!IsUefi() || FileSystem::WriteBootCode(sDisk, NULL, 0, true) || FileSystem::LastError() != SFSERROR_DISK_FULL)
	{
		return true;
	}
	SetError(pRun, "This PC has UEFI, and the disk has no room for its boot loader. Format it first (at least 16 MB)", "");
	return false;
}

//Writes one of the boot loaders. A disk without the room for UEFI still starts with a BIOS, see HasBootRoom().
static bool InstallBoot(INSTALLRUN *pRun, char cSource, const char *sDisk, bool bUefi)
{
	char sSource[APPLICATION_MAX_PATH];
	snprintf(sSource, sizeof(sSource), "%c:\\%s", cSource, bUefi ? INSTALL_UEFI_FILE : INSTALL_BOOT_FILE);
	byte *pBuffer = (byte *)malloc(BOOT_BUFFER_SIZE);
	if(!pBuffer)
	{
		SetError(pRun, "There is not enough memory", "");
		return false;
	}
	const uint uSize = ReadSmallFile(sSource, pBuffer);
	if(!uSize)
	{
		free(pBuffer);
		char sText[APPLICATION_MAX_PATH + 32];
		snprintf(sText, sizeof(sText), "%s could not be read", sSource);
		SetError(pRun, sText, FileSystem::LastErrorText());
		return false;
	}
	const bool bWritten = FileSystem::WriteBootCode(sDisk, pBuffer, uSize, bUefi);
	free(pBuffer);
	if(bWritten || (bUefi && FileSystem::LastError() == SFSERROR_DISK_FULL))
	{
		return true;
	}
	SetError(pRun, "The boot loader could not be written", FileSystem::LastErrorText());
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Installer::IsInstalled(char cDisk)
{
	char sPath[32];
	SYSSFSDISKINFO Disk;
	SYSFILEINFO Info;

	snprintf(sPath, sizeof(sPath), "%c:\\", cDisk);
	if(cDisk == BOOT_DISK_LETTER || !FileSystem::GetDisk(sPath, &Disk))
	{
		return false;
	}
	snprintf(sPath, sizeof(sPath), "%c:\\%s", cDisk, INSTALL_KERNEL_FILE);
	if(!FileSystem::GetFileInfo(sPath, &Info))
	{
		return false;
	}
	snprintf(sPath, sizeof(sPath), "%c:\\%s", cDisk, INSTALL_MARKER_FILE);
	return FileSystem::GetFileInfo(sPath, &Info);
}

char Installer::FindInstalled(void)
{
	for(char cDisk = 'C'; cDisk <= 'Z'; cDisk++)
	{
		if(IsInstalled(cDisk))
		{
			return cDisk;
		}
	}
	return 0;
}

bool Installer::HasTediOS(char cDisk)
{
	char sPath[32];
	SYSFILEINFO Info;

	snprintf(sPath, sizeof(sPath), "%c:\\%s", cDisk, INSTALL_KERNEL_FILE);
	if(!FileSystem::GetFileInfo(sPath, &Info))
	{
		return false;
	}
	snprintf(sPath, sizeof(sPath), "%c:\\%s", cDisk, INSTALL_BOOT_FILE);
	if(!FileSystem::GetFileInfo(sPath, &Info))
	{
		return false;
	}
	snprintf(sPath, sizeof(sPath), "%c:\\%s", cDisk, INSTALL_UEFI_FILE);
	return FileSystem::GetFileInfo(sPath, &Info);
}

char Installer::FindSource(char cTarget)
{
	SYSSFSDISKINFO Disk;
	char sRoot[4] = "D:\\";
	sRoot[0] = CD_DISK_LETTER;

	//Without a CD drive, its letter can belong to a hard disk.
	if(cTarget != CD_DISK_LETTER && !FileSystem::GetDisk(sRoot, &Disk) && HasTediOS(CD_DISK_LETTER))
	{
		return CD_DISK_LETTER;
	}
	for(char cDisk = 'C'; cDisk <= 'Z'; cDisk++)
	{
		if(cDisk != cTarget && HasTediOS(cDisk))
		{
			return cDisk;
		}
	}
	return 0;
}

bool Installer::Install(char cSource, char cTarget, INSTALLPROGRESS pProgress, void *pUserData, char *sError, uint uErrorSize)
{
	INSTALLRUN Run;
	Run.pProgress = pProgress;
	Run.pUserData = pUserData;
	Run.uTotal = 0;
	Run.uDone = 0;
	Run.sError = sError;
	Run.uErrorSize = uErrorSize;
	SetError(&Run, "", "");

	char sDisk[4];
	char sSource[APPLICATION_MAX_PATH];
	char sTarget[APPLICATION_MAX_PATH];
	SYSSFSDISKINFO Disk;
	SYSFILEINFO Info;

	snprintf(sDisk, sizeof(sDisk), "%c:\\", cTarget);
	if(!FileSystem::GetDisk(sDisk, &Disk))
	{
		char sText[48];
		snprintf(sText, sizeof(sText), "%c: is not a formatted disk", cTarget);
		SetError(&Run, sText, "");
		return false;
	}
	if(cSource == cTarget || !HasTediOS(cSource))
	{
		SetError(&Run, "There is no disk to install from. Put the TediOS CD in the drive", "");
		return false;
	}

	//How much there is to copy, for the percent.
	snprintf(sSource, sizeof(sSource), "%c:\\%s", cSource, INSTALL_APPS_DIRECTORY);
	Run.uTotal += Measure(sSource, true);
	snprintf(sSource, sizeof(sSource), "%c:\\%s", cSource, INSTALL_SYSTEM_DIRECTORY);
	Run.uTotal += Measure(sSource, false);
	snprintf(sSource, sizeof(sSource), "%c:\\%s", cSource, INSTALL_APPDATA_DIRECTORY);
	Run.uTotal += Measure(sSource, false);
	snprintf(sSource, sizeof(sSource), "%c:\\%s", cSource, INSTALL_KERNEL_FILE);
	if(FileSystem::GetFileInfo(sSource, &Info))
	{
		Run.uTotal += Info.uSize;
	}

	if(!HasBootRoom(&Run, sDisk))
	{
		return false;
	}

	//The applications.
	snprintf(sSource, sizeof(sSource), "%c:\\%s", cSource, INSTALL_APPS_DIRECTORY);
	snprintf(sTarget, sizeof(sTarget), "%c:\\%s", cTarget, INSTALL_APPS_DIRECTORY);
	if(!MakeDirectory(&Run, sTarget) || !CopyApplications(&Run, sSource, sTarget))
	{
		return false;
	}

	//The system files, like the icons.
	snprintf(sSource, sizeof(sSource), "%c:\\%s", cSource, INSTALL_SYSTEM_DIRECTORY);
	snprintf(sTarget, sizeof(sTarget), "%c:\\%s", cTarget, INSTALL_SYSTEM_DIRECTORY);
	if(!CopyDirectory(&Run, sSource, sTarget, false))
	{
		return false;
	}

	//What applications start with. A CD from before there was AppData has none.
	snprintf(sSource, sizeof(sSource), "%c:\\%s", cSource, INSTALL_APPDATA_DIRECTORY);
	snprintf(sTarget, sizeof(sTarget), "%c:\\%s", cTarget, INSTALL_APPDATA_DIRECTORY);
	if(FileSystem::GetFileInfo(sSource, &Info) && !CopyDirectory(&Run, sSource, sTarget, true))
	{
		return false;
	}

	//The kernel.
	snprintf(sSource, sizeof(sSource), "%c:\\%s", cSource, INSTALL_KERNEL_FILE);
	snprintf(sTarget, sizeof(sTarget), "%c:\\%s", cTarget, INSTALL_KERNEL_FILE);
	if(!CopyOne(&Run, sSource, sTarget, Info.uSize, INSTALL_KERNEL_FILE))
	{
		return false;
	}

	//The boot loaders for a BIOS and for UEFI, so that the disk starts in any PC.
	Report(&Run, "Boot loader");
	if(!InstallBoot(&Run, cSource, sDisk, false) || !InstallBoot(&Run, cSource, sDisk, true))
	{
		return false;
	}

	//The marker, now that everything is there, and then everything on the disk itself.
	if(!WriteMarker(&Run, cTarget))
	{
		return false;
	}
	FileSystem::Sync(sDisk);
	if(pProgress)
	{
		pProgress(100, NULL, pUserData);
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
