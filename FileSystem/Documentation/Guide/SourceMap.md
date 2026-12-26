# Source map

```
Build.bat, BuildTools.bat, ...   See Building
Emulators                        The settings and logs of Bochs and Hyper-V
FileSystem                       What is on the disks of TediOS
    Documentation                This
Images                           The boot loaders, and the CD and USB images
Obj                              Compiled objects, can be deleted
Source
    Apps                         A directory for each application
        Kernel                   The operating system itself
        Shell                    The command line
        VisualDev                Two applications: the IDE, and vdbuild in Compiler
        ...
    Common                       What applications share
        Application              The library for applications: the start, and API
        Forms                    Forms and controls
        ...
Tools                            The tools for Windows, in C#
```

## Source\Apps\Kernel\Source

| Directory | What is in it |
|---|---|
| `Core` | The processor, memory, applications, threads, system calls, the start |
| `Drivers` | Those that are always needed: the screen, keyboard, mouse, timer, serial ports, disks |
| `FileSystems` | The [Simple File System](../Kernel/SFS-Format.md), the one of CDs, open files, and `Drives`: the [disks that a process provides](../API/DriveServer.md) |
| `HyperV` | The disks, keyboard, mouse, heartbeat and shutdown of [Hyper-V](../Kernel/HyperV.md) |
| `Network` | TCP/IP, and what the driver of a network card has to have |
| `USB` | [USB](../Kernel/USB.md): controllers, hubs, keyboards, mice and disks |
| `Desktop` | Desktops: the forms of several applications on one screen. `RemoteScreen`: the screen for `rdpserv` |
| `Sound` | `Mixer`: adds up what the applications play. `SoundCard`: brings it to the sound card |

See [Kernel](../Kernel/README.md).

## Source\Drivers

A directory for each [driver](../Kernel/Drivers.md) that the kernel loads from `System\Drivers`, for network cards, sound cards and VirtualBox. `Common` has what several of them use.

## Source\Apps

[Applications](Applications.md) describes each of them. Like all applications, the shell runs in user mode.

## Source\Common

`TEDIOS.BXL`, the [library](../Kernel/Libraries.md) of every application, and most of it is also compiled into the kernel:

| File | What is in it | Page |
|---|---|---|
| `Elf.h` | The files of applications and libraries | [Libraries](../Kernel/Libraries.md) |
| `SysCall.H` | The contract between the kernel and the applications: every system call, structure and constant | [System calls](../API/SystemCalls.md) |
| `SFSFormat.H` | What is on a disk, for the kernel, `scandisk` and `defrag` | [Simple File System](../Kernel/SFS-Format.md) |
| `STDLib`, `String`, `sprintf`, `float`, `Math`, `VAList.H`, `Types.h` | What a standard library would have | [Text and numbers](../API/Text.md) |
| `setjmp`, `memcpy.S`, `memset.S`, `memmove.S` | Parts in assembly | |
| `Crc32` | CRC-32 | [Hashes](../Libraries/Hashes.md) |
| `Base64` | Bytes as text | [Base64](../Libraries/Crypto.md#base64) |
| `OS.h` | `OS_NAME` and `OS_VERSION` | |
| `Toolchain.bat`, `BuildApplication.bat` | For the build | [Building](Building.md) |

Libraries, which an application names in its `Build.bat`. Each is a file in `System\Libraries`, like `FORMS.BXL`:

| Directory | What is in it | Page |
|---|---|---|
| `Application` | `Start.asm`, `Note.cpp` and `link.ld` of every application, and `API`, which is in `TEDIOS.BXL`. Always there, not named | [API](../API/README.md) |
| `Forms` | Forms and controls | [Forms](../Forms/README.md) |
| `Imaging` | PNG and BMP pictures, icons | [Imaging](../Libraries/Imaging.md) |
| `Sound` | WAV files | [Sound](../Libraries/Sound.md) |
| `ImageWriter` | Saving pictures | [Imaging](../Libraries/Imaging.md#saving) |
| `Text` | JSON, YAML and XML | [Text](../Libraries/Text.md) |
| `DiskTools` | `DiskChecker` finds and repairs problems on a disk. `BlockMap` reads the map of a disk in pieces. `PhysicalDisks` lists the hard disks and formats or wipes one, with the check that TediOS does not erase the disk it runs from. `Installer` copies TediOS to a formatted disk and marks it as installed | [Checking a disk](../Kernel/SFS-Format.md#checking-a-disk) |
| `TextUI` | `TextScreen`, the base of full screen applications in text mode: buttons, boxes and a progress bar, like the tools of MS-DOS | [scandisk](Applications.md#scandisk), [defrag](Applications.md#defrag) |
| `Zip`, `Zlib` | Zip files. [zlib](https://zlib.net/) is from others, unchanged | [Zip](../Libraries/Zip.md) |
| `SQLite` | Databases. `Original` is [SQLite](https://sqlite.org) from others, unchanged, `SQLite.c` has the settings and `SQLiteFiles.cpp` the files of TediOS | [SQLite](../Libraries/SQLite.md) |
| `CRuntime` | The C functions and headers that `.c` files from others need | [CRuntime](../Libraries/CRuntime.md) |
| `Newlib` | The whole C library, for applications from others. `Original` is newlib, the rest connects it with TediOS | [Newlib](../Libraries/Newlib.md) |
| `Binutils` | What the GNU assembler and linker share. `Original` is from others | [Binutils](../Libraries/Binutils.md) |
| `Gcc`, `Gmp` | The compiler, and what it calculates with. `Original` is from others, `Generated` was made by GCC. Not files of their own in TediOS | [GCC](../Libraries/GCC.md) |
| `Scintilla` | The editor for source code, from others, and its control | [ScintillaEditor](../Controls/ScintillaEditor.md) |
| `LibStdCxx` | The C++ library, from others | [GCC](../Libraries/GCC.md) |
| `TccRuntime` | The functions that code of `tcc` calls. `Original` is from others, unchanged | [TinyCC](../Libraries/TinyCC.md) |
| `Game` | What games need | [Game](../Libraries/Game.md) |
| `Game3D` | 3D objects | [Game3D](../Libraries/Game3D.md) |
| `Cards` | Card games for one player | [Cards](../Libraries/Cards.md) |
| `Packets` | Messages over TCP | [Packets](../Libraries/Packets.md) |
| `SHA1` | SHA1 hashes | [Hashes](../Libraries/Hashes.md) |
| `TweetNaCl` | Keys, signatures and passwords. [TweetNaCl](https://tweetnacl.cr.yp.to/) is from others, unchanged | [Crypto](../Libraries/Crypto.md) |
| `Tls` | Encrypted connections. `Original` is [Mbed TLS](https://github.com/Mbed-TLS/mbedtls) from others, unchanged | [TLS](../Libraries/Tls.md) |
| `Crypto` | SHA-256 and ChaCha20, also in the kernel | [Crypto](../Libraries/Crypto.md) |
| `Ssh` | SSH and SFTP, for `ssh`, `scp` and `sshserv` | [SSH](../Libraries/Ssh.md) |
| `ServiceLog` | The log of an application in the background | [ServiceLog](../Libraries/README.md#the-log-of-a-service) |
| `ServiceLogin` | The password that the clients of a server need | [ServiceLogin](../Libraries/README.md#the-password-of-a-service) |
| `Associations` | Which application opens a file | [Associations](../Libraries/Associations.md) |
| `FileTools` | The menu for files, shortcuts, the properties of a disk, for Explore and Desktop | [FileTools](../Libraries/FileTools.md) |
| `StartupFile` | What runs when TediOS starts | [StartupFile](../Libraries/StartupFile.md) |
| `UI` | The whole screen, without forms | [UI](../Libraries/UI.md) |
| `SDK` | Not a library: what goes in `\Development` of TediOS, for applications that are made there | [The SDK](SDK.md) |

Each library is compiled in a directory of its own, so the names of its files never get in the way of those of an application.

## Tools

| Directory | What it is |
|---|---|
| `ApplicationBuilder` | Compiles the kernel and the applications. The one for TediOS is in `Source\Apps` |
| `ImageBuilder` | Makes the CD and USB images, and the disks for Bochs |
| `RunHyperV` | Starts TediOS in Hyper-V |
| `RunVirtualBox` | Starts TediOS in VirtualBox |
| `SendFile` | Sends a file over a serial port |
| `FileTransfer` | The client of `fileserv`: `App` with forms, `Cli` for the command line (`tft`), `Protocol` for both |
| `Bin` | All of them, built |
