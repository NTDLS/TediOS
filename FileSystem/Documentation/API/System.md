# Memory and system

## The heap

`API/Heap.h`. All threads can use it.

| Function | What it does |
|---|---|
| `malloc(uBytes)` | Memory that is not cleared. `NULL` if there is none |
| `calloc(uCount, uSize)` | `uCount * uSize` bytes, all 0 |
| `realloc(pAddress, uBytes)` | Makes it larger or smaller, and can move it. `pAddress` can be `NULL`. If it fails it returns `NULL`, and the old memory is still there |
| `free(pAddress)` | Gives it back. `NULL` does nothing |
| `DuplicateText(sText)` | A copy of a text. `NULL` if there is not enough memory |
| `AllocateAligned(uAlignment, uBytes)` | At a multiple of `uAlignment`, a power of 2. `realloc()` does not keep that |
| `GetAllocationSize(pAddress)` | How many bytes there are, which can be some more than you asked for |
| `new`, `new[]`, `delete`, `delete[]` | The same heap, with constructors and destructors. `new` never returns `NULL`: without memory, the process exits with a message |

Use `malloc()` when the size comes from outside, like a file, and tell the user when there is not enough. Use `new` for objects.

Every address is a multiple of 16 (`BLOCK_ALIGNMENT` in `Heap.cpp`). The heap grows by at least 64 KB (`MIN_GROW_PAGES`, 16 pages) and does
not give memory back to the kernel until the process exits. It can use all the memory that the PC has, and one block can be as large as that.

It is as fast with a hundred thousand blocks in use as with none: free blocks are in lists by size, and only those are searched. All threads
share one lock, which is held for a moment only.

The heap ends the process with a message when it sees that an application damaged it: when memory is freed twice, when something wrote past the
end of a block that is then freed, or wrote to memory after freeing it. It only looks at the blocks that it needs, so it can notice this later
than it happened.

## Ending

`API/System.h`.

| Function | What it does |
|---|---|
| `Exit(iExitCode)` | Terminates the process from anywhere. Destructors do not run |
| `Abort(sReason)` | Ends it as crashed, with a message |
| `ShutDown(bRestart)` | Turns the PC off, or restarts it. Returns at once: every window is [asked to close](../Kernel/HyperV.md#shutting-down) first, also those of this application |
| `Reboot()` | Restarts the PC, at once and without asking anybody. Save and close files first |

## Random numbers

`GetRandomBytes(pOut, uBytes)` gives random numbers that nobody can guess, for keys and passwords. The kernel makes them from the moments of
interrupts and from the `rdrand` of the processor. For a game, `rand()` is enough and faster.

## The memory of the PC

`GetMemoryInfo(&Info)` fills a `SYSMEMORYINFO`:

| Member | Meaning |
|---|---|
| `Physical.uBase`, `uExtended`, `uShadow`, `uTotal`, `uUnreserved` | What the BIOS reports, in bytes. `uExtended` is everything above 1 MB, also above 4 GB |
| `Status.uBytesTotal`, `uBytesUsed`, `uBytesFree` | What the kernel gives out |
| `uPageCount`, `uUsedPages`, `uManagerPages`, `uPageSize` | The same in pages of `uPageSize` (128) bytes |

The bytes are `ui64`: a PC can have more than 4 GB.

```cpp
#include "../../../Common/Application/API.h"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"

extern "C" int ApplicationMain(void)
{
	SYSMEMORYINFO Info;
	char sFree[32];
	GetMemoryInfo(&Info);
	printf("\n%s free", FriendlySize(sFree, sizeof(sFree), Info.Status.uBytesFree, 1));
	return 0;
}
```

## BIOS or UEFI

`IsUefi()` is `true` when the PC started TediOS with [UEFI](../Kernel/Boot.md#uefi).

## The version

`Common/OS.h` has `OS_NAME` and `OS_VERSION`, which `ver` displays.
