////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Files by their path, and directories. A path can have / or \, be relative to the current directory, and start with a drive.
    "/tmp" is AppData\<application>\Temp on the disk of the application, which is made when it is used. tmpfile(), tmpnam() and much code from
        others use that directory.
    There are no users and no links: what is about those works as if everything belongs to the one user.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Platform.h"
#include <dirent.h>
#include <libgen.h>
#include <stdio.h>
#include <utime.h>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TEMP_DIRECTORY		"/tmp"
#define READ_ENTRIES		32

static mode_t giMask = S_IWGRP | S_IWOTH;

static bool IsSeparator(char c)
{
	return c == '/' || c == '\\';
}

//AppData\<application>\Temp, and what follows "/tmp" in the path. False if it is too long.
static bool GetTempPath(const char *sRest, char *sOut)
{
	const char *sApplication = GetApplicationPath();
	const char *sName = strrchr(sApplication, '\\');
	sName = sName ? sName + 1 : sApplication;
	const char *sEnd = strrchr(sName, '.');
	const int iLength = sEnd ? (int)(sEnd - sName) : (int)strlen(sName);
	char sApp[FILE_MAX_NAME];
	sniprintf(sApp, sizeof(sApp), "%.*s", iLength, sName);

	char sDirectory[APPLICATION_MAX_PATH];
	SYSFILEINFO Info;
	AppSettings::GetPath(sApp, "Temp", sDirectory);
	if(!FileSystem::GetFileInfo(sDirectory, &Info))
	{
		//Each part that is not there yet. When it can not be made, like on a CD, whoever uses the path gets the error.
		for(char *sPart = strchr(sDirectory, '\\'); sPart && (sPart = strchr(sPart + 1, '\\')) != NULL; )
		{
			*sPart = '\0';
			FileSystem::CreateDirectory(sDirectory);
			*sPart = '\\';
		}
		FileSystem::CreateDirectory(sDirectory);
	}
	char sPath[APPLICATION_MAX_PATH * 2];
	const int iPath = sniprintf(sPath, sizeof(sPath), "%s%s", sDirectory, sRest);
	return iPath < (int)sizeof(sPath) && FullPath(sPath, sOut);
}

bool Newlib::GetPath(const char *sPath, char *sOut)
{
	const size_t uTemp = sizeof(TEMP_DIRECTORY) - 1;
	if(!sPath || !*sPath)
	{
		Fail(ENOENT);
		return false;
	}
	const bool bTemp = IsSeparator(sPath[0]) && strncmp(sPath + 1, &TEMP_DIRECTORY[1], uTemp - 1) == 0 && (!sPath[uTemp] || IsSeparator(sPath[uTemp]));
	if(bTemp ? !GetTempPath(sPath + uTemp, sOut) : !FullPath(sPath, sOut))
	{
		Fail(ENAMETOOLONG);
		return false;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A number for the file. TediOS has none, so it comes from the path: the same file has the same one, and two files nearly always have another.
static ino_t GetNumber(const char *sFullPath)
{
	ui64 uHash = 0xCBF29CE484222325ull;
	for(; *sFullPath; sFullPath++)
	{
		const char c = (*sFullPath >= 'a' && *sFullPath <= 'z') ? *sFullPath - 'a' + 'A' : *sFullPath;
		uHash = (uHash ^ (uchar)c) * 0x100000001B3ull;
	}
	const ino_t iNumber = (ino_t)(uHash ^ (uHash >> 32));
	return iNumber ? iNumber : 1;
}

void Newlib::FillStat(const char *sFullPath, const SYSFILEINFO *pInfo, struct stat *pOut)
{
	const bool bDirectory = (pInfo->uAttributes & FILEATTRIB_DIRECTORY) != 0;
	const char *sExtension = strrchr(sFullPath, '.');
	const bool bApplication = sExtension && strcasecmp(sExtension, APPLICATION_EXTENSION) == 0;
	memset(pOut, 0, sizeof(*pOut));
	pOut->st_dev = sFullPath[0];
	pOut->st_ino = GetNumber(sFullPath);
	pOut->st_mode = (bDirectory ? S_IFDIR : S_IFREG) | S_IRUSR | S_IRGRP | S_IROTH;
	pOut->st_mode |= (pInfo->uAttributes & FILEATTRIB_READONLY) ? 0 : S_IWUSR;
	pOut->st_mode |= (bDirectory || bApplication) ? (S_IXUSR | S_IXGRP | S_IXOTH) : 0;
	pOut->st_nlink = 1;
	pOut->st_size = pInfo->uSize;
	pOut->st_blksize = 4096;
	pOut->st_blocks = (pInfo->uSize + 511) / 512;
	pOut->st_mtim.tv_sec = ToUtc(&pInfo->Modified);
	pOut->st_atim = pOut->st_mtim;
	pOut->st_ctim = pOut->st_mtim;
}

extern "C" int stat(const char *__restrict sPath, struct stat *__restrict pOut)
{
	char sFullPath[APPLICATION_MAX_PATH];
	SYSFILEINFO Info;
	if(!Newlib::GetPath(sPath, sFullPath))
	{
		return -1;
	}
	if(!FileSystem::GetFileInfo(sFullPath, &Info))
	{
		return Newlib::FailFile();
	}
	//"File.txt/" is not a file.
	if(IsSeparator(sPath[strlen(sPath) - 1]) && !(Info.uAttributes & FILEATTRIB_DIRECTORY))
	{
		return Newlib::Fail(ENOTDIR);
	}
	Newlib::FillStat(sFullPath, &Info, pOut);
	return 0;
}

int lstat(const char *__restrict sPath, struct stat *__restrict pOut)
{
	return stat(sPath, pOut);
}

int access(const char *sPath, int iMode)
{
	struct stat Info;
	if(stat(sPath, &Info) != 0)
	{
		return -1;
	}
	if((iMode & W_OK) && !(Info.st_mode & S_IWUSR))
	{
		return Newlib::Fail(EACCES);
	}
	if((iMode & X_OK) && !(Info.st_mode & S_IXUSR))
	{
		return Newlib::Fail(EACCES);
	}
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//TediOS can not change if a file is read-only, and an application needs no permission to run. So this only fails if the file is not there, or if it
//	should become read-only.
int chmod(const char *sPath, mode_t iMode)
{
	struct stat Info;
	if(stat(sPath, &Info) != 0)
	{
		return -1;
	}
	return ((iMode ^ Info.st_mode) & S_IWUSR) ? Newlib::Fail(EPERM) : 0;
}

int fchmod(int iFile, mode_t iMode)
{
	struct stat Info;
	if(fstat(iFile, &Info) != 0)
	{
		return -1;
	}
	return ((iMode ^ Info.st_mode) & S_IWUSR) ? Newlib::Fail(EPERM) : 0;
}

mode_t umask(mode_t iMask)
{
	const mode_t iOld = giMask;
	giMask = iMask & (S_IRWXU | S_IRWXG | S_IRWXO);
	return iOld;
}

//There are no links to read.
//TediOS has no links. This is the error of POSIX for that.
int link(const char *, const char *)
{
	return Newlib::Fail(EPERM);
}

int symlink(const char *, const char *)
{
	return Newlib::Fail(EPERM);
}

ssize_t readlink(const char *__restrict sPath, char *__restrict, size_t)
{
	struct stat Info;
	return (stat(sPath, &Info) == 0) ? Newlib::Fail(EINVAL) : -1;
}

//These two are here because those of newlib only know /.
//The part of a path after the last separator. It changes the path if that ends with separators.
char *basename(char *sPath)
{
	if(!sPath || !*sPath)
	{
		return (char *)".";
	}
	char *sEnd = sPath + strlen(sPath);
	while(sEnd > sPath + 1 && IsSeparator(sEnd[-1]))
	{
		*--sEnd = '\0';
	}
	char *sName = sEnd;
	while(sName > sPath && !IsSeparator(sName[-1]))
	{
		sName--;
	}
	return *sName ? sName : sPath; //Only a separator is its own name.
}

//The part before it, without the separator, unless that is the root of a disk. Always changes the path.
char *dirname(char *sPath)
{
	if(!sPath || !*sPath)
	{
		return (char *)".";
	}
	char *sName = basename(sPath);
	const size_t uRoot = (sPath[1] == ':') ? 2 : 0;	//"C:"
	while(sName > sPath + uRoot && IsSeparator(sName[-1]))
	{
		sName--;
	}
	if(sName == sPath)
	{
		if(!IsSeparator(*sPath))
		{
			return (char *)".";
		}
		sName++;
	}
	else if(sName == sPath + uRoot && IsSeparator(*sName))
	{
		sName++;
	}
	*sName = '\0';
	return sPath;
}

//The file must be closed.
int utime(const char *sPath, const struct utimbuf *pTimes)
{
	char sFullPath[APPLICATION_MAX_PATH];
	SYSFILETIME Time;
	if(!Newlib::GetPath(sPath, sFullPath))
	{
		return -1;
	}
	Newlib::ToFileTime(pTimes ? pTimes->modtime : time(NULL), &Time);
	return FileSystem::SetFileTime(sFullPath, &Time) ? 0 : Newlib::FailFile();
}

int utimes(const char *sPath, const struct timeval *pTimes)
{
	struct utimbuf Times;
	if(!pTimes)
	{
		return utime(sPath, NULL);
	}
	Times.actime = pTimes[0].tv_sec;
	Times.modtime = pTimes[1].tv_sec;
	return utime(sPath, &Times);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int unlink(const char *sPath)
{
	char sFullPath[APPLICATION_MAX_PATH];
	if(!Newlib::GetPath(sPath, sFullPath))
	{
		return -1;
	}
	if(FileSystem::DeleteFile(sFullPath))
	{
		return 0;
	}
	if(FileSystem::LastError() == SFSERROR_IN_USE && Newlib::DeleteWhenClosed(sFullPath))
	{
		return 0;
	}
	return (FileSystem::LastError() == SFSERROR_IS_DIRECTORY) ? Newlib::Fail(EPERM) : Newlib::FailFile();
}

//rename() uses this. A file that has the new name goes, and so does an empty directory for a directory.
extern "C" int _rename(const char *sFrom, const char *sTo)
{
	char sFullFrom[APPLICATION_MAX_PATH];
	char sFullTo[APPLICATION_MAX_PATH];
	SYSFILEINFO From;
	SYSFILEINFO To;
	if(!Newlib::GetPath(sFrom, sFullFrom) || !Newlib::GetPath(sTo, sFullTo))
	{
		return -1;
	}
	if(!FileSystem::GetFileInfo(sFullFrom, &From))
	{
		return Newlib::FailFile();
	}
	if(strcmp(sFullFrom, sFullTo) == 0 || FileSystem::Rename(sFullFrom, sFullTo))
	{
		return 0;
	}
	if(FileSystem::LastError() != SFSERROR_EXISTS || !FileSystem::GetFileInfo(sFullTo, &To))
	{
		return Newlib::FailFile();
	}
	const bool bDirectory = (From.uAttributes & FILEATTRIB_DIRECTORY) != 0;
	if(bDirectory != ((To.uAttributes & FILEATTRIB_DIRECTORY) != 0))
	{
		return Newlib::Fail(bDirectory ? ENOTDIR : EISDIR);
	}
	if(bDirectory)
	{
		return (FileSystem::DeleteDirectory(sFullTo) && FileSystem::Rename(sFullFrom, sFullTo)) ? 0 : Newlib::FailFile();
	}
	return FileSystem::Replace(sFullFrom, sFullTo) ? 0 : Newlib::FailFile();
}

extern "C" int mkdir(const char *sPath, mode_t)
{
	char sFullPath[APPLICATION_MAX_PATH];
	if(!Newlib::GetPath(sPath, sFullPath))
	{
		return -1;
	}
	return FileSystem::CreateDirectory(sFullPath) ? 0 : Newlib::FailFile();
}

int rmdir(const char *sPath)
{
	char sFullPath[APPLICATION_MAX_PATH];
	if(!Newlib::GetPath(sPath, sFullPath))
	{
		return -1;
	}
	return FileSystem::DeleteDirectory(sFullPath) ? 0 : Newlib::FailFile();
}

//Deletes a file or an empty directory.
int remove(const char *sPath)
{
	struct stat Info;
	if(stat(sPath, &Info) != 0)
	{
		return -1;
	}
	return S_ISDIR(Info.st_mode) ? rmdir(sPath) : unlink(sPath);
}

//tmpfile() of newlib uses this one.
extern "C" int _remove_r(struct _reent *, const char *sPath)
{
	return remove(sPath);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int chdir(const char *sPath)
{
	char sFullPath[APPLICATION_MAX_PATH];
	struct stat Info;
	if(stat(sPath, &Info) != 0 || !Newlib::GetPath(sPath, sFullPath))
	{
		return -1;
	}
	if(!S_ISDIR(Info.st_mode))
	{
		return Newlib::Fail(ENOTDIR);
	}
	return SetCurrentDirectory(sFullPath) ? 0 : Newlib::FailFile();
}

//Copies the path, or allocates memory for it if sOut is NULL.
static char *ReturnPath(const char *sPath, char *sOut, size_t uSize)
{
	if(!sOut)
	{
		return strdup(sPath);
	}
	if(strlen(sPath) >= uSize)
	{
		errno = uSize ? ERANGE : EINVAL;
		return NULL;
	}
	return strcpy(sOut, sPath);
}

char *getcwd(char *sOut, size_t uSize)
{
	char sPath[APPLICATION_MAX_PATH];
	return Newlib::GetPath(".", sPath) ? ReturnPath(sPath, sOut, uSize) : NULL;
}

//Limits for a path. -1 without an error is "no limit", and with EINVAL "not known".
long pathconf(const char *sPath, int iName)
{
	struct stat Info;
	if(stat(sPath, &Info) != 0)
	{
		return -1;
	}
	switch(iName)
	{
	case _PC_PATH_MAX:
		return APPLICATION_MAX_PATH;
	case _PC_NAME_MAX:
		return FILE_MAX_NAME - 1;
	case _PC_LINK_MAX:
		return 1;
	case _PC_NO_TRUNC:
		return 1;
	default:
		return Newlib::Fail(EINVAL);
	}
}

extern "C" char *realpath(const char *__restrict sPath, char *__restrict sOut)
{
	char sFullPath[APPLICATION_MAX_PATH];
	struct stat Info;
	if(stat(sPath, &Info) != 0 || !Newlib::GetPath(sPath, sFullPath))
	{
		return NULL;
	}
	return ReturnPath(sFullPath, sOut, PATH_MAX);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

struct __TediOS_Directory {
	char sPath[APPLICATION_MAX_PATH];
	uint uPosition;			//For the kernel: after the entries that were read.
	SYSFILEINFO Entries[READ_ENTRIES];
	uint uCount;
	uint uNext;				//In Entries.
	long iPlace;			//For telldir().
	struct dirent Result;
};

DIR *opendir(const char *sPath)
{
	struct stat Info;
	if(stat(sPath, &Info) != 0)
	{
		return NULL;
	}
	if(!S_ISDIR(Info.st_mode))
	{
		errno = ENOTDIR;
		return NULL;
	}
	DIR *pDirectory = (DIR *)calloc(1, sizeof(DIR));
	if(pDirectory && !Newlib::GetPath(sPath, pDirectory->sPath))
	{
		free(pDirectory);
		return NULL;
	}
	return pDirectory;
}

struct dirent *readdir(DIR *pDirectory)
{
	if(pDirectory->uNext == pDirectory->uCount)
	{
		pDirectory->uNext = 0;
		pDirectory->uCount = FileSystem::ReadDirectory(pDirectory->sPath, &pDirectory->uPosition, pDirectory->Entries, READ_ENTRIES);
		if(pDirectory->uCount == FILE_ERROR)
		{
			pDirectory->uCount = 0;
			Newlib::FailFile();
		}
		if(!pDirectory->uCount)
		{
			return NULL;
		}
	}
	const SYSFILEINFO *pEntry = &pDirectory->Entries[pDirectory->uNext++];
	pDirectory->iPlace++;

	char sFullPath[APPLICATION_MAX_PATH + FILE_MAX_NAME];
	const size_t uLength = strlen(pDirectory->sPath);
	siprintf(sFullPath, "%s%s%s", pDirectory->sPath, (pDirectory->sPath[uLength - 1] == '\\') ? "" : "\\", pEntry->sName);
	pDirectory->Result.d_ino = GetNumber(sFullPath);
	pDirectory->Result.d_type = (pEntry->uAttributes & FILEATTRIB_DIRECTORY) ? DT_DIR : DT_REG;
	strcpy(pDirectory->Result.d_name, pEntry->sName);
	return &pDirectory->Result;
}

int readdir_r(DIR *__restrict pDirectory, struct dirent *__restrict pEntry, struct dirent **__restrict ppResult)
{
	const int iOld = errno;
	errno = 0;
	const struct dirent *pNext = readdir(pDirectory);
	const int iError = errno;
	errno = iOld;
	if(pNext)
	{
		*pEntry = *pNext;
	}
	*ppResult = pNext ? pEntry : NULL;
	return pNext ? 0 : iError;
}

void rewinddir(DIR *pDirectory)
{
	pDirectory->uPosition = 0;
	pDirectory->uCount = 0;
	pDirectory->uNext = 0;
	pDirectory->iPlace = 0;
}

long telldir(DIR *pDirectory)
{
	return pDirectory->iPlace;
}

void seekdir(DIR *pDirectory, long iPlace)
{
	rewinddir(pDirectory);
	while(pDirectory->iPlace < iPlace && readdir(pDirectory));
}

int closedir(DIR *pDirectory)
{
	free(pDirectory);
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int alphasort(const struct dirent **pA, const struct dirent **pB)
{
	return strcoll((*pA)->d_name, (*pB)->d_name);
}

//All entries that Select() wants, sorted. The caller frees each of them, and the list.
int scandir(const char *sPath, struct dirent ***pppList, int (*Select)(const struct dirent *),
	int (*Compare)(const struct dirent **, const struct dirent **))
{
	DIR *pDirectory = opendir(sPath);
	if(!pDirectory)
	{
		return -1;
	}
	struct dirent **ppList = NULL;
	int iCount = 0;
	int iSize = 0;
	bool bFailed = false;
	const struct dirent *pEntry;
	while(!bFailed && (pEntry = readdir(pDirectory)) != NULL)
	{
		if(Select && !Select(pEntry))
		{
			continue;
		}
		if(iCount == iSize)
		{
			struct dirent **ppMore = (struct dirent **)realloc(ppList, (iSize * 2 + 16) * sizeof(*ppList));
			if(!ppMore)
			{
				bFailed = true;
				break;
			}
			ppList = ppMore;
			iSize = iSize * 2 + 16;
		}
		struct dirent *pCopy = (struct dirent *)malloc(sizeof(struct dirent));
		if(!pCopy)
		{
			bFailed = true;
			break;
		}
		*pCopy = *pEntry;
		ppList[iCount++] = pCopy;
	}
	closedir(pDirectory);
	if(bFailed)
	{
		while(iCount > 0)
		{
			free(ppList[--iCount]);
		}
		free(ppList);
		return Newlib::Fail(ENOMEM);
	}
	if(iCount > 1 && Compare)
	{
		qsort(ppList, iCount, sizeof(*ppList), (int (*)(const void *, const void *))Compare);
	}
	*pppList = ppList;
	return iCount;
}
