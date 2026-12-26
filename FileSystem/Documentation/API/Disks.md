# Disks

`API/ATADisks.h`: the physical IDE, SATA, NVMe and USB disks, and those on a SCSI controller of Hyper-V, for applications like `diskman`. Channels 0 and 1 are IDE with up to two disks each, and each other disk is disk 0 of a further channel. A disk on USB or of Hyper-V can be taken out: its channel is empty then. To use files on them, see [Files](Files.md).

**`ZeroDisk()` and `FormatDisk()` erase a disk. Ask the user first.**

## ATADisks

| Member | What it does |
|---|---|
| `GetDisk(uChannel, uDisk, &Info)` | One disk, as an `ATADISKINFO`. `false` if there is none |
| `GetADI(&Info)`, `DestroyADI(&Info)` | All channels and their disks, and freeing that again |
| `ZeroDisk(uChannel, uDisk, pCallback, pUserData)` | Writes zeros everywhere. Ctrl+C stops it: it then returns `false`, and `Keyboard::KillCommand()` is `true` |
| `Debug()` | Prints what the driver knows about the controller |

```cpp
#include "../../../Common/Application/API.h"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"

extern "C" int ApplicationMain(void)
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
					FriendlySize(sSize, sizeof(sSize), pDisk->uCapacity, 1));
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
| `ReadBlocks(sPath, uBlock, uCount, pOut)` | Blocks of the disk [as they are](../Kernel/SFS-Format.md), at most `SFS_MAX_READ_BLOCKS` (64). The structures are in `Common/SFSFormat.H`. Block 0 starts with the superblock, which has the size of a block: use a buffer of 8 KB for that one |
| `GetChanges(sPath)` | A number that changes when anything is written to the disk |
| `Repair(sPath, &Change)` | One change to the map, a directory entry or a block, as an `SFSREPAIR`. For `scandisk`, see [Repairing a disk](../Kernel/SFS-Format.md#repairing-a-disk) |
| `MoveBlocks(sPath, &Move)` | Moves blocks of a file or directory to free ones, as an `SFSMOVE`. For `defrag`, see [Moving files](../Kernel/SFS-Format.md#moving-files) |
| `Recover(uChannel, uDisk, bWrite)` | Makes a damaged [superblock](../Kernel/SFS-Format.md#the-superblock) again. With `bWrite` `false` it only says if a disk without a letter can be recovered |
| `WriteBootCode(sPath, pCode, uBytes, bUefi)` | Writes the boot loader `boot\diskboot.bin` to the disk, or with `bUefi` `boot\efiboot.bin`. `install` does this last. The one for [UEFI](../Kernel/Boot.md#uefi) needs space at the end of the disk, that disks of an older version do not have: `SFSERROR_DISK_FULL`. With 0 bytes it only looks for that space |

## DISKPROGRESSCALLBACK

`void Progress(float fPercentComplete, void *pUserData)`. The library calls it now and then, with the `pUserData` that you gave. It can be
`NULL`.
