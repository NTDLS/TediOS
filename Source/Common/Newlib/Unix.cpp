////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What applications from Unix ask the system for: files as memory, the size of a disk and of the console, limits, and its name. The headers are in
        Include, newlib has none of them.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Platform.h"
#include <stdarg.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/statvfs.h>
#include <sys/utsname.h>
#include "../Application/API/Console.h"

void *AllocateAligned(size_t uAlignment, size_t uBytes);	//Heap.h

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

struct MAPPING {
	void *pMemory;
	size_t uBytes;
	int iFile;				//-1 if nothing has to be written.
	off_t iPosition;
	MAPPING *pNext;
};

static MAPPING *gMappings;
static Mutex gMappingsLock;

//The part of the file that was mapped. The file does not get larger from it.
static int WriteMapping(const MAPPING *pMapping)
{
	struct stat Info;
	if(pMapping->iFile < 0)
	{
		return 0;
	}
	if(fstat(pMapping->iFile, &Info) != 0)
	{
		return -1;
	}
	size_t uDone = 0;
	size_t uBytes = pMapping->uBytes;
	if(pMapping->iPosition + (off_t)uBytes > Info.st_size)
	{
		uBytes = (Info.st_size > pMapping->iPosition) ? Info.st_size - pMapping->iPosition : 0;
	}
	while(uDone < uBytes)
	{
		const ssize_t iWritten = pwrite(pMapping->iFile, (const char *)pMapping->pMemory + uDone, uBytes - uDone, pMapping->iPosition + uDone);
		if(iWritten <= 0)
		{
			return -1;
		}
		uDone += iWritten;
	}
	return 0;
}

//All of it is read here. Changes that others make to the file later are not seen, which POSIX leaves open for MAP_PRIVATE.
void *mmap(void *, size_t uBytes, int iProtection, int iFlags, int iFile, off_t iPosition)
{
	if(!uBytes || iPosition < 0 || iPosition % MEMORY_PAGE_SIZE)
	{
		errno = EINVAL;
		return MAP_FAILED;
	}
	if((iFlags & MAP_FIXED) || (iProtection & PROT_EXEC))
	{
		errno = ENOTSUP;
		return MAP_FAILED;
	}
	MAPPING *pMapping = (MAPPING *)calloc(1, sizeof(MAPPING));
	char *pMemory = pMapping ? (char *)AllocateAligned(MEMORY_PAGE_SIZE, uBytes) : NULL;
	if(!pMemory)
	{
		free(pMapping);
		errno = ENOMEM;
		return MAP_FAILED;
	}
	size_t uDone = 0;
	pMapping->iFile = -1;
	if(!(iFlags & MAP_ANONYMOUS))
	{
		while(uDone < uBytes)
		{
			const ssize_t iRead = pread(iFile, pMemory + uDone, uBytes - uDone, iPosition + uDone);
			if(iRead < 0)
			{
				const int iError = errno;
				free(pMemory);
				free(pMapping);
				errno = iError;
				return MAP_FAILED;
			}
			if(!iRead)
			{
				break; //After the end of the file there are zeros.
			}
			uDone += iRead;
		}
		if((iFlags & MAP_SHARED) && (iProtection & PROT_WRITE))
		{
			pMapping->iFile = dup(iFile); //The application may close its own.
		}
	}
	memset(pMemory + uDone, 0, uBytes - uDone);
	pMapping->pMemory = pMemory;
	pMapping->uBytes = uBytes;
	pMapping->iPosition = iPosition;
	MutexGuard Guard(&gMappingsLock);
	pMapping->pNext = gMappings;
	gMappings = pMapping;
	return pMemory;
}

//Only all of it at once.
int munmap(void *pMemory, size_t)
{
	gMappingsLock.Lock();
	MAPPING **ppLink = &gMappings;
	while(*ppLink && (*ppLink)->pMemory != pMemory)
	{
		ppLink = &(*ppLink)->pNext;
	}
	MAPPING *pMapping = *ppLink;
	if(pMapping)
	{
		*ppLink = pMapping->pNext;
	}
	gMappingsLock.Unlock();
	if(!pMapping)
	{
		return Newlib::Fail(EINVAL);
	}
	const int iResult = WriteMapping(pMapping);
	if(pMapping->iFile >= 0)
	{
		close(pMapping->iFile);
	}
	free(pMapping->pMemory);
	free(pMapping);
	return iResult;
}

int msync(void *pMemory, size_t, int)
{
	MutexGuard Guard(&gMappingsLock);
	for(const MAPPING *pMapping = gMappings; pMapping; pMapping = pMapping->pNext)
	{
		if(pMemory >= pMapping->pMemory && (char *)pMemory < (char *)pMapping->pMemory + pMapping->uBytes)
		{
			return WriteMapping(pMapping);
		}
	}
	return Newlib::Fail(ENOMEM);
}

//All memory of a process can be read and written, and none of it executed but the application itself.
int mprotect(void *, size_t, int iProtection)
{
	return (iProtection & PROT_EXEC) ? Newlib::Fail(ENOTSUP) : 0;
}

int posix_madvise(void *, size_t, int)
{
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static int GetDiskOf(const char *sFullPath, struct statvfs *pOut)
{
	SYSSFSDISKINFO Disk;
	ui64 uFree;
	if(!FileSystem::GetDisk(sFullPath, &Disk) || !FileSystem::GetFreeSpace(sFullPath, &uFree))
	{
		return Newlib::FailFile();
	}
	memset(pOut, 0, sizeof(*pOut));
	pOut->f_bsize = MEMORY_PAGE_SIZE;
	pOut->f_frsize = 512;
	pOut->f_blocks = Disk.uCapacity / 512;
	pOut->f_bfree = uFree / 512;
	pOut->f_bavail = pOut->f_bfree;
	pOut->f_fsid = Disk.cIdentifier;
	pOut->f_namemax = NAME_MAX;
	return 0;
}

int statvfs(const char *__restrict sPath, struct statvfs *__restrict pOut)
{
	char sFullPath[APPLICATION_MAX_PATH];
	struct stat Info;
	if(!Newlib::GetPath(sPath, sFullPath) || stat(sPath, &Info) != 0)
	{
		return -1;
	}
	return GetDiskOf(sFullPath, pOut);
}

//The number of the disk is that of its letter, see FillStat().
int fstatvfs(int iFile, struct statvfs *pOut)
{
	struct stat Info;
	if(fstat(iFile, &Info) != 0)
	{
		return -1;
	}
	char sPath[] = "C:\\";
	if(Info.st_dev >= 'A' && Info.st_dev <= 'Z')
	{
		sPath[0] = (char)Info.st_dev;
	}
	return GetDiskOf(sPath, pOut);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int uname(struct utsname *pOut)
{
	memset(pOut, 0, sizeof(*pOut));
	strcpy(pOut->sysname, "TediOS");
	strcpy(pOut->nodename, "TediOS");
	strcpy(pOut->release, "1.0");
	strcpy(pOut->version, "1");
	strcpy(pOut->machine, "x86_64");
	return 0;
}

int getrlimit(int iWhat, struct rlimit *pOut)
{
	if(iWhat < 0 || iWhat >= RLIM_NLIMITS)
	{
		return Newlib::Fail(EINVAL);
	}
	pOut->rlim_cur = RLIM_INFINITY;
	if(iWhat == RLIMIT_STACK)
	{
		pOut->rlim_cur = PROCESS_STACK_MAX;
	}
	else if(iWhat == RLIMIT_NOFILE)
	{
		pOut->rlim_cur = OPEN_MAX;
	}
	else if(iWhat == RLIMIT_CORE)
	{
		pOut->rlim_cur = 0;
	}
	pOut->rlim_max = pOut->rlim_cur;
	return 0;
}

//Nothing can be changed, so only what it is already is good.
int setrlimit(int iWhat, const struct rlimit *pIn)
{
	struct rlimit Now;
	if(getrlimit(iWhat, &Now) != 0)
	{
		return -1;
	}
	return (pIn->rlim_cur == Now.rlim_cur) ? 0 : Newlib::Fail(EPERM);
}

int ioctl(int iFile, unsigned long uRequest, ...)
{
	if(uRequest != TIOCGWINSZ)
	{
		return Newlib::Fail(EINVAL);
	}
	if(!isatty(iFile))
	{
		return -1;
	}
	va_list Arguments;
	va_start(Arguments, uRequest);
	struct winsize *pOut = va_arg(Arguments, struct winsize *);
	va_end(Arguments);
	memset(pOut, 0, sizeof(*pOut));
	pOut->ws_col = Console::Width();
	pOut->ws_row = Console::Height();
	return 0;
}
