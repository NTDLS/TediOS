# Simple File System

The disk format of TediOS. The driver is `Source/Apps/Kernel/Source/FileSystems/SimpleFileSystem.cpp`.

This is version 3. Version 2 had 32-bit file sizes and version 1 only had names. Disks of an older version get no drive letter, and have to
be formatted again with `diskman`.

## Layout

A disk is divided into blocks, numbered from 0. The block size is chosen by the size of the disk, from 512 to
8192 bytes.

| Area | First block | Size |
|---|---|---|
| Superblock, then space for a boot loader | 0 | 32 KB (64 sectors), see [Boot.md](Boot.md) |
| Block map | `uStartingBlock` | `uMapBlocks` |
| Files and directories | `uStartingBlock + uMapBlocks` | the rest of the disk, without the next one |
| Space for the partition that [UEFI](Boot.md#uefi) starts from | after the last block | 4 MB, on a disk of at least 16 MB. Not part of the file system |

The root directory starts in the first block after the map, and can grow like any other file.

For the two Bochs disks:

| | Disk 0 (32 MB) | Disk 1 (2 GB) |
|---|---|---|
| Block size | 2048 | 4096 |
| Total blocks | 16380 | 524286 |
| Block map | blocks 16 - 47 | blocks 8 - 519 |
| Root directory | block 48 | block 520 |
| Space not available for files | 0.3% | 0.1% |

## Superblock (sector 0, 512 bytes)

The magic number, version and block sizes stay where they are, so both versions can be recognized.

| Offset | Size | Field | Notes |
|---|---|---|---|
| 0 | 404 | Reserved | Boot code, written by `install` |
| 404 | 4 | `uMapBlocks` | Was `uDataBlocks` |
| 408 | 4 | `uRootBlock` | First block of the root directory. Was `uIndexBlocks` |
| 412 | 2 | `uMagicNumber` | 128 |
| 414 | 2 | `uVersion` | 2 |
| 416 | 4 | `uTotalBlocks` | All blocks of the file system, including block 0 |
| 420 | 4 | `uStartingBlock` | First block of the map |
| 424 | 2 | `uBlockSize` | In bytes |
| 426 | 2 | `uSectorsPerBlock` | |
| 428 | 2 | `uChecksum` | Sum of all 256 words in the sector, calculated with this field as 0 |
| 430 | 4 | `uUID` | |
| 434 | 4 | Reserved | 0. Was `uUsableCapacity` |
| 438 | 8 | `sSignature` | `"TediSFS"` and a null |
| 446 | 64 | Reserved | Partition table, see [Boot.md](Boot.md#a-usb-stick) |
| 510 | 2 | `uBootSignature` | `0xAA55` if the disk starts TediOS, the BIOS and UEFI need it |

A disk is only used if the magic number, signature, version and checksum are all correct, and the layout fits on
the disk.

## Block map

One `uint` for each block on the disk. It displays which blocks are free, and links the blocks of a file together.

| Value | Meaning |
|---|---|
| `0x00000000` | Free |
| `0xFFFFFFFF` | In use, last block of the file |
| `0xFFFFFFFE` | Not available: boot area and the map itself |
| `0xFFFFFFFD` | Bad block |
| anything else | In use, the number of the next block of the file |

Example, a file of 5000 bytes on disk 0 needs three blocks of 2048 bytes. They do not have to be next to each other:

    Directory entry:  uFirstBlock = 100, uSize = 5000
    Map[100] = 101
    Map[101] = 250
    Map[250] = 0xFFFFFFFF

## Directory entry (128 bytes)

A directory is a chain of blocks that contain these entries. An entry with the directory attribute points to the first block of
another directory, so directories can be nested. There are no entries for `.` and `..`, processes resolve those themselves.

| Offset | Size | Field | Notes |
|---|---|---|---|
| 0 | 96 | `sName` | Up to 95 characters and a null |
| 96 | 2 | `uAttributes` | 0 = entry is free, 0x0001 = used, 0x0002 = directory, 0x0004 = read-only |
| 98 | 2 | Reserved | 0 |
| 100 | 4 | `uFirstBlock` | 0 if the file is empty |
| 104 | 8 | `uSize` | In bytes, 64 bits. Not used for directories, their size follows from their blocks |
| 112 | 8 | `Created` | `ushort` year, then one byte each for month, day, hour, minute, second and 0 |
| 120 | 8 | `Modified` | The same |

Name, attributes, first block and the low half of the size are where version 2 had them, so the boot loader reads them the same way. It
only loads small files.

- A free entry can be reused and does not mark the end of the directory. The end is the end of the last block.
- Names do not contain the drive letter. It is only assigned at startup and changes when disks are added or removed.
- Names keep their case, but are compared without it. They cannot contain `\`, `/`, `:` or control characters.

## Order of writing

If the system stops halfway, the worst result must be some lost space, never two files that share a block.

- **Create or extend:** write the data, then the map, then the directory entry. In the map, the new blocks come first, and the link to them from the
  last block of the file is written last.
- **Delete:** clear the directory entry, then free the blocks in the map.

Lost blocks are in use in the map but not part of any file. `scandisk` finds them, and can save or free them.

This relies on the disk writing in the order that it is told to. A disk with a write cache can change the order when it loses
power, the driver does not flush that cache.

## Checking a disk

[scandisk](../Guide/Applications.md#scandisk) looks for everything that does not fit this description. It reads the disk with two system calls:

- `SYS_SFS_READBLOCKS` gives the blocks as they are. It only reads.
- `SYS_SFS_GETCHANGES` gives a number that goes up with everything that is written to the disk. Other processes can use the disk during the check:
  if the number is the same after reading as it was at the start, then everything that was read belongs together. If not, the check waits until nothing is written for half a second, and starts again.

The structures are in `Source/Common/SFSFormat.H`, for the kernel and for processes.

### Memory of the disk tools

The map of a disk of 2 TB is 1 GB, so `scandisk` and `defrag` do not keep it in memory. `BlockMap` (`Source/Common/DiskTools`) reads it in
pieces of 64 KB when they are needed, and keeps those that were used last, 16 MB at most (`BLOCKMAP_MEMORY`). A disk of up to about 30 GB fits
completely. Reading the map from start to end, and following the chains of files, uses the pieces one after the other, so few are read twice.

For each block, the checker only keeps two bits: whether a file or directory has it, and whether a lost block links to it. Which file has a
block is only needed for a problem, like two files that share a block, and then it follows the chains again (`FindOwner()`). Defrag keeps a
list of runs: blocks of one file that are next to each other on the disk and in the file, sorted by where they are. A disk without many
files in pieces has about as many runs as files. Its screen keeps a count of the used blocks of each cell of the map, so that drawing does
not read the map.

| Disk | Blocks | Map in memory | Bits | Together |
|---|---|---|---|---|
| 64 MB | 32,768 | 128 KB | 8 KB | 136 KB |
| 300 GB | 39 million | 16 MB | 10 MB | 26 MB |
| 2 TB | 268 million | 16 MB | 67 MB | 83 MB |

`defrag` checks the disk first, so it needs the same, and its runs. Both also keep about 120 bytes for each file and directory.

## Repairing a disk

There is no call that writes any block: a process with a mistake could destroy the disk with it. `SYS_SFS_REPAIR` makes one small change
at a time, described by an `SFSREPAIR`:

| `uAction` | What it does |
|---|---|
| `SFSREPAIR_LINKS` | Sets `uCount` entries of the map, from `uBlock`, to `uValue` |
| `SFSREPAIR_ENTRY` | Writes `Entry` to place `uIndex` of the directory block `uBlock`. Zeros remove the entry |
| `SFSREPAIR_COPY` | Copies block `uBlock` to the free block `uValue`. Sectors that can not be read become zeros, `uLostSectors` is how many |

`uChanges` is the number of `SYS_SFS_GETCHANGES` during the check. If the disk has changed since, the call fails with `SFSERROR_CHANGED`, and the
process has to check again. After a repair it has the new number. The call also fails while any file on the disk is open
(`SFSERROR_IN_USE`), because an open file remembers where its blocks are.

`scandisk` makes the repairs in an order that loses nothing if the system stops halfway: a copy is complete before a file gets it, and what
a file loses becomes lost blocks. They are the last thing that it repairs.

### The superblock

A disk with a damaged superblock has no letter. `SYS_SFS_RECOVER` can make the superblock again, because the rest of the disk says what was
in it:

- The map always starts at sector 64, and begins with the entries of the boot area and the map itself, which are reserved. How many there are is the block of the root directory.
- The reserved entries at the end of the map are for blocks that the disk does not have. That gives the number of blocks.
- The size of a block is the one with which the map and the root directory make sense. If that is none or more than one, the call fails: it does
  not guess.

The boot code in the superblock can not be made again this way. If it was damaged, [install](../Guide/Applications.md) writes it again.

## Limits

- Disks up to 2 TB: sector numbers are 32 bits, as in the MBR and the IDE disks of Hyper-V. Disks past 128 GB use the 48-bit commands of
  ATA (LBA48), smaller ones the 28-bit commands.
- Block numbers are 32 bits. With blocks of 8 KB, that is more than any disk of 2 TB needs.
- Files can be as large as the disk. Sizes and positions are 64 bits, a single read or write is at most 4 GB.
- To find a position in a file, the driver follows the map, but not from the first block: each handle remembers every 32nd block of its
  file (`pChain`, see `FindFileBlock()`), so it starts at most 31 links before the position. Reading at 4000 random places of a file of 4 GB
  takes about 3 seconds in Hyper-V, most of it reading the disk. Changes to the size of the file forget the part of the list past the new
  end, in every handle of the file.
- `scandisk` and `defrag` work on disks of any size: see [their memory](#memory-of-the-disk-tools).
- Any number of files can be open at the same time, the table of them grows (`GrowFileTable()`). A file can be open several times for reading, or
  once for writing, or any number of times with `FILE_SHARED`. Shared handles get the size and the first block from each other
  (`ShareChanges()`), and have the locks of `SYS_FILE_LOCK` in their entry of the table: closing it takes them away.

## Programming interface

Processes use [File and FileSystem](../API/Files.md), which make the [system calls](../API/SystemCalls.md#files-and-directories) `SYS_FILE_*`, `SYS_DIR_*` and
`SYS_SFS_*`. Paths must be complete, like `C:\Folder\File.txt`. `/` also works, and a path without a letter is on the first disk.

The kernel closes all files of a process when it exits or crashes.

## Notes about the driver

- Disk `X:` has the same format, but is in memory. The kernel creates it at startup, only when it can not read the disk that it started from, from the files that the boot loader has loaded, and
  then makes it read-only.
- The map of a large disk is large (a disk of 300 GB has a map of 150 MB), so the driver does not keep all of it in memory. It keeps the last 32 blocks of directories and of the map that it
  used. Without them, an application that looks every second if a file changed would read the disk every second. Writes go to the disk at once, in
  the same order, and change the blocks in memory too.
- Blocks of a file that are next to each other on the disk are read and written with one command. A command takes about as long for one block
  as for many, so a process should read and write in large pieces. A file in many pieces on the disk is slower. In Hyper-V, in MB per second:

| At a time | Read | Write a new file |
|---|---|---|
| 4 KB | 15 | 3 |
| 32 KB | 84 | 20 |
| 64 KB | | 45 |
| 1 MB | 150 | 120 |

- Each write also changes the map and the directory entry, which is why small ones are slow.
- Read and write errors are returned to the process, they do not display the Blue Screen of Death.

## Moving files

[defrag](../Guide/Applications.md#defrag) moves files so that their blocks are next to each other. `SYS_SFS_MOVE` moves up to 64 KB of one file or
directory at a time (`SFS_MAX_MOVE_BYTES`), described by an `SFSMOVE`:

| Member | What it is |
|---|---|
| `uChanges` | The same as for a repair |
| `uFrom`, `uTo`, `uCount` | The blocks. Those from `uFrom` on must be linked to each other, and those from `uTo` on must be free |
| `uPrevious` | The block of the file before `uFrom`, or 0 if `uFrom` is its first one |
| `uEntryBlock`, `uEntryIndex` | If it is the first one: the directory entry that has its number |

The kernel checks all of it, so a mistake in the process can not damage a file. It refuses a move for the same reasons as a repair. The first
block of the root directory can not move.

The order makes it safe to stop at any moment:

1. Copy the data.
2. Link the new blocks to each other, and the last one to the rest of the file.
3. Change the one link to them, in the map or in the directory entry. That is one sector. Until then the file has its old blocks, and from then on the new ones.
4. Make the old blocks free.

If the system stops in between, every file is complete, and the only problem is up to 64 KB of lost blocks.
