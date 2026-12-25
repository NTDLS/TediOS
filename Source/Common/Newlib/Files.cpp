////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    open(), read(), write() and the others: files by a small number, which stdio.h uses for its streams. 0, 1 and 2 are the input and output of the
        process, a pipe or the console.

    Where TediOS does it in another way than C code expects:
    - A position can be past the end of a file, and writing there fills the gap with zeros.
    - A file can be deleted while this process has it open. It goes when it is closed.
    - Everything is opened with FILE_SHARED, so that a process can read what it is still writing.
    - CTRL+C is noticed when the process reads or writes something, see Newlib::CheckBreak().
    - A process has one output: what it writes to 1 and to 2 goes to the same place.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Platform.h"
#include <stdio.h>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_TRANSFER		0x40000000u		//How much one system call moves.
#define NO_POSITION			0xFFFFFFFFFFFFFFFFull
#define NULL_DEVICE			"/dev/null"
#define INPUT_LINE			4096

enum FILEKIND {
	KIND_FILE,
	KIND_DIRECTORY,		//Only for fstat().
	KIND_INPUT,
	KIND_OUTPUT,
	KIND_NOTHING		//NULL_DEVICE: empty, and forgets what is written.
};

//What a number stands for. dup() makes two numbers for one of these.
struct OPENFILE {
	FILEKIND Kind;
	uint uReferences;		//The numbers, and the calls that use it now. gFilesLock is for this one.
	int iFlags;				//O_*
	bool bDelete;			//When it is closed.
	uint uHandle;
	ui64 uPosition;			//For C.
	ui64 uHandlePosition;	//For the kernel, or NO_POSITION when it is not known.
	char *sPath;

	//KIND_INPUT without a pipe: the line that was typed, and how much of it was read.
	char *sLine;
	uint uLineLength;
	uint uLineRead;

	Mutex Lock;				//For everything but uReferences.
};

struct FILENUMBER {
	OPENFILE *pFile;
	int iFlags;				//FD_CLOEXEC
};

static FILENUMBER gFiles[OPEN_MAX];
static Mutex gFilesLock;
static bool gbPrepared;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The first three, when the first file is used. gFilesLock is held.
static void PrepareLocked(void)
{
	if(gbPrepared)
	{
		return;
	}
	static OPENFILE Input;
	static OPENFILE Output;
	Input.Kind = KIND_INPUT;
	Input.uReferences = 2; //One more than there are: these are never freed.
	Input.iFlags = O_RDONLY;
	Output.Kind = KIND_OUTPUT;
	Output.uReferences = 3;
	Output.iFlags = O_RDWR;
	gFiles[STDIN_FILENO].pFile = &Input;
	gFiles[STDOUT_FILENO].pFile = &Output;
	gFiles[STDERR_FILENO].pFile = &Output;
	gbPrepared = true;
}

//Closes it when nothing uses it any more.
static bool Release(OPENFILE *pFile)
{
	gFilesLock.Lock();
	const bool bLast = --pFile->uReferences == 0;
	gFilesLock.Unlock();
	if(!bLast)
	{
		return true;
	}
	bool bResult = true;
	if(pFile->Kind == KIND_FILE)
	{
		bResult = SysCall(SYS_FILE_CLOSE, pFile->uHandle) != 0;
		if(pFile->bDelete)
		{
			FileSystem::DeleteFile(pFile->sPath);
		}
	}
	free(pFile->sPath);
	free(pFile);
	return bResult;
}

//The file of a number for as long as this object exists, also when another thread closes it. NULL with errno if there is none.
class UsedFile {
public:
	UsedFile(int iFile);
	~UsedFile(void);

	OPENFILE *operator->(void) const { return this->pFile; }
	OPENFILE *Get(void) const { return this->pFile; }

private:
	UsedFile(const UsedFile &);
	UsedFile &operator=(const UsedFile &);

	OPENFILE *pFile;
};

UsedFile::UsedFile(int iFile)
{
	MutexGuard Guard(&gFilesLock);
	PrepareLocked();
	this->pFile = (iFile >= 0 && iFile < OPEN_MAX) ? gFiles[iFile].pFile : NULL;
	if(!this->pFile)
	{
		errno = EBADF;
		return;
	}
	this->pFile->uReferences++;
}

UsedFile::~UsedFile(void)
{
	if(this->pFile)
	{
		const int iError = errno;
		Release(this->pFile);
		errno = iError;
	}
}

//Gives the file the lowest number from iFirst on. -1 with errno if all are used.
static int AddNumber(OPENFILE *pFile, int iFirst)
{
	MutexGuard Guard(&gFilesLock);
	PrepareLocked();
	for(int iFile = iFirst; iFile < OPEN_MAX; iFile++)
	{
		if(!gFiles[iFile].pFile)
		{
			gFiles[iFile].pFile = pFile;
			gFiles[iFile].iFlags = 0;
			return iFile;
		}
	}
	return Newlib::Fail(EMFILE);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool CanRead(int iFlags)
{
	return (iFlags & O_ACCMODE) != O_WRONLY;
}

static bool CanWrite(int iFlags)
{
	return (iFlags & O_ACCMODE) != O_RDONLY;
}

//The handle of the kernel for the flags of open(), 0 with errno.
static uint OpenHandle(const char *sFullPath, int iFlags)
{
	SYSFILEINFO Info;
	if((iFlags & O_CREAT) && (iFlags & O_EXCL) && FileSystem::GetFileInfo(sFullPath, &Info))
	{
		errno = EEXIST;
		return 0;
	}
	uint uMode = FILE_SHARED | (CanRead(iFlags) ? FILE_READ : 0) | (CanWrite(iFlags) ? FILE_WRITE : 0);
	uMode |= (iFlags & O_CREAT) ? (FILE_WRITE | FILE_CREATE) : 0;
	uint uHandle = SysCall(SYS_FILE_OPEN, (uintptr_t)sFullPath, uMode);
	if(!uHandle && (iFlags & O_CREAT) && !CanWrite(iFlags))
	{
		//It is there already, and only for reading.
		uMode &= ~(FILE_WRITE | FILE_CREATE);
		uHandle = SysCall(SYS_FILE_OPEN, (uintptr_t)sFullPath, uMode);
	}
	if(!uHandle && !(uMode & FILE_WRITE) && FileSystem::LastError() == SFSERROR_IN_USE)
	{
		//Another process reads it, and does not share it with those that write.
		uHandle = SysCall(SYS_FILE_OPEN, (uintptr_t)sFullPath, FILE_READ);
	}
	if(!uHandle)
	{
		Newlib::FailFile();
		return 0;
	}
	//Not with FILE_TRUNCATE: this way, the other handles of the file know it too.
	if((iFlags & O_TRUNC) && CanWrite(iFlags) && SysCall(SYS_FILE_GETSIZE, uHandle) > 0 && !SysCall(SYS_FILE_SETSIZE, uHandle, 0))
	{
		Newlib::FailFile();
		SysCall(SYS_FILE_CLOSE, uHandle);
		return 0;
	}
	return uHandle;
}

extern "C" int open(const char *sPath, int iFlags, ...)
{
	char sFullPath[APPLICATION_MAX_PATH];
	if(Newlib::CheckBreak())
	{
		return -1;
	}
	OPENFILE *pFile = (OPENFILE *)calloc(1, sizeof(OPENFILE));
	if(!pFile)
	{
		return -1;
	}
	pFile->uReferences = 1;
	pFile->iFlags = iFlags;
	if(strcmp(sPath, NULL_DEVICE) == 0)
	{
		pFile->Kind = KIND_NOTHING;
	}
	else{
		if(!Newlib::GetPath(sPath, sFullPath) || !(pFile->sPath = strdup(sFullPath)))
		{
			free(pFile);
			return -1;
		}
		SYSFILEINFO Info;
		const bool bDirectory = FileSystem::GetFileInfo(sFullPath, &Info) && (Info.uAttributes & FILEATTRIB_DIRECTORY);
		pFile->Kind = bDirectory ? KIND_DIRECTORY : KIND_FILE;
		int iError = 0;
		if(bDirectory && CanWrite(iFlags))
		{
			iError = EISDIR;
		}
		else if(!bDirectory && (iFlags & O_DIRECTORY))
		{
			iError = ENOTDIR;
		}
		else if(!bDirectory && !(pFile->uHandle = OpenHandle(sFullPath, iFlags)))
		{
			iError = errno;
		}
		if(iError)
		{
			free(pFile->sPath);
			free(pFile);
			return Newlib::Fail(iError);
		}
	}
	const int iFile = AddNumber(pFile, 0);
	if(iFile < 0)
	{
		Release(pFile);
		return Newlib::Fail(EMFILE);
	}
	return iFile;
}

int creat(const char *sPath, mode_t iMode)
{
	return open(sPath, O_WRONLY | O_CREAT | O_TRUNC, iMode);
}

extern "C" int close(int iFile)
{
	OPENFILE *pFile = NULL;
	gFilesLock.Lock();
	PrepareLocked();
	if(iFile >= 0 && iFile < OPEN_MAX)
	{
		pFile = gFiles[iFile].pFile;
		gFiles[iFile].pFile = NULL;
	}
	gFilesLock.Unlock();
	if(!pFile)
	{
		return Newlib::Fail(EBADF);
	}
	return Release(pFile) ? 0 : Newlib::FailFile();
}

void Newlib::CloseFiles(void)
{
	for(int iFile = 0; iFile < OPEN_MAX; iFile++)
	{
		if(gFiles[iFile].pFile)
		{
			close(iFile);
		}
	}
}

bool Newlib::DeleteWhenClosed(const char *sPath)
{
	MutexGuard Guard(&gFilesLock);
	bool bFound = false;
	for(int iFile = 0; iFile < OPEN_MAX; iFile++)
	{
		OPENFILE *pFile = gFiles[iFile].pFile;
		if(pFile && pFile->Kind == KIND_FILE && strcasecmp(pFile->sPath, sPath) == 0)
		{
			pFile->bDelete = true;
			bFound = true;
		}
	}
	return bFound;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Moves the position of the handle, 0 if that worked. The kernel has no positions past the end. pFile->Lock is held.
static bool SeekHandle(OPENFILE *pFile, ui64 uPosition)
{
	if(pFile->uHandlePosition == uPosition)
	{
		return true;
	}
	const bool bResult = SysCall(SYS_FILE_SEEK, pFile->uHandle, uPosition) != 0;
	pFile->uHandlePosition = bResult ? uPosition : NO_POSITION;
	return bResult;
}

//Reads or writes at a position. Returns how many bytes that were, or -1 with errno.
static ssize_t Transfer(OPENFILE *pFile, uint uCall, void *pMemory, size_t uBytes, ui64 uPosition)
{
	size_t uDone = 0;
	while(uDone < uBytes)
	{
		if(!SeekHandle(pFile, uPosition + uDone))
		{
			return uDone ? (ssize_t)uDone : Newlib::FailFile();
		}
		const uint uPart = (uBytes - uDone > MAX_TRANSFER) ? MAX_TRANSFER : (uint)(uBytes - uDone);
		const uint uMoved = SysCall(uCall, pFile->uHandle, (uintptr_t)pMemory + uDone, uPart);
		if(uMoved == FILE_ERROR || (uMoved == 0 && uCall == SYS_FILE_WRITE))
		{
			const int iError = Newlib::FailFile();
			pFile->uHandlePosition = NO_POSITION;
			return uDone ? (ssize_t)uDone : iError;
		}
		pFile->uHandlePosition += uMoved;
		uDone += uMoved;
		if(uMoved < uPart)
		{
			break; //The end of the file, or the disk is full: the next call says that.
		}
	}
	return uDone;
}

//Zeros from the end of the file up to a position. pFile->Lock is held.
static bool FillGap(OPENFILE *pFile, ui64 uPosition)
{
	static const char cZeros[4096] = { 0 };
	ui64 uSize = SysCall(SYS_FILE_GETSIZE, pFile->uHandle);
	while(uSize < uPosition)
	{
		const size_t uPart = (uPosition - uSize > sizeof(cZeros)) ? sizeof(cZeros) : (size_t)(uPosition - uSize);
		const ssize_t iWritten = Transfer(pFile, SYS_FILE_WRITE, (void *)cZeros, uPart, uSize);
		if(iWritten <= 0)
		{
			return false;
		}
		uSize += iWritten;
	}
	return true;
}

static ssize_t ReadAt(OPENFILE *pFile, void *pOut, size_t uBytes, ui64 uPosition)
{
	if(uPosition != pFile->uHandlePosition && uPosition >= SysCall(SYS_FILE_GETSIZE, pFile->uHandle))
	{
		return 0;
	}
	return Transfer(pFile, SYS_FILE_READ, pOut, uBytes, uPosition);
}

static ssize_t WriteAt(OPENFILE *pFile, const void *pIn, size_t uBytes, ui64 uPosition)
{
	if(uBytes == 0)
	{
		return 0;
	}
	if(uPosition != pFile->uHandlePosition && !FillGap(pFile, uPosition))
	{
		return -1;
	}
	return Transfer(pFile, SYS_FILE_WRITE, (void *)pIn, uBytes, uPosition);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool HasInputPipe(void)
{
	return (SysCall(SYS_PIPE_GETSTATE) & PIPESTATE_INPUT) != 0;
}

static bool HasOutputPipe(void)
{
	return (SysCall(SYS_PIPE_GETSTATE) & PIPESTATE_OUTPUT) != 0;
}

//The pipe, or else the keyboard, line by line. Ctrl+Z on an empty line is the end.
static ssize_t ReadInput(OPENFILE *pFile, void *pOut, size_t uBytes)
{
	if(uBytes == 0)
	{
		return 0;
	}
	if(HasInputPipe())
	{
		const uint uGot = SysCall(SYS_PIPE_GETINPUT, (uintptr_t)pOut, (uBytes > MAX_TRANSFER) ? MAX_TRANSFER : uBytes);
		return (!uGot && Newlib::CheckBreak()) ? -1 : (ssize_t)uGot;
	}
	if(pFile->uLineRead == pFile->uLineLength)
	{
		LINEINPUT Line;
		memset(&Line, 0, sizeof(Line));
		if(!pFile->sLine && !(pFile->sLine = (char *)malloc(INPUT_LINE)))
		{
			return -1;
		}
		pFile->uLineRead = 0;
		pFile->uLineLength = 0;
		if(!SysCall(SYS_KBD_GETTEXT, (uintptr_t)pFile->sLine, INPUT_LINE - 1, (uintptr_t)&Line))
		{
			return Newlib::CheckBreak() ? -1 : 0;
		}
		SysCall(SYS_SCREEN_PUTS, (uintptr_t)"\n"); //Enter: the kernel leaves the cursor at the end of the line.
		pFile->sLine[Line.iLength] = '\n';
		pFile->uLineLength = Line.iLength + 1;
	}
	const uint uLeft = pFile->uLineLength - pFile->uLineRead;
	const uint uCopy = (uLeft < uBytes) ? uLeft : (uint)uBytes;
	memcpy(pOut, pFile->sLine + pFile->uLineRead, uCopy);
	pFile->uLineRead += uCopy;
	return uCopy;
}

//The kernel takes text that ends with a zero. A zero in what is written goes on its own.
static ssize_t WriteOutput(const char *pIn, size_t uBytes)
{
	char sPart[1024];
	size_t uDone = 0;
	while(uDone < uBytes)
	{
		if(Newlib::CheckBreak())
		{
			return uDone ? (ssize_t)uDone : -1;
		}
		size_t uPart = 0;
		while(uPart < sizeof(sPart) - 1 && uDone + uPart < uBytes && pIn[uDone + uPart])
		{
			sPart[uPart] = pIn[uDone + uPart];
			uPart++;
		}
		if(uPart)
		{
			sPart[uPart] = '\0';
			SysCall(SYS_SCREEN_PUTS, (uintptr_t)sPart);
			uDone += uPart;
		}
		else{
			SysCall(SYS_SCREEN_PUTCH, 0, true);
			uDone++;
		}
	}
	return uDone;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" ssize_t read(int iFile, void *pOut, size_t uBytes)
{
	if(Newlib::CheckBreak())
	{
		return -1;
	}
	UsedFile File(iFile);
	if(!File.Get())
	{
		return -1;
	}
	if(!CanRead(File->iFlags))
	{
		return Newlib::Fail(EBADF);
	}
	MutexGuard Guard(&File->Lock);
	switch(File->Kind)
	{
		case KIND_FILE:
		{
			const ssize_t iRead = ReadAt(File.Get(), pOut, uBytes, File->uPosition);
			File->uPosition += (iRead > 0) ? iRead : 0;
			return iRead;
		}
		case KIND_INPUT:
			return ReadInput(File.Get(), pOut, uBytes);
		case KIND_NOTHING:
			return 0;
		case KIND_DIRECTORY:
			return Newlib::Fail(EISDIR);
		default:
			return Newlib::Fail(EBADF);
	}
}

extern "C" ssize_t write(int iFile, const void *pIn, size_t uBytes)
{
	UsedFile File(iFile);
	if(!File.Get())
	{
		return -1;
	}
	if(!CanWrite(File->iFlags))
	{
		return Newlib::Fail(EBADF);
	}
	if(File->Kind == KIND_OUTPUT)
	{
		return WriteOutput((const char *)pIn, uBytes);
	}
	if(File->Kind == KIND_NOTHING)
	{
		return uBytes;
	}
	if(Newlib::CheckBreak())
	{
		return -1;
	}
	MutexGuard Guard(&File->Lock);
	if(File->iFlags & O_APPEND)
	{
		File->uPosition = SysCall(SYS_FILE_GETSIZE, File->uHandle);
	}
	const ssize_t iWritten = WriteAt(File.Get(), pIn, uBytes, File->uPosition);
	File->uPosition += (iWritten > 0) ? iWritten : 0;
	return iWritten;
}

ssize_t pread(int iFile, void *pOut, size_t uBytes, off_t iPosition)
{
	UsedFile File(iFile);
	if(!File.Get() || !CanRead(File->iFlags) || File->Kind != KIND_FILE || iPosition < 0)
	{
		return Newlib::Fail(!File.Get() || !CanRead(File->iFlags) ? EBADF : (iPosition < 0) ? EINVAL : ESPIPE);
	}
	MutexGuard Guard(&File->Lock);
	return ReadAt(File.Get(), pOut, uBytes, iPosition);
}

ssize_t pwrite(int iFile, const void *pIn, size_t uBytes, off_t iPosition)
{
	UsedFile File(iFile);
	if(!File.Get() || !CanWrite(File->iFlags) || File->Kind != KIND_FILE || iPosition < 0)
	{
		return Newlib::Fail(!File.Get() || !CanWrite(File->iFlags) ? EBADF : (iPosition < 0) ? EINVAL : ESPIPE);
	}
	MutexGuard Guard(&File->Lock);
	return WriteAt(File.Get(), pIn, uBytes, iPosition);
}

extern "C" off_t lseek(int iFile, off_t iOffset, int iFrom)
{
	UsedFile File(iFile);
	if(!File.Get())
	{
		return -1;
	}
	if(File->Kind == KIND_NOTHING)
	{
		return 0;
	}
	if(File->Kind != KIND_FILE)
	{
		return Newlib::Fail(ESPIPE);
	}
	MutexGuard Guard(&File->Lock);
	off_t iStart = 0;
	switch(iFrom)
	{
		case SEEK_SET:
			break;
		case SEEK_CUR:
			iStart = File->uPosition;
			break;
		case SEEK_END:
			iStart = SysCall(SYS_FILE_GETSIZE, File->uHandle);
			break;
		default:
			return Newlib::Fail(EINVAL);
	}
	if((iOffset > 0 && iStart > LONG_MAX - iOffset) || iStart + iOffset < 0)
	{
		return Newlib::Fail(EINVAL);
	}
	File->uPosition = iStart + iOffset;
	return File->uPosition;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int fstat(int iFile, struct stat *pOut)
{
	UsedFile File(iFile);
	if(!File.Get())
	{
		return -1;
	}
	memset(pOut, 0, sizeof(*pOut));
	pOut->st_blksize = 4096;
	pOut->st_nlink = 1;
	switch(File->Kind)
	{
		case KIND_INPUT:
			pOut->st_mode = (HasInputPipe() ? S_IFIFO : S_IFCHR) | S_IRUSR;
			return 0;
		case KIND_OUTPUT:
			pOut->st_mode = (HasOutputPipe() ? S_IFIFO : S_IFCHR) | S_IRUSR | S_IWUSR;
			return 0;
		case KIND_NOTHING:
			pOut->st_mode = S_IFCHR | S_IRUSR | S_IWUSR;
			return 0;
		default:
			break;
	}
	SYSFILEINFO Info;
	if(!FileSystem::GetFileInfo(File->sPath, &Info))
	{
		return Newlib::FailFile();
	}
	if(File->Kind == KIND_FILE)
	{
		Info.uSize = SysCall(SYS_FILE_GETSIZE, File->uHandle);
	}
	Newlib::FillStat(File->sPath, &Info, pOut);
	return 0;
}

extern "C" int isatty(int iFile)
{
	UsedFile File(iFile);
	if(!File.Get())
	{
		return 0;
	}
	if((File->Kind == KIND_INPUT && !HasInputPipe()) || (File->Kind == KIND_OUTPUT && !HasOutputPipe()))
	{
		return 1;
	}
	errno = ENOTTY;
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The file gets another number, at least iFirst.
static int Duplicate(int iFile, int iFirst)
{
	UsedFile File(iFile);
	if(!File.Get())
	{
		return -1;
	}
	if(iFirst < 0 || iFirst >= OPEN_MAX)
	{
		return Newlib::Fail(EINVAL);
	}
	const int iNew = AddNumber(File.Get(), iFirst);
	if(iNew >= 0)
	{
		MutexGuard Guard(&gFilesLock);
		File->uReferences++;
	}
	return iNew;
}

int dup(int iFile)
{
	return Duplicate(iFile, 0);
}

//After this, iNew is the same file as iFile. What it was before is closed.
int dup2(int iFile, int iNew)
{
	UsedFile File(iFile);
	if(!File.Get() || iNew < 0 || iNew >= OPEN_MAX)
	{
		return Newlib::Fail(EBADF);
	}
	if(iFile == iNew)
	{
		return iNew;
	}
	gFilesLock.Lock();
	OPENFILE *pOld = gFiles[iNew].pFile;
	gFiles[iNew].pFile = File.Get();
	gFiles[iNew].iFlags = 0;
	File->uReferences++;
	gFilesLock.Unlock();
	if(pOld)
	{
		Release(pOld);
	}
	return iNew;
}

extern "C" int fcntl(int iFile, int iCommand, ...)
{
	__builtin_va_list Arguments;
	__builtin_va_start(Arguments, iCommand);
	const int iArgument = __builtin_va_arg(Arguments, int); //Only used by the commands that have one.
	__builtin_va_end(Arguments);

	UsedFile File(iFile);
	if(!File.Get())
	{
		return -1;
	}
	switch(iCommand)
	{
		case F_DUPFD:
			return Duplicate(iFile, iArgument);
		case F_GETFD:
			return gFiles[iFile].iFlags;
		case F_SETFD:
			gFiles[iFile].iFlags = iArgument & FD_CLOEXEC; //Another process never gets the files of this one.
			return 0;
		case F_GETFL:
			return File->iFlags & (O_ACCMODE | O_APPEND);
		case F_SETFL:
			File->iFlags = (File->iFlags & ~O_APPEND) | (iArgument & O_APPEND);
			return 0;
		default:
			return Newlib::Fail(EINVAL);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int ftruncate(int iFile, off_t iSize)
{
	UsedFile File(iFile);
	if(!File.Get())
	{
		return -1;
	}
	if(File->Kind != KIND_FILE || !CanWrite(File->iFlags) || iSize < 0)
	{
		return Newlib::Fail(EINVAL);
	}
	MutexGuard Guard(&File->Lock);
	if((ui64)iSize >= SysCall(SYS_FILE_GETSIZE, File->uHandle))
	{
		return FillGap(File.Get(), iSize) ? 0 : -1;
	}
	File->uHandlePosition = NO_POSITION;
	return SysCall(SYS_FILE_SETSIZE, File->uHandle, iSize) ? 0 : Newlib::FailFile();
}

int truncate(const char *sPath, off_t iSize)
{
	const int iFile = open(sPath, O_WRONLY);
	if(iFile < 0)
	{
		return -1;
	}
	const int iResult = ftruncate(iFile, iSize);
	const int iError = errno;
	close(iFile);
	errno = iError;
	return iResult;
}

int fsync(int iFile)
{
	UsedFile File(iFile);
	if(!File.Get())
	{
		return -1;
	}
	if(File->Kind != KIND_FILE)
	{
		return Newlib::Fail(EINVAL);
	}
	return SysCall(SYS_FILE_SYNC, File->uHandle) ? 0 : Newlib::FailFile();
}

int fdatasync(int iFile)
{
	return fsync(iFile);
}

ssize_t getline(char **__restrict psLine, size_t *__restrict pSize, FILE *__restrict pStream)
{
	return __getline(psLine, pSize, pStream);
}

ssize_t getdelim(char **__restrict psLine, size_t *__restrict pSize, int iEnd, FILE *__restrict pStream)
{
	return __getdelim(psLine, pSize, iEnd, pStream);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void sync(void)
{
	FileSystem::Sync();
}
