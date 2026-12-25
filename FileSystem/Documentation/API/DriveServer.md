# A disk of your own

`API/DriveServer.h`. An application can provide a disk: it gets a letter, and all other applications use its files like those of any disk. What is on it can
come from anywhere. [`rdpserv`](../Guide/Applications.md#rdpserv) makes the drives of the PC that is connected with it.

The kernel asks, and the application answers. This one has a single file, `M:\Time.txt`, with the number of milliseconds since the start. Ctrl+C ends it:

```cpp
#include "../../../Common/Application/API.h"
#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"

extern "C" int ApplicationMain(void)
{
	DriveServer Drive;
	DRIVEREQUEST Request;
	SYSFILEINFO Info;
	char sText[32];
	byte *pData = (byte *)malloc(DRIVE_MAX_DATA);
	if(!pData || !Drive.Create("Example", 'M', true))
	{
		return 1;
	}
	memset(&Info, 0, sizeof(Info));
	strcpy(Info.sName, "Time.txt");
	Info.uAttributes = FILEATTRIB_USED | FILEATTRIB_READONLY;
	Info.uSize = 11;
	while(Drive.Next(&Request, pData, WAIT_FOREVER))
	{
		const bool bIsFile = strcmpi(Request.sPath, "\\Time.txt") == 0;
		const uint uAt = (Request.uPosition < Info.uSize) ? (uint)Request.uPosition : (uint)Info.uSize;
		const uint uLeft = (uint)Info.uSize - uAt;
		switch(Request.uType)
		{
			case DRIVE_READDIRECTORY:	//The position is the number of files that it knows already.
				Drive.Answer(Request.uId, 0, 1, &Info, Request.uPosition ? 0 : sizeof(Info));
				break;
			case DRIVE_READ:
				snprintf(sText, sizeof(sText), "%010u\n", GetTickCount());
				Drive.Answer(Request.uId, 0, 0, sText + uAt, (Request.uBytes < uLeft) ? Request.uBytes : uLeft);
				break;
			case DRIVE_CLOSE:
				Drive.Answer(Request.uId);
				break;
			case DRIVE_OPEN:
			case DRIVE_GETINFO:
				if(bIsFile)
				{
					Drive.Answer(Request.uId, 1, Info.uSize, &Info, (Request.uType == DRIVE_GETINFO) ? sizeof(Info) : 0);
					break;
				}
				//Falls through.
			default:
				Drive.Fail(Request.uId, SFSERROR_NOT_FOUND);
		}
	}
	return 0;
}
```

## DriveServer

| Member | What it does |
|---|---|
| `Create(sName, cWantedLetter, bReadOnly, bHidden)` | Makes the disk. It gets that letter if it is free, and otherwise the next free one from `M` on. Up to 47 characters of the name are displayed next to the letter. `false` if there is no letter left |
| `Remove()` | The disk is gone. Whoever waits for an answer gets `SFSERROR_NO_DISK`. The destructor does this too, and the kernel when the process ends |
| `Letter()`, `IsCreated()` | What it is |
| `SetSpace(uCapacity, uFree)` | In bytes. The [list of disks](Files.md#sysdiskinfo) has these, and does not ask each time |
| `Next(&Request, pData, uTimeout)` | The next request. `pData` has `DRIVE_MAX_DATA` (256 KB) bytes, for what is written. `false` if the time is up, or the disk was removed |
| `Answer(uRequest, uFile, uSize, pData, uBytes)` | It worked. What of this is needed depends on the request. `false` if nobody waits for it any more: close the file then, if the request was to open one |
| `Fail(uRequest, uError)` | It did not work, with one of the [`SFSERROR_*`](Files.md#errors) |

A hidden disk is not in the list of disks, and its letter is a digit. Whoever has a path on it can use it. `rdpserv` does this for files on the clipboard.

## The requests

The path has no letter, starts with `\`, and is a correct one: the kernel has checked it. The root directory is `\`.

| `uType` | What comes with it | What the answer has |
|---|---|---|
| `DRIVE_OPEN` | `sPath`, `uMode`: the [`FILE_*`](Files.md) of `File::Open()` | `uFile`: a number of your own, not 0. `uSize` |
| `DRIVE_CLOSE` | `uFile` | |
| `DRIVE_READ` | `uFile`, `uPosition`, `uBytes` | The data. Less than `uBytes` is the end of the file |
| `DRIVE_WRITE` | `uFile`, `uPosition`, `uBytes`, and the data | `uBytes`: how many it could write |
| `DRIVE_GETSIZE` | `uFile` | `uSize`. Only for files that were opened with `FILE_SHARED` |
| `DRIVE_SETSIZE` | `uFile`, `uPosition`: the new size | |
| `DRIVE_SYNC` | `uFile` | Answer when everything is stored |
| `DRIVE_GETINFO` | `sPath`, never the root directory | One `SYSFILEINFO` as data |
| `DRIVE_READDIRECTORY` | `sPath`, `uPosition`: 0 at the start, `uBytes`: how much room there is | `SYSFILEINFO`s as data, none at the end. `uSize`: what `uPosition` is the next time |
| `DRIVE_DELETE`, `DRIVE_DELETEDIRECTORY`, `DRIVE_MAKEDIRECTORY` | `sPath` | |
| `DRIVE_RENAME` | `sPath`, `sNewPath` | |
| `DRIVE_SETTIME` | `sPath`, `Time` | |
| `DRIVE_GETFREE` | | `uSize`: the free space in bytes |

## What to know

- **Whoever uses a file waits for the answer.** After 60 seconds without one, it gets `SFSERROR_DISK_ERROR`.
- Answers can have any order. So you can start something slow, and answer the next request meanwhile. Several threads can call `Next()`.
- **A thread that answers must not use files of its own disk**: it would wait for itself.
- The kernel does the rest: which process has which file open and where it is in it, that a file is not deleted while somebody reads it, locks, and reading ahead.
  A file that is read in small pieces costs few requests.
- Applications and [libraries](../Kernel/Libraries.md) can be started from such a disk. Applications like `scandisk` and `defrag`, which look at the blocks, can not use it.
