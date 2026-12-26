# Kernel

The kernel of TediOS is `KERNEL.BIN`, in `Source/Apps/Kernel/Source`. File systems, the network, the
desktops and the drivers for disks, screens and keyboards are in it. The [drivers](Drivers.md) for network cards and sound are files of their own, which it loads when the PC has the device. It is 64-bit, like the applications. These run in user mode, and ask it for everything with [system calls](../API/SystemCalls.md).

| Page | What is in it |
|---|---|
| [Changing the kernel](Extending.md) | A new system call or message, and the rules for kernel code |
| [Drivers](Drivers.md) | `System\Drivers`: how the kernel finds and loads them, and how to write one for a network card or a sound card |
| [Boot](Boot.md) | From the BIOS or UEFI to the kernel: CD, hard disk and USB stick |
| [Libraries](Libraries.md) | The files of applications and libraries, and how processes share libraries |
| [Scheduler](Scheduler-Design.md) | Threads, processes, waiting, and several CPUs |
| [Kernel on every CPU](Multi-CPU-Kernel-Design.md) | Design: locks, the big kernel lock, and spreading the interrupts |
| [A compiler in TediOS](Compiler-Design.md) | Design, not built yet: GCC inside of TediOS |
| [Simple File System](SFS-Format.md) | The format of the disks |
| [Disk cache](DiskCache.md) | What is read from the disks stays in memory, what is written waits there, `System\IOCache.yaml`, and syncing |
| [Networking](Networking.md) | The network cards and TCP/IP |
| [USB](USB.md) | Keyboards, mice, hubs and disks on USB |
| [Hyper-V and shutting down](HyperV.md) | The disks, keyboard, mouse, network adapter, heartbeat and shutdown of Hyper-V, and the power button |
| [VirtualBox](VirtualBox.md) | Mouse integration |
| [Forms: how it works](../Forms/Design.md) | Desktops and forms |

## The directories

| Directory | File | What it does |
|---|---|---|
| `Core` | `Start.asm` | The first code, system calls, interrupts and the switch between threads |
| | `Entry.cpp` | `main()`: starts all parts |
| | `Scheduler`, `Smp`, `ApStart.asm` | Threads and waiting, and the other CPUs |
| | `Loader` | Loads and runs applications: processes and their threads |
| | `Debugging` | Lets one process [stop another](#debugging-a-process), and look into it |
| | `ElfImage` | Reads the files of applications and libraries, and puts the addresses in them |
| | `Libraries` | Keeps the libraries that processes share |
| | `DriverLoader`, `Driver.h` | Finds and loads [drivers](Drivers.md), and what a driver needs |
| | `Pipes` | The text of a process, for the process that started it |
| | `Random` | [Random numbers](../API/System.md#random-numbers) that nobody can guess |
| | `SysCall` | Every system call |
| | `Paging`, `MemoryManager` | Address spaces, and the memory of the PC |
| | `GDT`, `IDT`, `ISR`, `IRQ` | Tables of the processor, errors of processes, interrupts |
| | `Acpi`, `Power` | The tables of the BIOS, the power button, and shutting down |
| | `BIOS` | Calls of the BIOS, for the screen and some disks |
| | `Efi` | What the loader for [UEFI](Boot.md#uefi) passed on, and restarting with the firmware |
| | `BSOD` | The blue screen |
| | `LineEditor` | Typing a line, with the last 10 lines |
| | `Processor`, `System`, `Startup`, `BootInfo.h`, `Ports.h` | Smaller things |
| `Drivers` | `Console`, `Consoles` | A text screen, and one for each process |
| | `GraphicsScreen` | Graphics modes, through VESA or on the screen of UEFI |
| | `TextScreen`, `Font8x16.h` | Text on the screen of UEFI, which has no text mode |
| | `PS2Controller`, `Keyboard`, `Mouse` | Input |
| | `Timer`, `Clock` | Milliseconds, and the date |
| | `SerialPort` | COM1 and COM2, and the log |
| | `IDE`, `AHCI`, `ATADisks`, `CDDrive`, `BiosDisks`, `PCI` | Disks |
| `FileSystems` | `SimpleFileSystem`, `CDFileSystem`, `FileManager` | Disks of TediOS, CDs, and the one that picks between them by the letter |
| | `DiskCache` | The [cache](DiskCache.md) under the file system |
| `USB` | `USB`, `Hub`, `UsbInput`, `UsbDisks`, and a file for each kind of controller | See [USB](USB.md) |
| `HyperV` | `VMBus`, `Integration`, `SyntheticDisks`, `SyntheticKeyboard`, `SyntheticMouse`, `SyntheticVideo` | See [Hyper-V](HyperV.md) |
| `Network` | `Network`, `TCP`, `UDP` | See [Networking](Networking.md) |
| `Desktop` | `Desktops` | Forms of several processes on one screen |
| `Sound` | `Mixer` | [Adds up](#sound) what the processes play |
| | `SoundCard`, `SoundDevice.h` | Feeds the sound card, and what its driver has to have |

## The start

`main()` starts the parts in this order, because each needs the ones before it:

1. The serial ports, for the log, and the consoles.
2. The processor and the memory manager.
3. GDT, IDT and ISR: from here, mistakes are reported. Then looking for other CPUs, paging, interrupts, system calls, the timer, the
   scheduler, the threads for consoles and ended processes, and the desktops.
4. The keyboard and the mouse. Interrupts are turned on.
5. ATA disks, the devices of Hyper-V, USB, other disks through the BIOS, the CD drive, and the file system.
6. The boot disk: the disk or CD that TediOS started from. If the kernel can not read it, `X:`, from the files that the [boot loader](Boot.md#when-there-is-an-x) left in memory.
7. The other CPUs, the thread that shuts down, then the network.
8. The shell, `Apps\shell.bxe` of the boot disk. After a crash it is started again. When it ends normally, the PC restarts.

A part that can not be missed ends in the blue screen when it fails. Disks, the CD drive, the mouse and the network are optional.

## Global objects

The kernel uses these everywhere:

| Object | What it is |
|---|---|
| `Console` | The console of the current process: `Console->PutS()`. `printf()` writes to it |
| `Serial` | The log: `Serial->Log()` |
| `KBD`, `Mouse`, `PS2`, `Editor` | Input |
| `Graphics` | The screen in graphics mode |
| `Mem`, `CPU` | The memory manager and the processor |
| `ATA`, `BIOSDisks`, `CD` | The physical disks |
| `SFS`, `CDFS`, `Files` | The file systems. `Files` is the one to use |

## Memory

Physical memory is mapped at its own address, for the kernel only: up to 512 GB of it (`MAX_MEMORY`). Every process has its own page tables,
with the same kernel part: everything of a process is in its own entry of the first table, the second 512 GB.

| Address | What is there |
|---|---|
| 0x00000000 | Not mapped, to catch `NULL` pointers |
| 0x00100000 | The kernel. It must end before 0x00400000 |
| 0x00400000 | Memory that the memory manager gives out (`BASE_MEMORY_ADDRESS`), up to the end of the memory of the PC |
| 0x8000000000 | The application, different for each process (`PROCESS_IMAGE_ADDRESS`) |
| 0x800FFF0000 | Its stack, until 0x8010000000 (`PROCESS_LIMIT_ADDRESS`) |
| 0x8010000000 | The [libraries](Libraries.md), at the same address in every process (`PROCESS_LIBRARY_ADDRESS`) |
| 0x8080000000 | The heap of the process (`PROCESS_HEAP_ADDRESS`) |
| 0xC000000000 | The pixels of its forms (`PROCESS_FORMS_ADDRESS`). The kernel uses the same memory |
| 0x10000000000 | The memory of the video card (`DEVICE_ADDRESS`), up to 32 MB (`DEVICE_MAX_BYTES`) |

There are four levels of page tables. The memory of the PC is mapped with pages of 2 MB, the first 2 MB and everything of a process with pages of
4 KB.

A PC with more than about 3 GB has a hole in its memory: the addresses below 4 GB are for its devices, and the rest of the memory is above that. The
memory manager takes every range of the memory map of the BIOS. It has an attribute for each of its pages, also in the hole, where they are
marked with `MEMORY_PAGE_ATTRIB_HARDWARE`. These are never given out, not mapped, and not counted. The attributes take 1/128 of the memory.

Some things must be below 4 GB, because they have only 32 bits:

| What | Why it is |
|---|---|
| The buffers of disk controllers and network cards (`DeviceAddress()`) | Drivers allocate them while the kernel starts, and `malloc()` gives out the lowest memory first. If one is not, the kernel stops with a message |
| The page tables while the BIOS is called, or another CPU starts | These are the tables of the kernel. `BIOS.asm` changes to them, as those of a process can be anywhere |
| The attributes of the memory manager | Until `Paging_Install()`, only the first 4 GB are mapped |

The space between the application and its stack is not mapped, so a stack that grows too large is caught. `malloc()` in the kernel gives out
multiples of 128 bytes (`MEMORY_MANAGER_PAGE_SIZE`), always the lowest free place that is large enough (`MemoryManager::FindFree()`).

When memory is taken away from a process, the other CPUs can still remember where it was. `Smp::FlushOthers()` makes them forget it before the
memory is used again.

## 64-bit

| What | How it works |
|---|---|
| System calls | `syscall` jumps to `syscall_entry` in `Start.asm`, still on the stack of the process. `swapgs` finds the kernel stack of the thread, and `sysret` goes back. `SysCall_InstallCpu()` sets this up on every CPU |
| 32-bit processes | There are none. The selector `0x1B` would be for their code, its entry in the GDT is empty |
| Switching | `SwitchTo()` in `Start.asm` changes the stack. The registers of the FPU and SSE are saved with `fxsave64`, and only when another thread uses them |
| Calling the BIOS | It only works in real mode. `BIOS.asm` goes from 64-bit to 32-bit, turns paging off, goes to 16-bit, and all the way back |
| The other CPUs | They start in real mode, and take the same way up in `ApStart.asm` |

## Sound

`Mixer` adds up the streams of all processes, see [Sound](../API/Sound.md) for what an application can do with them. Everything is locked with `gSoundLock`.

| Who plays | How |
|---|---|
| The sound card | The thread in `SoundCard` wakes every 10 ms, reads where the card is, and takes from the mixer what comes 50 ms later. The card is the clock then. If it has another rate, 48,000 for most that can not do 44,100, the thread converts. The card stops 2 seconds after the last stream |
| Nobody: there is no card, or it is stopped | The clock of the system says how many frames were played since the last time, and whoever uses a stream or listens first makes the mixer catch up. So a sound takes the time that it takes, whether somebody hears it or not |

One process can listen: it gets the sum too, for a file, or instead of the card like `rdpserv`. A card that stops by itself does not stop the streams: they go on with the clock, and the thread starts the card again
after 2 seconds.

## Disks of a process

`FileSystems/Drives` has the disks that [an application provides](../API/DriveServer.md), like `rdpserv` with the drives of a PC. `Files` gives it every call with a path on one of them.

- A call becomes a request, and its thread waits until the process has answered, for 60 seconds at most. The lock of the file systems, `gStorageLock`, is not held then:
  the process that answers may use other disks, and other processes too.
- The data is copied through memory of the kernel. A process can not give another one a pointer, and an answer can be anything: every length, name and size in it is checked.
- `gDrivesLock` is only held for looking something up. After each wait, the file is looked up again by its handle, because the disk can be gone.
- A handle of such a file has the bit 0x40000000, and a number that changes each time the place in the table is used again.
- Applications and libraries are read into memory first (`Core/LoadFiles`), before the loader takes its locks.

## Important constants

| Constant | Where | Value | Meaning |
|---|---|---|---|
| `TIME_SLICE` | `Core/Scheduler.h` | 10 | Milliseconds that a process runs while others are ready |
| `MAX_CPUS` | `Core/GDT.H` | 16 | The most CPUs that are used |
| `KERNEL_STACK_SIZE` | `Core/Loader.cpp` | 32768 | The stack of a thread while it is in the kernel |
| `PIPE_SIZE` | `Core/Pipes.h` | 16384 | Text of a process that waits to be read by another one |
| `WAITON_QUEUES` | `Core/Loader.cpp` | 64 | Queues for threads that wait for a `Mutex` or `Event` |
| `KERNEL_RESERVE` | `Core/Paging.cpp` | 1 MB | Memory that processes do not get, so that the kernel can go on |
| `BINARY_MAX_LIBRARIES` | `SysCall.H` | 32 | [Libraries](Libraries.md) in one process |
| `TIMER_PERIOD` | `Core/Smp.cpp` | 5 | Milliseconds between the timer interrupts of the other CPUs |
| `LINE_HISTORY_SIZE`, `LINE_HISTORY_LENGTH` | `Core/LineEditor.h` | 10, 255 | The lines that the prompt remembers, and their length |
| `SOUND_MAX_STREAMS`, `SOUND_MAX_BUFFER` | `SysCall.H` | 64, 220500 | Streams of all processes, and the frames of one: 5 seconds |
| `LISTEN_FRAMES` | `Sound/Mixer.cpp` | 22050 | What the process that hears everything can be late: half a second |
| `MAX_EVENTS` | `Desktop/Desktops.cpp` | 64 | Events that wait for one process. Then the oldest ones are dropped |
| `MAX_FORM_SIZE` | `Desktop/Desktops.cpp` | 4096 | Pixels on a side of a form |
| `HOSTED_KEYS` | `Drivers/Consoles.h` | 32 | Keys that wait for a process in a hosted console |
| `MAX_GRAPHICS_MODES` | `Drivers/GraphicsScreen.h` | 48 | Screen sizes that are listed |
| `ATA_TIMEOUT`, `CD_TIMEOUT` | `Drivers` | 2000, 10000 | Milliseconds to wait for a disk or a CD |
| `COMMAND_TIMEOUT`, `COMMAND_TRIES` | `Drivers/AHCI.cpp` | 10000, 3 | The same for one command of a SATA drive in milliseconds, and how often a disk command is tried |
| `AHCI_CONTROLLERS`, `AHCI_PORTS` | `Drivers/AHCI.cpp` | 4, 32 | SATA controllers, and the drives on all of them |
| `COMMAND_TIMEOUT`, `FLUSH_TIMEOUT` | `Drivers/NVMe.cpp` | 10000, 30000 | Milliseconds until the controller of an NVMe disk is reset because it does not answer |
| `NVME_CONTROLLERS`, `NVME_DISKS` | `Drivers/NVMe.cpp`, `NVMe.h` | 8, 16 | NVMe controllers, and the disks on all of them |
| `SFS_CACHE_BLOCKS` | `FileSystems/SimpleFileSystem.h` | 32 | Blocks of directories and of the map that stay in memory |
| `IOCACHE_DIRECT_BYTES`, `IOCACHE_RUN_SECTORS` | `FileSystems/DiskCache.h` | 256 KB, 256 | Reads and writes that skip the [cache](DiskCache.md), and the most it writes at once |
| `BIOSDISK_MAX_DISKS` | `Drivers/BiosDisks.h` | 8 | Disks that are used through the BIOS |
| `CACHE_LINES`, `LINE_SECTORS` | `Drivers/BiosDisks.cpp` | 64, 16 | Their cache: 512 KB |

Those of the network are in [Networking](Networking.md#constants).

## Disks

IDE disks, and SATA disks in IDE mode, have a driver of their own (`IDE.cpp`, `ATADisks.cpp`). It uses DMA when the controller and the disk can,
in pieces of 128 sectors through one buffer of 64 KB, and waits for the interrupt of the controller. Without DMA the
processor copies the data. It also does that when a DMA command fails. If that works, the channel does not use DMA any more. If it fails
too, it is a bad sector, and DMA stays on.

SATA drives on a controller in AHCI mode are used by `AHCI.cpp`. Each SATA disk is a channel of its own in `ATADisks`: 0 and 1 are the IDE channels, also on
a PC without IDE, and the SATA disks come after them. So the file system, `diskman`, `format` and the installer use them like any other disk. `CDDrive` uses the first
SATA CD or DVD drive if there is none on IDE.

- One command at a time, of up to 128 KB, through one buffer. The controller sends its interrupts as messages (MSI) to the first CPU. If it can not do
  that it uses its interrupt line, which it can share with USB and network cards (`IRQ_InstallPci()`). Without either, or if no interrupt ever arrives, the driver polls.
- A command that fails is tried again, up to 3 times. The driver restarts the port before that, and resets the drive if it does not answer.
- The BIOS uses the same controller, and can not anymore once the driver has it. A call to the BIOS for one of these disks could hang or write to
  memory. So `BiosDisks::Initialize()` reads what it needs before `AHCI::Initialize()`, and `BiosDisks::Choose()` then leaves out the disks of these controllers. Keep that
  order in `Core/Entry.cpp`.
- Not used: controllers in RAID mode (the BIOS still uses those), disks with sectors of 4096 bytes that do not emulate 512, several
  disks on one port, and disks that are connected after the start.

NVMe disks, in an M.2 slot or on a card, are used by `NVMe.cpp`. It is one driver for all brands: the standard says how the controllers work. The disks are channels after those of SATA.
It is in the kernel and not a file in `System\Drivers`, because it is needed to read that directory.

- A controller has queues in memory: the driver writes a command of 64 bytes into one, and the controller its answer into another. There is one pair for commands about the controller, and one for
  reading and writing. One command at a time, of up to 128 KB or what the controller can do, through one buffer.
- The interrupts are messages to the first CPU, MSI-X or MSI. Without them, the driver uses the interrupt line, and polls without that. `PCI::EnableMsiX()` works for other devices too.
- A command that fails is tried up to 3 times, unless the controller says that this has no use. If there is no answer, the controller is turned off and on, and gets new queues. If it does not
  come back from that, its disks give errors, and the rest of the system goes on.
- Like with SATA, the BIOS can not use the disks anymore once the driver has the controller.
- `NVMe::Stop()` tells the controllers before a restart or before the power is turned off, after the disks have written what is in their cache. Without that, a disk counts an unsafe shutdown.
- Not used: disks with sectors of 4096 bytes (nearly all have 512, or can be set to it with a tool of the manufacturer), the part of a disk after 2 TB, several commands at once, and controllers in RAID
  mode ("RST" or "VMD"), which hide the disks.
- Tested in VirtualBox: started from, installed on, with MSI-X and with the interrupt line, and with a test build where commands got lost or failed. Not yet on a real PC.

USB disks are channels too, see [USB](USB.md#devices), and so are the disks on a SCSI controller of [Hyper-V](HyperV.md#the-disks). They get the next free channel when they are found.

Before a restart or before the power is turned off, `ATADisks::Finish()` tells every disk to write what is in its own cache.

Other disks that the BIOS knows are used through the BIOS (`BiosDisks.cpp`). The kernel goes back to real mode for each call, so it keeps what it
read last. `BIOSDISK_INSTEAD_OF_ATA` in `BiosDisks.h` uses the BIOS for every disk, to test this without a USB stick.

## Debugging a process

`Debugging.cpp` has the `SYS_DEBUG_*` calls for [`ProcessDebugger`](../API/Debugging.md). `gProcessLock` protects its sessions.

- **Stopping**: the threads stop at the way back to user mode: after an interrupt, or at the end of a system call. There they wait for `PROCESS::Resumed`. One that waits in a system call stays
  there, and stops when it comes back.
- **Breakpoints** are `int 3`. The gate of interrupt 3 is the only one of the exceptions that an application can use by itself.
- **Steps** set the trap flag. With a range, the handler lets the thread go on as long as it is inside, without asking the debugger: a line can have thousands of instructions. `sysret` with that flag
  would trap before the first instruction of the application, so `Start.asm` returns with `iretq` then.
- **Writing to code** gives the process a copy of the page, since processes share the pages of applications and libraries.
- **A crash** is reported before `CrashProcess()`, with the stack as it was.

## When something goes wrong

A process that does something wrong is terminated with `CrashProcess()`, and everything goes on. The same in the kernel is `BSOD()`: the blue screen,
with the registers and the return addresses of the last functions, also in the log. The other CPUs are stopped, and the PC has to be restarted.

To find the function of an address of the kernel:

```bat
x86_64-elf-objdump -d -C Obj\KERNEL\Loader.o
```

Scroll Lock writes every thread to the log, with what it waits for and the system call that it is in. That tells why something hangs.
