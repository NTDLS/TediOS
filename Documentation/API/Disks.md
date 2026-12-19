# Disks

`API/ATADisks.h`: the physical IDE disks, for programs like `diskman`. To use files on them, see [Files](Files.md).

**`ZeroDisk()` and `FormatDisk()` erase a disk. Ask the user first.**

## ATADisks

| Member | What it does |
|---|---|
| `GetDisk(uChannel, uDisk, &Info)` | One disk, as an `ATADISKINFO`. `false` if there is none |
| `GetADI(&Info)`, `DestroyADI(&Info)` | All channels and their disks, and freeing that again |
| `ZeroDisk(uChannel, uDisk, pCallback, pUserData)` | Writes zeros everywhere. Ctrl+C stops it: it then returns `false`, and `Keyboard::KillCommand()` is `true` |
| `Debug()` | Prints what the driver knows about the controller |

```cpp
#include "../../../Common/Program/API.h"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"

extern "C" int ProgramMain(void)
{
	ATAATTACHEDINFO All;
	ATADisks::GetADI(&All);
	for(ushort uChannel = 0; uChannel < All.uChannels; uChannel++)
	{
		for(ushort uDisk = 0; uDisk < All.Channel[uChannel].uMaxDisks; uDisk++)
		{
			const ATADISKINFO *pDisk = &All.Channel[uChannel].Disk[uDisk];
			if(pDisk->bPresent)
			{
				char sSize[32];
				printf("\nChannel %u, disk %u: %s, %s", uChannel, uDisk, pDisk->sModel,
					FriendlySize(pDisk->uCapacity, sSize, sizeof(sSize), 1));
			}
		}
	}
	ATADisks::DestroyADI(&All);
	return 0;
}
```

| Structure | Members |
|---|---|
| `ATAATTACHEDINFO` | `Channel`, `uChannels` |
| `ATACHANNELINFO` | `Disk`, `uDisks` (how many there are), `uMaxDisks` (how many to look at), `bPresent` |
| `ATADISKINFO` | `sModel`, `sSerialNumber`, `sFirmwareRev`, `uHeads`, `uSectorsPerTrack`, `uBytesPerSector`, `uCylinders`, `uSectors`, `uCapacity` in bytes, `bPresent` |

`ATA_DISKS_PER_CHANNEL` is 2. Disks that are used through the BIOS are not in here.

## Formatting

| Member of `FileSystem` | What it does |
|---|---|
| `FormatDisk(uChannel, uDisk, pCallback, pUserData)` | Formats it with the [Simple File System](../Kernel/SFS-Format.md), and gives it a letter |
| `GetDisk(sPath, &Info)` | The `SYSSFSDISKINFO` of a path: `cIdentifier` (the letter), `uChannel`, `uDisk`, `uCapacity` |
| `WriteBootCode(sPath, pCode, uBytes)` | Writes the boot loader `boot\diskboot.bin` to the disk. `install` does this last |

## DISKPROGRESSCALLBACK

`void Progress(float fPercentComplete, void *pUserData)`. The library calls it now and then, with the `pUserData` that you gave. It can be
`NULL`.
