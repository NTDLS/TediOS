# Building

TediOS is built on Windows 11, with native Windows tools, or [in TediOS](#in-tedios) itself. The same batch files do both.

## What you need

**The compiler and the assembler** belong in `C:\tOSBuildTools`, where the build looks for them, so nothing has to be set. Extract each
zip file to a directory with its own name:

| Directory in `C:\tOSBuildTools` | What it is | Override the place with |
|---|---|---|
| `x86_64-elf-tools-windows` | GCC 15.2 for `x86_64-elf` and its linker, from [i686-elf-tools](https://github.com/lordmilko/i686-elf-tools/releases): `x86_64-elf-tools-windows.zip`, 938 MB | `GCC_HOME` |
| `nasm-3.02-win64\nasm-3.02` | The assembler, [NASM 3.02](https://nasm.us) for win64 | `NASM_EXE`, the path of `nasm.exe` |

`GCC_HOME` and `NASM_EXE` are environment variables of Windows. Set them when the tools are somewhere else. The kernel and
the applications are 64-bit.

**The [.NET 10 SDK](https://dotnet.microsoft.com/download/dotnet/10.0)** is for the tools of TediOS itself, like the one that makes the
images. It needs `dotnet` in the `PATH`.

**To run it**, one of these:

- Hyper-V, in "Turn Windows features on or off".
- [Bochs 3.1](https://bochs.sourceforge.io/), in `C:\Program Files\Bochs-3.1`.

## Build everything

```bat
Build.bat
```

That compiles the kernel and every application, and makes the images:

| File | What it is |
|---|---|
| `FileSystem\KERNEL.BIN` | The kernel |
| `FileSystem\Apps\*.bxe` | The applications |
| `FileSystem\boot\diskboot.bin`, `efiboot.bin` | The [boot loaders](../Kernel/Boot.md) for hard disks, for `install`: with a BIOS, and with UEFI |
| `Images\TediOS.iso` | The boot CD |
| `Images\TediOS.img` | The image for a USB stick, also a hard disk for a virtual machine |

It compiles several files at the same time, each shared file only once, and only what has changed since the last build, also when that
is a header. `Build.bat clean` compiles everything again.

The first time, it also builds the tools for Windows. These get a library from nuget.org.

## The batch files

| File | What it does |
|---|---|
| `Build.bat [clean]` | Builds everything but the tools |
| `BuildTools.bat` | Builds the [tools for Windows](#the-tools) into `Tools\Bin`. The others only do this when a tool is missing: run it again after changing one |
| `BuildAndRunHyperV.bat` | Builds everything and starts it in Hyper-V |
| `BuildAndChangeCD.bat` | Builds everything and puts the new CD in the running Hyper-V machine |
| `BuildAndRunVirtualBox.bat` | Builds everything and starts it in VirtualBox |
| `BuildAndRunBOCHS.bat` | Builds everything and starts it in Bochs |
| `SendFile.bat <file> [port]` | Sends a file to TediOS over a serial port |
| `Source\Apps\<Name>\Build.bat` | Builds only that application, or the kernel. Not the images |
| `Images\Build.bat` | Makes only the images, from the directory `FileSystem` |
| `Emulators\HyperV\Run.bat` | Starts Hyper-V without building |
| `Emulators\VirtualBox\Run.bat` | Starts VirtualBox without building |

## The directory FileSystem

`FileSystem` is the disk of TediOS: both images get everything in it, at the same place. A file that you put there is on the disks after
the next build.

| In `FileSystem` | On TediOS | What it is |
|---|---|---|
| `KERNEL.BIN` | `\KERNEL.BIN` | The kernel. Built, not in git |
| `Apps` | `\Apps` | The applications. Built, not in git. `Build.bat` deletes applications that have no source any more |
| `System\Libraries` | `\System\Libraries` | The [libraries](../Kernel/Libraries.md) that applications share. Built, not in git |
| `boot` | `\boot` | The boot loaders for hard disks. Built, not in git |
| `Development` | `\Development` | [The SDK](SDK.md): headers, compilers and what is linked into applications, for `gcc`, `tcc` and `ld` in TediOS. Built, not in git |
| `System\Drivers` | `\System\Drivers` | The [drivers](../Kernel/Drivers.md) that the kernel loads. Built together with it, not in git |
| `System\Icons` | `\System\Icons` | [Icons](../Libraries/Imaging.md#icons) |
| `System\Fonts` | `\System\Fonts` | [Fonts](../Libraries/Fonts.md) |
| `System\Associations.yaml` | `\System\Associations.yaml` | [Which application opens which file](../Libraries/Associations.md) |
| `System\Preferences.yaml` | `\System\Preferences.yaml` | [The settings that all applications share](../API/Preferences.md) |
| `System\Network.yaml` | `\System\Network.yaml` | [Where the system gets its address](Network.md) |
| `System\TrustedRoots.pem` | `\System\TrustedRoots.pem` | [Who may sign certificates](../Libraries/Tls.md#the-trusted-roots) |
| `System\Startup.yaml` | `\System\Startup.yaml` | [What runs at the start](Shell.md#startupyaml) |
| `AppData` | `\AppData` | What applications start with, like the [shortcuts of Desktop](Desktop.md) |

Names are letters, digits, `_`, `-`, `+` and dots, up to 95 characters.

## The Build.bat of an application

Two lines:

```bat
@ECHO OFF
CALL "%~dp0..\..\Common\BuildApplication.bat" "%~dp0" Notepad Forms Imaging
```

| Part | Meaning |
|---|---|
| `"%~dp0"` | The directory of the application. Always this |
| `Notepad` | The name: `FileSystem\Apps\Notepad.bxe`. It must be the name of the directory, with the same capitals |
| `Forms Imaging` | The libraries that it uses: directories of `Source\Common`, at most seven |

| To use | Add | Page |
|---|---|---|
| Forms and controls | `Forms Imaging` | [Forms](../Forms/README.md) |
| Other fonts | `Forms Imaging Fonts` | [Fonts](../Libraries/Fonts.md) |
| Reading pictures, without forms | `Imaging` | [Imaging](../Libraries/Imaging.md) |
| Saving pictures | `Imaging ImageWriter Zip Zlib` | [Imaging](../Libraries/Imaging.md#saving) |
| WAV files | `Sound` | [Sound](../Libraries/Sound.md) |
| JSON, YAML, XML | `Text` | [Text](../Libraries/Text.md) |
| Zip files | `Zip Zlib` | [Zip](../Libraries/Zip.md) |
| Databases | `SQLite` | [SQLite](../Libraries/SQLite.md) |
| Encrypted connections, HTTPS | `Tls` | [TLS](../Libraries/Tls.md) |
| Games | `Forms Imaging Game` | [Game](../Libraries/Game.md) |
| 3D objects | `Forms Imaging Game Game3D` | [Game3D](../Libraries/Game3D.md) |
| Card games | `Forms Imaging Game Cards` | [Cards](../Libraries/Cards.md) |
| Messages over TCP | `Packets SHA1` | [Packets](../Libraries/Packets.md) |
| SHA1 | `SHA1` | [Hashes](../Libraries/Hashes.md) |
| Cryptography | `TweetNaCl Crypto` | [Crypto](../Libraries/Crypto.md) |
| Commands and files on another system | `Ssh Text TweetNaCl Crypto` | [SSH](../Libraries/Ssh.md) |
| "Open with" | `Forms Imaging Text Associations` | [Associations](../Libraries/Associations.md) |
| The menu for files, shortcuts | `Forms Imaging Text Associations FileTools` | [FileTools](../Libraries/FileTools.md) |
| What runs at the start | `Text StartupFile` | [StartupFile](../Libraries/StartupFile.md) |
| The whole screen, without forms | `UI` | [UI](../Libraries/UI.md) |

Every application uses `TEDIOS.BXL`, which is `Source\Common` itself with `Source\Common\Application\API`, without naming it. All `.cpp`, `.c`
and `.S` files in the directory `Source` of the application are compiled, so a new file needs no list. Directories in `Source` are not looked at,
unless `Application.txt` [names them](../Libraries/README.md#sources-in-several-directories).

The application only has its own code. The libraries are [shared](../Kernel/Libraries.md): each is a file in `FileSystem\System\Libraries`, like
`FORMS.BXL`, that the kernel loads once for all processes.

The shell does not wait for an application that uses `Forms` when it is on the desktop.

## How it works

`BuildApplication.bat` gives the application to `Tools\Bin\ApplicationBuilder.exe`. In a full build, each `Build.bat` only adds its application to a list
(the file in `BUILD_LIST`), and they are built together.

The objects are in the directory `Obj`, which can always be deleted. Next to each object is a list of the headers it was made from and the
command that made it. It is compiled again when one of them has changed, or when a new header takes the place of one because its directory is searched earlier.

Every directory of `Source\Common` with sources is a library, and the build always makes all of them. Which library uses which comes from what
their objects need and have, so they are linked in the right order. Two libraries that use each other are an error.

Applications and libraries are linked with `Source\Common\Application\link.ld`. The linker writes the finished ELF file, `.bxe` or `.BXL`: see
[Libraries](../Kernel/Libraries.md) for what is in it. An application starts with the code in `Source\Common\Application\Start.asm`, which calls
`ApplicationMain()`.

The compiler settings are in `Source\Common\Toolchain.bat`:

| Setting | Meaning |
|---|---|
| `-std=gnu++98` | C++98, with the extensions of GCC |
| `-ffreestanding -nostdlib -fno-builtin` | No standard library. [What there is instead](../API/Text.md) |
| `-fno-rtti -fno-exceptions` | No `dynamic_cast`, `typeid`, `try` or `throw` |
| `-finline` | Only for files with `#pragma GCC optimize`. Without it, they still call every small function |
| `C_FLAGS` | For `.c` files, which are only from others: zlib, SQLite, Mbed TLS, newlib, binutils, TinyCC and GCC. They find the headers of [CRuntime](../Libraries/CRuntime.md), or those of [Newlib](../Libraries/Newlib.md) if they use that |
| `-m64`, `LDFLAGS`, `NASMFLAGS` | 64-bit code, for the kernel and the applications |
| `LIBRARY_FLAGS` | Only for applications and libraries. `-fpie`: code that works at every address, because the kernel decides where a library goes. `-fno-plt -mno-direct-extern-access`: what is in a library is found through a [table](../Kernel/Libraries.md). `-fno-asynchronous-unwind-tables`: only code that uses exceptions has tables for them |
| `KERNEL_CFLAGS` | What the kernel has on top of that. `-mno-red-zone` because interrupts use the same stack, and `-mgeneral-regs-only` because the FPU and SSE registers belong to the applications |

The kernel has its own objects of `Source\Common`, in `Obj\KernelCommon`. `KERNEL` is defined in them: `float` and `double` do not work there.

`Toolchain.bat` is one of the files that make everything compile again when it changes.

## The tools

In C#, in `Tools\TOSTools.slnx`:

| Tool | What it does |
|---|---|
| `ApplicationBuilder <directory> <list> [--all] [--clean]` | Compiles and links the applications in the list, and all libraries. The kernel is in the list too, and brings its [drivers](../Kernel/Drivers.md#the-build) |
| `ImageBuilder cd <iso> <directory>...` | Makes the CD |
| `ImageBuilder usb <img> <MB> <directory>...` | Makes the USB image, with the [Simple File System](../Kernel/SFS-Format.md) |
| `ImageBuilder efi <file> <loader>` | Makes the partition for UEFI, `efiboot.bin` |
| `ImageBuilder bochs <img> <cylinders> <heads> <sectors>` | Makes an empty disk for Bochs |
| `RunHyperV <directory> [options]` | Starts the virtual machine, see [Running](Running.md#hyper-v) |
| `RunVirtualBox <directory> [options]` | The same in VirtualBox, see [Running](Running.md#virtualbox) |
| `SendFile <file> [port]` | Sends a file over a serial port |
| `tft [options] <command>` | Files over the network, from the command line |
| `FileTransfer` | The same, with windows |

## In TediOS

TediOS builds itself: the kernel, all applications and libraries, the boot loaders and both images. The shell runs the same
[batch files](BatchFiles.md), and everything they need is on the disk already: `gcc`, `ld`, `nasm`, `applicationbuilder` and `imagebuilder`.

1. [Install](Installing.md#on-a-hard-disk) TediOS on a hard disk with 2.5 GB or more. The USB image has no room for the source.
2. Get the source, with [`git clone`](Applications.md#git), or with [`tft`](Applications.md#the-network) from the PC.
3. Build it:

```bat
cd \TediOS
Build.bat
```

`Source\Apps\<Name>\Build.bat` builds one application here too. The results are in the `FileSystem` of the source, not on the disk that TediOS runs from.
To use an application, copy it to `\Apps`. An application only starts with the version of a library that it was linked with, so if a library has changed,
[install](Installing.md) from the new image instead.

| Measured in a virtual machine with 12 CPUs and 8 GB | Time |
|---|---|
| Everything, for the first time | 8 minutes. Most of it is GCC |
| Everything again, when nothing has changed: it links all files each time | 33 s |
| The shell with the libraries, from a source without GCC, binutils and the C++ library | 65 s |
| The shell again | 1.6 s |
| The kernel | 2.4 s |

One process compiles on each CPU, and the largest files of GCC need several hundred MB each: with less memory, use fewer CPUs.

The files are the same as those of the PC, byte for byte, with these exceptions:

| File | Difference |
|---|---|
| `NEWLIB.BXL`, `CLibTest.bxe` | The compiler in TediOS knows that all functions of C99 are there. It uses an instruction for `lrintl()` and `llrintl()`, and calculates `cargl()` of a constant itself. The results are the same |
| These, `Gcc.bxe` and `G++.bxe` | They have no debug information of `libgcc.a`, because the one in `\Development\Libraries` has none |

The tools for Windows are in C#, so `Tools` and the batch files that start an emulator are only for Windows. `Source\Apps\ApplicationBuilder` and `Source\Apps\ImageBuilder`
are the same two tools for TediOS, in C++. **A change of one belongs in the other too.**

## Settings

| Variable | Used by | Meaning |
|---|---|---|
| `GCC_HOME` | `Toolchain.bat` | Where the compiler is |
| `NASM_EXE` | `Toolchain.bat` | The assembler |
| `USB_SIZE` | `Images\Build.bat` | The size of the USB image in MB, 192 if not set |
| `BUILD_LIST` | `Build.bat` | Only for itself. Do not set it |

## When it fails

| What you see | What it means |
|---|---|
| The compiler or `nasm.exe` is not found | Compare the directories with [the table above](#what-you-need), or set `GCC_HOME` and `NASM_EXE` |
| `The .NET 10 SDK is missing` | Install it, and open a new command prompt |
| `*** BUILD FAILED *** Close the tool first if it is running` | FileTransfer, or another tool, is open |
| `<Name> has not been built yet` | The name in `Build.bat` of the application is not the name of its directory |
| `Warning: the CD does not have this file` | Its name has a space or another character that is not a letter, a digit, `_`, `-`, `+` or a dot. The CD is made without it, or without the whole directory. The USB image has it |
| `The name is not valid on the USB stick` | A name in `FileSystem` has characters that are not ASCII. Spaces are fine, up to 95 characters |
| `Two files make the same object` | Two sources in one directory only differ in their extension |
| `undefined reference to ...` for something of a library | Its directory is not in the `Build.bat` |
| The image can not be written | Bochs keeps the CD image open: close it |
