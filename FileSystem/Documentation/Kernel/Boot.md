# Boot

TediOS has its own boot loader, in `Images/Source`. It starts from a CD, a USB stick, or a hard disk that `install` has
prepared, on a PC with a BIOS and on one with [UEFI](#uefi). With a BIOS, all three use the same second stage, `Loader.asm`:

| Starts from | First stage | The loader finds the files | Disk `X:` has |
|---|---|---|---|
| CD | `CDBoot.asm`, the file `boot\cdboot.bin` | in a list that `ImageBuilder` writes into it | the shell |
| USB stick | `DiskBoot.asm`, `boot\diskboot.bin` written by `ImageBuilder` | with the Simple File System, by their path | the shell |
| Hard disk | `DiskBoot.asm`, `boot\diskboot.bin` written by `install` | with the Simple File System, by their path | the shell |

The shell is `apps\shell.bxe` with the library that it uses, `system\libraries\tedios.bxl`. Both lists are in `SfsFiles` in `Loader.asm` and
`BootFilePaths` in `ImageFiles.cs` of `ImageBuilder`.

## Steps with a BIOS

1. The BIOS loads the first stage to `0x7C00`: the first sector of a disk, or the first 2048 bytes of the boot file of a
   CD. It loads the loader to `0x8000`, with the extended disk functions of the BIOS (`INT 13h`, `42h`).
2. The loader turns on the memory above 1 MB (the A20 line), and asks the BIOS for its memory map (`INT 15h`, `E820h`).
3. It loads the kernel to 1 MB. The header of the kernel, in `Start.asm`, says where its memory ends: `'KRNL'` and the end
   address, in the first 64 bytes.
4. It loads the files for disk `X:` after that, each at the start of a page. They must end below 4 MB, where the memory
   manager starts. The kernel copies them to a disk in memory at once, so this is only room for the boot. The build checks this for the CD, and the loader for all three.
5. It switches to 32-bit protected mode and jumps to the kernel, with `EAX = 'BOOT'` and `EBX` = the address of the
   `BOOTINFO` (`Source/Apps/Kernel/Source/Core/BootInfo.h`, at `0x1000`).
6. `Start.asm` clears the zeroed data of the kernel, and looks whether the processor is 64-bit. If not, it says so in red and stops. It makes
   page tables for the first 4 GB of addresses, switches to 64-bit mode and calls `main()`, which makes better ones later.
7. The kernel looks for the disk or CD that it started from (`CreateBootDisk()` in `SimpleFileSystem.cpp`), and starts `Apps\shell.bxe` of it. Only when
   it can not read that, it copies the files to the read-only disk `X:`, and starts the shell from there.

## When there is an X:

The memory disk is for a PC where the kernel can not read the disk or CD that it started from, because it has no driver for it. These drivers are in the kernel itself, not in [`System\Drivers`](Drivers.md). To find out, the kernel looks for
the files of the loader, with the same paths and the same bytes:

- **From a CD**, on the disc in `D:`. The PC can have a second CD drive, so it may be another disc.
- **From a USB stick or a hard disk**, on each disk of the file system. With UEFI, the loader says which disk it was, by its UID. The BIOS
  number of the boot drive can not tell which disk that is: the BIOS and the IDE controllers can order the disks differently. With several, like a USB stick and a disk
  that TediOS was installed on from it, the one in the place of the BIOS number is taken, otherwise the first.

If it finds them, there is no `X:`. The init line says which disk it is, like `Boot disk C:.`

The CD must stay in the drive while TediOS runs from it. Applications that run go on without it, but no others can be started. If the shell crashes while the disc is out,
the kernel asks for the disc and starts the shell when it is back.

`FileSystem::GetBootDisk()` (`SYS_SYSTEM_GETBOOTDISK`) gives the letter, which the shell uses to find `System\Startup.yaml` and to put the disk first in
the `PATH`.

What the kernel does after that is in [Kernel](README.md#the-start).

The loader reads sectors to a buffer below 1 MB, and copies them up with segments that have a limit of 4 GB ("unreal
mode"). Messages like "The boot disk could not be read." come from the first stage or the loader, before the kernel runs.

## UEFI

UEFI does not run the boot sector. It starts the file `\EFI\BOOT\BOOTX64.EFI` from a partition with a FAT file system. That is `EfiLoader.cpp`, with
`EfiStart.asm`, and it does the same as the BIOS loader. The PC must not have Secure Boot turned on: the loader is not signed.

| Starts from | The partition is | The loader finds the files |
|---|---|---|
| CD | A second entry in the boot catalog (El Torito, platform `0xEF`) | in `\TEDIOS` of the same partition, as UEFI does not have to know the file system of a CD |
| USB stick | At the end of the image, by `ImageBuilder` | with the Simple File System, on the disk that has the partition |
| Hard disk | At the end of the disk, `boot\efiboot.bin` written by `install` | the same way |

1. The loader finds the disk that it came from, and reads the kernel and the files for `X:`.
2. It chooses a screen mode: that of the firmware, if it has 32 bits per pixel. There are no text modes with UEFI.
3. It measures the clock of the processor (TSC), for a PC that has no timer chip.
4. It gets the memory map, and ends the services of the firmware (`ExitBootServices`). There is no way back after that.
5. A piece of code below 4 GB leaves 64-bit mode, copies the kernel to 1 MB and the `BOOTINFO` to `0x1000`, and jumps to the kernel exactly like
   `Loader.asm` does, with `EAX = 'BOOT'`. `BOOTINFO.uEfi` then points at a `BOOTEFI`, with the screen, the clock, the disk and the ACPI tables.

The kernel is the same for both. This is different when it was started with UEFI, `Efi::Info()` is not `NULL` then:

| | |
|---|---|
| Text | `TextScreen` draws the characters in the picture, with the font in `Font8x16.h`. It draws them larger on a screen with many pixels. During the start it draws at once, later in a thread |
| Graphics modes | The screen keeps the size that it has. `GraphicsScreen` gives that size and the usual smaller ones, which it puts in the middle |
| BIOS calls | Fail. So only disks with a driver can be used, there is no `BiosDisks` |
| ACPI tables | Their address comes from the firmware, there is nothing to search for in low memory |
| Timer | `Timer_Start()` looks whether the timer chip really interrupts, as many newer PCs do not have it anymore. Otherwise the local APIC of the first CPU gives the milliseconds |
| Local APIC | Can already be in x2APIC mode, where its registers are not in memory. `Smp.cpp` uses both |
| Restarting and turning off | With ACPI as always. If that does not work, with the firmware (`Efi::Reset()`) |

The partition is FAT16 and 4 MB (`SFS_EFI_SECTORS`), and `efiboot.bin` only has its beginning: the rest is empty. `Format` leaves the last 4 MB of a disk
of at least 16 MB free for it, and the file system does not know about it. A disk that an older version of TediOS formatted does not have
that space: it only starts with a BIOS, until it is formatted again.

Tested in VirtualBox (SATA disk, NVMe disk, CD, USB stick; 1 to 4 CPUs; up to 2560 x 1440) and in Hyper-V generation 2 (disk and CD, 1 to 4 CPUs), not yet on a real PC. VirtualBox on Windows with Hyper-V turned
on needs this once for each machine, otherwise its own firmware crashes. `BuildAndRunVirtualBox.bat` does it for its machine:

```bat
VBoxManage setextradata "<machine>" VBoxInternal/CPUM/MtrrVarCountIsVirtual 0
```

## The header of the loader

`ImageBuilder` finds it by the text `TLDR`, 4 bytes into the loader. On a hard disk and a USB stick it stays empty.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `TLDR` |
| 4 | 2 | Sector size of the boot drive: 2048 on a CD, otherwise 512 |
| 6 | 2 | Number of files. 0: read the Simple File System instead |
| 8 | 256 * 64 | The files, the first is the kernel: the first sector (4 bytes), the size (4 bytes), the name like `apps/shell.bxe` (56 bytes, with a null) |

The loader does not read ISO 9660: the build knows where it put each file on the CD, and that each file is in one piece.

Names on the CD are letters, digits, `_`, `-`, `+` and dots, up to 95 characters. That is more than ISO 9660 allows, but TediOS and Windows read it. Both the CD and the stick keep
the case that the names have in the directory `FileSystem` of the source, like `Apps\Explore.bxe`, `AppData\Desktop\Menu\Games` and
`System\Icons\Warning_32.png`. The standard asks for upper case, but the CD driver ignores the case, so `dir d:\apps` finds `Apps`. The build only uses
lower case to sort the names and to see that two are not the same.

## A hard disk

The [Simple File System](SFS-Format.md) reserves the first 64 sectors (32 KB). `install` writes `boot\diskboot.bin` there with
`FileSystem::WriteBootCode()`: only the code of the first sector, which is also the superblock, so its code must end before
offset 404. The kernel keeps the rest of the superblock, adds the boot signature and updates the checksum. Formatting
removes the boot loader again.

For [UEFI](#uefi) it writes `boot\efiboot.bin` to the end of the disk, and a partition table like that of the USB stick below. So a disk starts in both kinds
of PC, whichever one it was installed on.

The kernel and the shell come from the same CD as the loader, so the three always match. Run `install` again after
rebuilding.

## A USB stick

`ImageBuilder` writes a disk with the Simple File System, set up like a hard disk after `install`: `boot\diskboot.bin`
in the superblock and the 63 sectors after it, then the files. The loader starts it the same way. Once the kernel runs,
it reads and writes the stick with its own [USB driver](USB.md), and it gets the next free letter like any
other disk. Windows can not read it.

- The superblock has two partitions in the place of the partition table (offset 446). The first is active, of type `0xDA` ("not a
  file system"), from sector 1 to the second one. Some BIOSes only start a USB stick as a hard disk when it has one. TediOS
  does not use it, and the type keeps Windows from offering to format the stick. The second is the one for [UEFI](#uefi), of type `0xEF`, in the last 4 MB.
- The image is 192 MB, `USB_SIZE` (in MB) before `Images\Build.bat` makes it larger, up to 4 GB. A larger stick works,
  TediOS only uses the size of the image; on a smaller one the file system does not fit, and it gets no letter.
- Writes go to the stick at once, without the [write cache](DiskCache.md).
- To test it without a PC: Bochs starts from an emulated stick with its other BIOS, `romimage: file="i440fx.bin"`,
  `boot: usb`, `pci: enabled=1, chipset=i440fx, slot1=usb_ehci` and
  `usb_ehci: enabled=1, port1=disk, options1="speed:high, path:TediOS.img, proto:bbb"`. That BIOS uses the I/O APIC, see
  `Smp::DropBiosInterrupts()`.
- The same files give exactly the same image: every file has the date 2000-01-01, and the UID in the superblock comes
  from their contents.
