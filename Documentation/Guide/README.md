# TediOS developer guide

TediOS is an operating system for the PC, written in C++ and assembly. It needs a 64-bit processor: the kernel and the programs are 64-bit. It has its own boot loader, kernel and file system, runs
programs in user mode on every CPU, and has TCP/IP and a desktop with windows. It started as a way to reverse SHA1 hashes on bare metal,
without the overhead of an operating system. Pre-emptive scheduling turned out to be better than expected.

This guide is for writing programs for it, and for changing it.

## Where to start

| You want to | Read |
|---|---|
| Write a program with windows | [Building](Building.md), [Running](Running.md), [Your first app](FirstApp.md), then [Forms](../Forms/README.md) and [Controls](../Controls/README.md) |
| Write a program for the command line | [Building](Building.md), [Running](Running.md), [Your first app](FirstApp.md#a-program-for-the-command-line), then the [API](../API/README.md) |
| Put TediOS on a PC | [Installing](Installing.md) |
| Change the kernel | [Building](Building.md), then [Kernel](../Kernel/README.md) |

Everything about the kernel can be skipped when writing a program.

## Contents

### Guide

| Page | What is in it |
|---|---|
| [Building](Building.md) | The tools, the batch files, the folder `FileSystem` |
| [Installing](Installing.md) | Virtual machines, a USB stick, a hard disk, the drive letters |
| [Running and debugging](Running.md) | Emulators, the log, crashes, putting a new program in a running TediOS |
| [Your first app](FirstApp.md) | Step by step: a program with a form, and one for the command line |
| [Programming for TediOS](Programming.md) | What every program has to know: the compiler, memory, limits, paths |
| [Code style](CodeStyle.md) | Names, files and comments |
| [The shell](Shell.md) | All commands, variables, `AUTOEXEC.BAT` |
| [Setting up the network](Network.md) | A fixed address, the gateway and the DNS servers |
| [Desktop](Desktop.md) | The desktop, its shortcuts and its menu |
| [Programs](Programs.md) | Every program that comes with TediOS, and what its source shows |
| [Source map](SourceMap.md) | What is in each folder |

### [Forms](../Forms/README.md)

| Page | What is in it |
|---|---|
| [Application](../Forms/Application.md) | Running the program, long work |
| [Form](../Forms/Form.md) | Windows |
| [Events](../Forms/Events.md) | `Component` and `EventHandler` |
| [Layout](../Forms/Layout.md) | Positions and anchors |
| [Dialogs](../Forms/Dialogs.md) | `MessageBox`, `InputBox`, the file dialogs, and your own |
| [Painter](../Forms/Painter.md) | Drawing, icons, and all colors |
| [Custom controls](../Forms/CustomControls.md) | A control of your own |
| [Drag and drop](../Forms/DragAndDrop.md) | Inside a form |
| [How it works](../Forms/Design.md) | The design, down to the kernel |

### [Controls](../Controls/README.md)

[Control](../Controls/Control.md), [Button](../Controls/Button.md), [CheckBox](../Controls/CheckBox.md),
[ComboBox](../Controls/ComboBox.md), [ConsoleView](../Controls/ConsoleView.md), [ImageBox](../Controls/ImageBox.md),
[Label](../Controls/Label.md), [ListBox](../Controls/ListBox.md), [Menus](../Controls/Menu.md), [Panel](../Controls/Panel.md),
[Picture](../Controls/Picture.md), [ProgressBar](../Controls/ProgressBar.md), [ScrollBar](../Controls/ScrollBar.md),
[StatusBar](../Controls/StatusBar.md), [TextBox](../Controls/TextBox.md), [TextEditor](../Controls/TextEditor.md),
[Timer](../Controls/Timer.md), [TreeView](../Controls/TreeView.md)

### [API reference](../API/README.md)

| Page | What is in it |
|---|---|
| [Console](../API/Console.md) | Text on the screen, `printf()` |
| [Keyboard](../API/Keyboard.md), [Mouse](../API/Mouse.md) | Input without forms |
| [Files](../API/Files.md), [Disks](../API/Disks.md) | `File`, `FileSystem`, the physical disks |
| [Programs](../API/Programs.md) | Arguments, starting other programs, variables, paths |
| [Threads](../API/Threads.md) | Threads, `Mutex`, `Event`, atomic functions |
| [Settings](../API/Settings.md), [Preferences](../API/Preferences.md) | What one program keeps, and what all programs share |
| [Memory and system](../API/System.md) | The heap, `Exit()`, the memory of the PC |
| [Time](../API/Time.md) | The clock and waiting |
| [Network](../API/Network.md) | TCP, UDP, names, ping |
| [Serial ports](../API/SerialPort.md) | COM1 and COM2 |
| [Graphics](../API/Graphics.md) | The whole screen, without forms |
| [Desktop and windows](../API/Desktop.md) | What the Forms library is built on |
| [Text and numbers](../API/Text.md) | Strings, formatting, math |
| [System calls](../API/SystemCalls.md) | All of them, with their structures |

### [Libraries](../Libraries/README.md)

| Page | What is in it |
|---|---|
| [Imaging](../Libraries/Imaging.md) | PNG and BMP pictures, icons, saving |
| [Data](../Libraries/Data.md) | JSON, YAML and XML |
| [Zip](../Libraries/Zip.md) | Zip files |
| [Game](../Libraries/Game.md) | What games need: frames, held keys, sprites, several CPUs |
| [Cards](../Libraries/Cards.md) | Card games for one player |
| [Game3D](../Libraries/Game3D.md) | 3D objects |
| [Packets](../Libraries/Packets.md) | Messages over TCP |
| [Associations](../Libraries/Associations.md) | Which program opens a file, "Open with" |
| [UI](../Libraries/UI.md) | Drawing the whole screen yourself |
| [SHA1 and CRC-32](../Libraries/Hashes.md) | Hashes |
| [Crypto](../Libraries/Crypto.md) | Keys, signatures and encryption |

### [Kernel](../Kernel/README.md)

| Page | What is in it |
|---|---|
| [Overview](../Kernel/README.md) | The parts, the start, memory |
| [Changing the kernel](../Kernel/Extending.md) | A new system call, driver or command |
| [Boot](../Kernel/Boot.md) | The boot loader and the images |
| [Scheduler](../Kernel/Scheduler-Design.md) | Processes, threads and CPUs |
| [Simple File System](../Kernel/SFS-Format.md) | The format of the disks |
| [Networking](../Kernel/Networking.md) | The drivers and TCP/IP |

### [Protocols](../Protocols/FileServ-Protocol.md)

| Page | What is in it |
|---|---|
| [FileServ protocol](../Protocols/FileServ-Protocol.md) | Files over the network: `fileserv`, `tft` and FileTransfer. For `scp` and `sftp`, see [`sshserv`](Programs.md#sshserv) |
| [Serial file transfer](../Protocols/Serial-Transfer.md) | `comrecv` and `SendFile` |

## License

MIT, see the file `LICENSE`.
