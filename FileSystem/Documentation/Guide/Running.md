# Running and debugging

## Hyper-V

| Command | What it does |
|---|---|
| `BuildAndRunHyperV.bat` | Builds everything, and starts the machine `TediOS` from the CD |
| `Emulators\HyperV\Run.bat` | Starts it without building |
| `Emulators\HyperV\Run.bat --from-disk` | Starts it from its hard disk, after `install`. The CD stays in the drive |
| `Emulators\HyperV\Run.bat --cpus 1` | With one processor. 4 if not given |
| `Emulators\HyperV\Run.bat --change-cd`, `BuildAndChangeCD.bat` | Gives the running machine the new CD |
| `Emulators\HyperV\Run.bat --legacy-network` | With the legacy network adapter, which is much slower, to test its driver |
| `Emulators\HyperV\Run.bat --no-window` | Does not open its screen |
| `Emulators\HyperV\Run.bat --name <name>` | Another machine, next to `TediOS` |

The machine is made the first time, and restarted if it is running. Options can be combined. Windows asks for permission, unless you are
a member of the group "Hyper-V Administrators".

It gets a network adapter on the "Default Switch", which also reaches the internet. If `ipconfig` displays no address, the DHCP server of Windows may have stopped answering. Restarting
Windows starts it again. A machine that has the legacy adapter gets the normal one in its
place, on the same switch.

The mouse enters and leaves the window by itself. Only a game that captures it needs a click in the window, and Ctrl+Alt+Left Arrow gives it back to
Windows.

"Shut Down" in Hyper-V Manager and `Stop-VM` close the forms first, so that you can save your work. They wait 15 seconds for that. See
[Shutting down](../Kernel/HyperV.md#shutting-down).

### Generation 2

These commands make a generation 1 machine, which starts with a BIOS. To start with UEFI, make a machine yourself in Hyper-V Manager: generation 2, with `Images\TediOS.iso` as its CD and an empty disk. In its
settings:

- Under "Security", turn off Secure Boot.
- Under "Firmware", move the hard disk to the top, then the CD, and the network adapter last. With the network first, it displays "Start PXE over IPv4" and waits a minute before it tries the CD.

It then starts Setup from the CD while the disk is empty, and from the disk after that.

## VirtualBox

| Command | What it does |
|---|---|
| `BuildAndRunVirtualBox.bat` | Builds everything, and starts the machine `TediOS` from the CD |
| `Emulators\VirtualBox\Run.bat` | Starts it without building |
| `Emulators\VirtualBox\Run.bat --from-disk` | Starts it from its hard disk, after `install` |
| `Emulators\VirtualBox\Run.bat --usb` | Starts it from the USB image, as a USB stick. With UEFI: the BIOS of VirtualBox can not start from USB |
| `Emulators\VirtualBox\Run.bat --uefi` | With UEFI instead of a BIOS |
| `Emulators\VirtualBox\Run.bat --nvme` | With the hard disk as an NVMe disk instead of a SATA disk. With UEFI: the BIOS of VirtualBox can not start from one. Add `--from-disk` after `install` |
| `Emulators\VirtualBox\Run.bat --cpus 1` | With one processor. 4 if not given |
| `Emulators\VirtualBox\Run.bat --no-window` | Does not open its screen |
| `Emulators\VirtualBox\Run.bat --name <name>` | Another machine, next to `TediOS` |

The machine is made the first time, and restarted if it is running. Options can be combined. It does not need the rights of an administrator.

It has what Hyper-V does not: a SATA disk and CD drive in AHCI mode, NVMe, and USB. The USB stick is made
from the image again at each start, so what was written to it is lost.

The mouse enters and leaves the window by itself, with [mouse integration](../Kernel/VirtualBox.md). That also works in a machine that you made yourself, with its normal PS/2 mouse. Only a
game that captures the mouse needs a click in the window, and the right Ctrl key gives it back to Windows. *Input > Mouse Integration* in the menu of VirtualBox turns it off.

It has a sound card, Intel HD Audio. In a machine that you made yourself, AC'97 works too. `play tone 440 1000` tries it.

In your own machine, choose *System > Acceleration > Paravirtualization Interface > Minimal*. VirtualBox then tells how fast the CPU is. Without it, TediOS has to measure that at the start,
and if the PC is busy at that moment, its clock can be some percent wrong until the next start.

- TediOS gets the address 10.0.2.15. Port 12424 of Windows leads to its port 2424, like in Bochs, so `tft -s 127.0.0.1:12424 ls C:\` reaches `fileserv`.
- A machine that you make yourself needs a type with 64 bits, like "Other Windows (64-bit)". With one of 32 bits, UEFI does not find the boot loader and says "Not Found".
- UEFI does not follow the boot order of the machine. So the variables that it remembers are erased at each start, and the CD drive is empty with `--uefi --from-disk`.

## Bochs

`BuildAndRunBOCHS.bat` builds everything and starts it in Bochs. Bochs is slower, but has a debugger. It makes two empty disks in
`Emulators\BOCHS` if they are missing. Its settings are in `Emulators\BOCHS\Bochs.bxrc`.

- Ctrl and the middle button give the mouse to TediOS, and take it back.
- Close Bochs before building again: it keeps the CD image open.
- TediOS gets the address 10.0.2.15. Port 12424 of Windows leads to its port 2424, so `tft -s 127.0.0.1:12424 ls C:\` reaches
  `fileserv`.

## The log

The kernel writes a log to the first serial port (COM1, 115,200 bits per second). It has all text of the screen, also of applications on the
desktop and while an application uses graphics, and lines that start with `[Kernel]`: applications that start and exit, crashes, and drivers.

| Where | File |
|---|---|
| Hyper-V | `Emulators\HyperV\TediOS.log`. `BuildAndRunHyperV.bat` also displays it until the machine is turned off |
| VirtualBox | `Emulators\VirtualBox\TediOS.log`. `BuildAndRunVirtualBox.bat` also displays it until the machine is turned off |
| Bochs | `Emulators\BOCHS\TediOS.log` |

**[Visual Dev](VisualDev.md#debugging) has a debugger**, for applications that were built with it. For all others, `printf()` is how to debug one, also with forms. The text goes to the log, although an application on the desktop has no screen
for it. In the kernel, `Serial->Log()` writes to the log only.

The log stops while an application uses COM1, like `comrecv` does.

## When a process crashes

The kernel terminates the process, and goes on. The screen of the application and the log say why: the kind of error, the address of the
instruction, the registers, and for a page fault the address that it tried to read or write.

To find the function, look the address up in the file of the application. For an address in a library, the kernel also displays which one, and where in
it, like `FORMS.BXL, at 0x1234`: look for 0x1234 in the file of the library. Run this in the directory of TediOS:

```bat
x86_64-elf-addr2line -f -C -e FileSystem\System\Libraries\FORMS.BXL 0x1234
x86_64-elf-objdump -d -C FileSystem\Apps\Notepad.bxe
```

The first displays the name of the function, and the second all code with its addresses.

Often, a few lines of `printf()` are faster. The most common causes:

| Cause | What happens |
|---|---|
| A pointer that is `NULL` or was never set | `Page Fault`, with an address near 0 or a strange one |
| A global object with a constructor | Its members are 0 and it has no virtual functions. See [Programming](Programming.md#no-global-objects) |
| A buffer that is too small | Anything, often later |
| A large array on the stack of a thread | `Page Fault`: a stack is 64 KB |
| Recursion that does not stop | `Stack Overflow`, when the stack of `ApplicationMain()` reaches 8 MB |
| A division by 0 | `Division By Zero` |

When the kernel itself fails, the screen displays the reason and the registers, and the PC stops. That is always a bug in the kernel.

## A new application in a running TediOS

Starting again after every change is not needed.

**Over the network.** The fastest way. On TediOS, run `fileserv`: it displays its address, and runs until Ctrl+C. On Windows:

```bat
Tools\Bin\tft -s 192.168.1.50 put -y FileSystem\Apps\MyApp.bxe C:\Apps
```

`Tools\Bin\FileTransfer.exe` does the same with windows. On the desktop, start *Cmd* from the Task menu and run `fileserv` there. See
[FileServ protocol](../Protocols/FileServ-Protocol.md).

When [`sshserv`](Applications.md#sshserv) runs, the `scp` of Windows does it too, encrypted:

```bat
scp FileSystem\Apps\MyApp.bxe tedios@192.168.1.50:C:/Apps/
```

To get it from TediOS instead, use its own [`scp`](Applications.md#scp), if the PC has an SSH server.

**From the CD**, in Hyper-V: run `BuildAndChangeCD.bat`. Then start the application with `d:\apps\myapp`, or copy all of them to the disk with
`install`. An application that is also in `C:\Apps` starts from there first. Right after the change, the drive can report for a moment that it
is empty.

**Over a serial port**, also on a real PC without a network:

1. On TediOS, run `comrecv myapp.bxe`. Without a path, the file goes to the current directory.
2. On Windows, run `SendFile.bat FileSystem\Apps\MyApp.bxe`. It uses COM2 of the running Hyper-V machine, or else the only serial port of
   the system. `SendFile.bat <file> COM3` picks another one.

A cable between two PCs has to be a null modem cable. It sends about 11 KB a second, and every part is checked. The file is only saved
when all of it has arrived. Ctrl+C stops it on either side. This does not work in Bochs, which waits until the other end connects.

## A process that hangs

| What to do | How |
|---|---|
| Stop it | Ctrl+C, if it looks at [Keyboard::KillCommand()](../API/Keyboard.md#ctrlc) and has no forms. Close the others |
| Leave it | Alt+F1 goes to the first shell, also from the desktop. When the desktop starts with TediOS, `start` applications from *Cmd* instead |
| End it | `ps` displays all processes, `kill <id>` terminates one |

## Applications that test TediOS

| Application | What it tests |
|---|---|
| `formtest` | Every control and dialog of the Forms library |
| `desktoptest` | The desktops of the kernel, without the library |
| `vidtest` | Graphics, the keyboard and the mouse |
| `datatest` | The readers for JSON, YAML and XML, `setjmp()`, the heap with several threads, and copying, moving and deleting in a directory on `C:` |
| `sqltest` | SQLite, the C functions under it, a process that exits in a transaction, and a stack that grows |
| `iostress` | The speed of files, without and with the write cache |
| `sqlstress` | SQLite under load: many processes and threads, killed processes, random statements, and leaks |
| `procstress` | Processes, pipes, consoles and forms under load, on every CPU |
| `netstress` | TCP connections of the system to itself, many at once, on every CPU. `netstress /server` waits for another system, to test the network card |
| `hashcol abc` | Threads on every CPU |

`@Crash` and `@Crash2` in the shell crash it on purpose, the second one on another CPU. The kernel displays why and starts the shell again.
`prints` prints a lot of text.

`ATA_DESTRUCTIVE_TEST` in `Source\Apps\Kernel\Source\Core\Entry.cpp` is a test of the disk driver, off by default. Defining it
**overwrites the first ATA disk** at every start.
