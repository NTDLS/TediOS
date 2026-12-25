# Changing the kernel

## Rules for kernel code

- **Other CPUs run kernel code at the same time.** All data that more than one thread can use needs a lock. On its own CPU, kernel code is never interrupted by another thread.
- **Take the lock of the part that you change**, with `MutexGuard Guard(&gStorageLock);`: `gStorageLock` for disks and files, `gNetworkLock` for the network, `gDisplayLock` for the screen, desktops and
  forms, `gPipesLock` for pipes, `PROCESS::Lock` for the memory and the variables of a process. A `MUTEX` is for code that may wait. A `KLOCK` is for a few instructions, and for data that an interrupt
  handler uses.
- **Take locks in their order**, which is in `Locks.h`. The other way around, two threads wait for each other forever. The kernel stops with a message for a wrong `KLOCK`, but not for a wrong `MUTEX`. See
  [The order of the locks](Multi-CPU-Kernel-Design.md#the-order-of-the-locks).
- **Code that waits can come back to another world.** `Scheduler::Wait()` keeps the `MUTEX`es of the thread. Code that gives one back to wait has to check everything again.
- **Interrupt handlers can come at any time.** Data that they share needs a `KLOCK`: turning interrupts off only keeps out the ones of this CPU. A handler never waits: it
  wakes a queue with `Scheduler::WakeAll()`.
- **Never wait in a loop.** Use `Scheduler::Wait()` on a `WAITQUEUE`, or `Scheduler::Sleep()`. [Scheduler](Scheduler-Design.md#waiting) has the
  pattern. `Delay()` is only for microseconds that a device needs.
- **Never trust a pointer of a process.** Check all of it before using it. Copy what is used more than once: another thread of the process can
  change it meanwhile.
- **A stack is 32 KB**, and that of some kernel threads 16 KB. Large buffers go on the heap, or are `static` where a lock keeps others out.
- **There are no constructors of globals.** Objects are made with `calloc()` in `main()`, and have an `Initialize()`.
- **No `float` or `double`.** Their registers belong to the process that called the kernel. The compiler refuses them.
- Memory from `malloc()` can be `NULL`. `new` does not exist in the kernel.

## A new system call

1. **`Source/Common/SysCall.H`**: add the number to `SYSCALLNUMBER`, at the group where it belongs, with its parameters and result as a comment.
   Add its structures. Raise `SYSCALL_VERSION`. A call for disks or files has to be before `SYS_DIR_READ`: the kernel locks the disks for the
   numbers from `SYS_ATA_GETCHANNELCOUNT` to there. Without the lock, two processes at once can damage a disk.

   ```cpp
   SYS_TIME_GETUPTIME,			//(SYSUPTIME *pOut) -> bool, how long the PC has been on
   ```

2. **`Source/Apps/Kernel/Source/Core/SysCall.cpp`**: add a `case`. The parameters are `uP1` to `uP5`, the result is `uResult`. Check every pointer
   first: `RequireText()` for text, `RequireOutput()` with the size for what the kernel writes, and `RequireInput()` for what it only reads.
   A wrong one terminates the process. `RequireOutput()` also refuses the code of a [library](Libraries.md), which every process shares.

   ```cpp
   case SYS_TIME_GETUPTIME:
   	RequireOutput(r, uP1, sizeof(SYSUPTIME));
   	uResult = GetUptime((SYSUPTIME *)uP1);
   	break;
   ```

   Calls for disks and files have `gStorageLock` already, and those for the network `gNetworkLock`. For all others, the function that does the work takes the lock that it needs.

3. **`Source/Common/Application/API`**: add a function to the header where a programmer would look for it, and its source:

   ```cpp
   bool GetUptime(SYSUPTIME *pOut)
   {
   	return SysCall(SYS_TIME_GETUPTIME, (uintptr_t)pOut) != 0;
   }
   ```

4. Build everything with `Build.bat`. All applications need the new version, also those on the disk: run `install` again.
5. Add it to [System calls](../API/SystemCalls.md), and the function to its page of the API.

The kernel only fills in buffers of the caller. It never returns a pointer to its own data, and never calls a process.

In the kernel, `uP1` to `uP5` are `uintptr_t`, as they can be addresses. Never keep an address in a `uint`.

Before adding one, look whether the application library can do it with what there is. `Mutex`, for example, only calls the kernel when a thread has to
wait.

## Physical addresses

Devices, page tables and the BIOS use physical addresses, the kernel uses pointers. `Paging.H` has the functions between them. Use these and not
a cast, so that only one place knows where the memory is:

| Function | For |
|---|---|
| `PhysicalToPointer(uPhysicalAddress)` | Memory that the BIOS or a table of the hardware points at |
| `PointerToPhysical(pMemory)` | The entry of a page table, CR3 |
| `DeviceAddress(pMemory)` | A buffer that a device reads or writes by itself. 32 bits, that is all the devices take: allocate it when the driver starts, so that it is below 4 GB |

## A new network card

Its driver is a directory in `Source\Drivers`, and nothing in the kernel changes: see [Drivers](Drivers.md#a-new-driver). It fills in a `NETDEVICE` from `Network/NetDevice.h`:

| Member | What it has to do |
|---|---|
| `sName`, `uMac`, `uIOBase`, `uIrq` | What it found. `NO_IRQ` if it has no interrupt: it is then polled |
| `uQueues`, `bParallel` | For a card that sorts the received frames into queues, one for each [lane](Networking.md#lanes). `bParallel`: several CPUs can call the driver at once, each for another queue. Leave both at 0 otherwise |
| `EnableInterrupts(uQueue)` | Lets the card interrupt when a frame arrives, at once if one came since `Acknowledge()`. After each round of a network thread |
| `bOwnInterrupts` | It has no IRQ, the driver calls `Network::Interrupt(uQueue)` itself |
| `DisableInterrupts(uQueue)` | In the interrupt handler, on any CPU: the card lets go of its line. `NULL` if that is not one single write, then the line is masked instead, which does not work in Hyper-V |
| `Acknowledge()` | Clears the reasons for the interrupt |
| `Send(pFrame, uLength, uQueue)` | Sends a frame. `uQueue` is the lane that sends, also with `uQueues` 0. Frames are up to `ETH_MAX_FRAME` (1514) bytes, and shorter ones than `ETH_MIN_FRAME` (60) are padded |
| `Receive(pOut, uQueue)` | Copies one frame and returns its size, 0 if there is none |

The first card that works is used. The network threads and system calls
call the driver, never an interrupt handler, except for `DisableInterrupts()`. That runs without a lock, so a card that needs two steps for a register, a port for its number and one for its value, must not use those.
`PCI::PowerOn()` wakes a card with PCI Express. A card whose registers are memory has them at `PCI::MemoryBase()`,
and `Paging_MapRegisters()` makes a page of them available.

## A new sound card

This is a [driver](Drivers.md#a-new-driver) too. It fills in a `SOUNDDEVICE` from `Sound/SoundDevice.h`:

| Member | What it has to do |
|---|---|
| `sName` | For `play volume` and the log |
| `uRate` | Frames in a second. If the card can do `SOUND_RATE`, use that |
| `pRing`, `uFrames` | The memory that the card plays again and again, at least `SOUNDDEVICE_MIN_FRAMES` frames of two `short` |
| `Start()` | Plays the ring from its first frame on |
| `Stop()` | |
| `GetPosition()` | The frame that is played now |
| `Watch()` | Every second while it plays, for example for a socket with headphones. Can be `NULL` |

It needs no interrupt. The [thread](README.md#sound) of the kernel fills the ring.

## A driver in the kernel

For what is needed to get to the disk with `System\Drivers`, and for the screen and the keyboard. Everything else is better as a [file](Drivers.md).

1. A class or namespace in `Drivers`, with an `Initialize()` that returns `false` when the device is not there.
2. Start it in `main()` in `Core/Entry.cpp`, with `BeginInitText()` and `EndInitText()`. With `CriticalInit()`, or `true` as the last parameter of
   `EndInitText()`, the kernel stops when it fails.
3. For an interrupt, install a handler with `IRQ.H`: `IRQ_Install_Handler()` for an IRQ, `IRQ_InstallPci()` for the line of a PCI device, which others can share, `IRQ_AllocateVector()` for a device that sends its interrupts itself, like a PCI device after `PCI::EnableMsi()`. It clears the interrupt and wakes a
   queue. It can run on any CPU, and on two at once while `IoApic::SetTarget()` moves it. `cpuinfo` displays it, and `cpuinfo /shuffle 60` tests that.
4. System calls for it, see above. What a process opens has to be closed when it exits: the end of a process in `Loader.cpp` does that for files,
   ports and connections.

## A new command of the shell

Commands are in `Source/Apps/Shell`, see [The shell](../Guide/Shell.md#in-the-source). A process of its own is better for nearly everything.

## Testing

- `Serial->Log()` writes to the [log](../Guide/Running.md#the-log), also where nothing can be displayed.
- `procstress` starts, kills and crashes processes from many threads, and `iostress` and `sqlstress` use the files, and `netstress` the network. Run them after every change of the kernel.
- Test with one and with several CPUs: `Emulators\HyperV\Run.bat --cpus 1`, and without.
- `ps` before and after displays threads and memory that were not freed. `memory` does too.
- `desktoptest`, `vidtest` and `formtest` test the desktop, graphics and forms. `hashcol` keeps every CPU busy.
- Bochs has a debugger, and the network card NE2000 that Hyper-V does not have.
