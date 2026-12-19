////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _INSTALL_ENTRY_CPP_
#define _INSTALL_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Installs TediOS on a disk, so that the PC can start from it: "Install [disk]", the default is C:.
        - The programs go to the folder Apps of the disk, which is created if needed. The shell is one of them.
        - The folder System, with everything in it like the icons, goes to System of the disk. Only its AUTOEXEC.BAT and
          Associations.yaml stay as they are if they are there: those are the user's.
        - The folder AppData, with what programs start with like the shortcuts of Desktop, goes to AppData of the disk.
          Only the files that are not there yet: the others are the user's now.
        - The kernel goes to \KERNEL.BIN.
        - The boot loader, boot\DISKBOOT.BIN, goes to the space that the disk reserves for it. This is done last, so the
          disk only starts TediOS when everything is there.
    Everything comes from the TediOS CD if it is in the drive, and otherwise from another disk that has TediOS, like the
        USB stick that it started from. Other files with the same name are replaced, so it can also be used to update
        TediOS.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/Program/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define COPY_BUFFER_SIZE	32768	//Also the largest boot loader, the space that a disk reserves for it.
#define DEFAULT_DISK		'C'
#define APPS_FOLDER			"Apps"
#define SYSTEM_FOLDER		"System"
#define APPDATA_FOLDER		"AppData"
#define STARTUP_FILE		"AUTOEXEC.BAT"	//In SYSTEM_FOLDER, see the shell.
#define ASSOCIATIONS_FILE	"Associations.yaml"	//In SYSTEM_FOLDER, see FileAssociations.h.
#define KERNEL_FILE			"KERNEL.BIN"
#define BOOT_FILE			"boot\\DISKBOOT.BIN"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool IsProgram(const SYSFILEINFO *pInfo)
{
	const int iExtension = LastIndexOf(pInfo->sName, '.');
	return !(pInfo->uAttributes & FILEATTRIB_FOLDER)
		&& iExtension > 0 && strcmpi(pInfo->sName + iExtension, PROGRAM_EXTENSION) == 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Does the disk have TediOS: the kernel and the boot loader?
static bool HasTediOS(char cDisk)
{
	char sPath[32];
	SYSFILEINFO Info;

	snprintf(sPath, sizeof(sPath), "%c:\\%s", cDisk, KERNEL_FILE);
	if(!FileSystem::GetFileInfo(sPath, &Info))
	{
		return false;
	}
	snprintf(sPath, sizeof(sPath), "%c:\\%s", cDisk, BOOT_FILE);
	return FileSystem::GetFileInfo(sPath, &Info);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Where TediOS comes from: the CD if it is in the drive, otherwise the first other disk that has it. 0 if there is none.
static char FindSource(char cTarget)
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

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool CopyFile(const char *sSource, const char *sTarget, byte *pBuffer)
{
	File Source(sSource, FILE_READ);
	if(!Source.IsOpen())
	{
		return false;
	}

	File Target(sTarget, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE);
	bool bResult = Target.IsOpen();
	uint uBytes;

	while(bResult && (uBytes = Source.Read(pBuffer, COPY_BUFFER_SIZE)) != 0)
	{
		bResult = (uBytes != FILE_ERROR && Target.Write(pBuffer, uBytes) == uBytes);
	}
	return bResult;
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
	while((uBytes = Input.Read(pBuffer + uSize, COPY_BUFFER_SIZE - uSize)) != 0)
	{
		if(uBytes == FILE_ERROR || (uSize += uBytes) == COPY_BUFFER_SIZE)
		{
			uSize = (uBytes == FILE_ERROR || Input.Read(pBuffer, 1) != 0) ? 0 : uSize;
			break;
		}
	}
	return uSize;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Creates the folder if it does not exist. Its parent must exist.
static bool MakeFolder(const char *sFolder)
{
	SYSFILEINFO Info;
	if(FileSystem::GetFileInfo(sFolder, &Info))
	{
		return (Info.uAttributes & FILEATTRIB_FOLDER) != 0;
	}
	return FileSystem::CreateFolder(sFolder);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Copies all programs. Returns false if it failed.
static bool CopyPrograms(const char *sSourceFolder, const char *sTargetFolder, byte *pBuffer)
{
	char sSource[PROGRAM_MAX_PATH];
	char sTarget[PROGRAM_MAX_PATH];
	SYSFILEINFO Info;
	uint uPosition = 0;
	uint uFiles = 0;
	uint uCount;

	while((uCount = FileSystem::ReadFolder(sSourceFolder, &uPosition, &Info, 1)) == 1)
	{
		if(!IsProgram(&Info))
		{
			continue;
		}

		snprintf(sSource, sizeof(sSource), "%s\\%s", sSourceFolder, Info.sName);
		snprintf(sTarget, sizeof(sTarget), "%s\\%s", sTargetFolder, Info.sName);
		printf("%s\n", Info.sName);

		if(!CopyFile(sSource, sTarget, pBuffer))
		{
			printf("Failed: %s\n", FileSystem::LastErrorText());
			return false;
		}
		uFiles++;
	}

	if(uCount == FILE_ERROR)
	{
		printf("Failed: %s\n", FileSystem::LastErrorText());
		return false;
	}
	printf("Installed %u programs in %s\n", uFiles, sTargetFolder);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Copies a folder with all files and folders in it. The target folder is created if needed. Counts the files.
//bKeep: files that are there already stay as they are. STARTUP_FILE and ASSOCIATIONS_FILE always do.
static bool CopyFolder(const char *sSourceFolder, const char *sTargetFolder, byte *pBuffer, uint *pFiles, bool bKeep)
{
	SYSFILEINFO Existing;
	char sSource[PROGRAM_MAX_PATH];
	char sTarget[PROGRAM_MAX_PATH];
	SYSFILEINFO Info;
	uint uPosition = 0;
	uint uCount;

	if(!MakeFolder(sTargetFolder))
	{
		printf("%s could not be created: %s\n", sTargetFolder, FileSystem::LastErrorText());
		return false;
	}

	while((uCount = FileSystem::ReadFolder(sSourceFolder, &uPosition, &Info, 1)) == 1)
	{
		snprintf(sSource, sizeof(sSource), "%s\\%s", sSourceFolder, Info.sName);
		snprintf(sTarget, sizeof(sTarget), "%s\\%s", sTargetFolder, Info.sName);

		if(Info.uAttributes & FILEATTRIB_FOLDER)
		{
			if(!CopyFolder(sSource, sTarget, pBuffer, pFiles, bKeep))
			{
				return false;
			}
		}
		else if((bKeep || strcmpi(Info.sName, STARTUP_FILE) == 0 || strcmpi(Info.sName, ASSOCIATIONS_FILE) == 0)
			&& FileSystem::GetFileInfo(sTarget, &Existing))
		{
			continue;
		}
		else if(CopyFile(sSource, sTarget, pBuffer))
		{
			(*pFiles)++;
		}
		else {
			printf("%s could not be copied: %s\n", sSource, FileSystem::LastErrorText());
			return false;
		}
	}

	if(uCount == FILE_ERROR)
	{
		printf("%s could not be read: %s\n", sSourceFolder, FileSystem::LastErrorText());
		return false;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool Install(char cTarget, byte *pBuffer)
{
	char sDisk[4];
	char sSource[PROGRAM_MAX_PATH];
	char sTarget[PROGRAM_MAX_PATH];
	SYSSFSDISKINFO Disk;

	snprintf(sDisk, sizeof(sDisk), "%c:\\", cTarget);
	if(!FileSystem::GetDisk(sDisk, &Disk))
	{
		printf("\n%c: is not a formatted disk. A new disk must first be formatted with DiskMan.\n", cTarget);
		return false;
	}

	const char cSource = FindSource(cTarget);
	if(!cSource && HasTediOS(cTarget))
	{
		printf("\n%c: is the disk with TediOS, it can not be installed on itself. Name another disk, like Install D:\n", cTarget);
		return false;
	}
	if(!cSource)
	{
		printf("\nThere is no other disk with TediOS. Put the TediOS CD in the drive.\n");
		return false;
	}
	printf("\nInstalling from %c: on %c:\n", cSource, cTarget);

	//The programs.
	snprintf(sSource, sizeof(sSource), "%c:\\%s", cSource, APPS_FOLDER);
	snprintf(sTarget, sizeof(sTarget), "%c:\\%s", cTarget, APPS_FOLDER);
	if(!MakeFolder(sTarget))
	{
		printf("%s could not be created: %s\n", sTarget, FileSystem::LastErrorText());
		return false;
	}
	if(!CopyPrograms(sSource, sTarget, pBuffer))
	{
		return false;
	}

	//The system files, like the icons.
	uint uFiles = 0;
	snprintf(sSource, sizeof(sSource), "%c:\\%s", cSource, SYSTEM_FOLDER);
	snprintf(sTarget, sizeof(sTarget), "%c:\\%s", cTarget, SYSTEM_FOLDER);
	printf("Copying %s...\n", sSource);
	if(!CopyFolder(sSource, sTarget, pBuffer, &uFiles, false))
	{
		return false;
	}
	printf("Installed %u files in %s\n", uFiles, sTarget);

	//What programs start with. A CD from before there was AppData has none.
	SYSFILEINFO Info;
	uFiles = 0;
	snprintf(sSource, sizeof(sSource), "%c:\\%s", cSource, APPDATA_FOLDER);
	snprintf(sTarget, sizeof(sTarget), "%c:\\%s", cTarget, APPDATA_FOLDER);
	if(FileSystem::GetFileInfo(sSource, &Info))
	{
		printf("Copying %s...\n", sSource);
		if(!CopyFolder(sSource, sTarget, pBuffer, &uFiles, true))
		{
			return false;
		}
		printf("Installed %u new files in %s\n", uFiles, sTarget);
	}

	//The kernel.
	snprintf(sSource, sizeof(sSource), "%c:\\%s", cSource, KERNEL_FILE);
	snprintf(sTarget, sizeof(sTarget), "%c:\\%s", cTarget, KERNEL_FILE);
	if(!CopyFile(sSource, sTarget, pBuffer))
	{
		printf("%s could not be copied: %s. Put the TediOS CD in the drive.\n", sSource, FileSystem::LastErrorText());
		return false;
	}

	//The boot loader.
	snprintf(sSource, sizeof(sSource), "%c:\\%s", cSource, BOOT_FILE);
	const uint uSize = ReadSmallFile(sSource, pBuffer);
	if(!uSize)
	{
		printf("%s could not be read: %s. Put the TediOS CD in the drive.\n", sSource, FileSystem::LastErrorText());
		return false;
	}
	if(!FileSystem::WriteBootCode(sDisk, pBuffer, uSize))
	{
		printf("The boot loader could not be written: %s\n", FileSystem::LastErrorText());
		return false;
	}

	printf("%c: now starts TediOS.\n", cTarget);
	if(cTarget != DEFAULT_DISK)
	{
		printf("Type \"path %c:\\%s;%%PATH%%\" to start its programs from any folder.\n", cTarget, APPS_FOLDER);
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ProgramMain(void)
{
	char sArgument[PROGRAM_MAX_ARGUMENTS + 1];
	strcpy(sArgument, GetArguments());
	Trim(sArgument);

	//"C", "C:" or "C:\".
	char cTarget = DEFAULT_DISK;
	if(sArgument[0])
	{
		cTarget = ToUpper(sArgument[0]);
		const char *sRest = sArgument + 1;
		if(*sRest == ':')
		{
			sRest++;
		}
		if(*sRest == '\\')
		{
			sRest++;
		}
		if(cTarget < 'A' || cTarget > 'Z' || *sRest)
		{
			printf("\nUse a disk letter, like Install C:\n");
			return 1;
		}
	}

	byte *pBuffer = (byte *)malloc(COPY_BUFFER_SIZE);
	if(!pBuffer)
	{
		return 1;
	}
	const bool bResult = Install(cTarget, pBuffer);
	free(pBuffer);
	return bResult ? 0 : 1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
