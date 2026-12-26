# Installing

[Build](Building.md) it first: that makes `Images\TediOS.iso`, the boot CD, and `Images\TediOS.img`, for a USB stick.

| You want to | Do this |
|---|---|
| Try it | `BuildAndRunHyperV.bat` or `BuildAndRunVirtualBox.bat`, see [Running](Running.md#hyper-v) |
| Start a PC from a USB stick | [Write the image to the stick](#a-real-pc-from-usb) |
| Put it on a hard disk | [Format the disk and run `install`](#on-a-hard-disk) |

## In a virtual machine

`BuildAndRunHyperV.bat` makes the machine and starts it from the CD. It has an empty hard disk.

From the CD, TediOS starts with Setup. Exit it to use TediOS from the CD, which is `D:`: leave the disc in the drive then. [Install it on the hard disk](#on-a-hard-disk), and start the
machine from that disk: `Emulators\HyperV\Run.bat --from-disk`. It then starts with the desktop. In VirtualBox this is the same, with `BuildAndRunVirtualBox.bat` and `Emulators\VirtualBox\Run.bat`.

The USB image is a complete disk. Any virtual machine with an IDE disk can start from it, without a CD and without installing:
`C:` is then the image, and TediOS starts with the desktop.

## A real PC from USB

Write `Images\TediOS.img` to a USB stick with a tool like [Rufus](https://rufus.ie/). **This erases the stick.** The ISO file only works
for CDs and virtual machines. The stick has the file system of TediOS, like a hard disk after `install`, so Windows can not read it. The
image is 192 MB, most of it for [GCC](../Libraries/GCC.md): set `USB_SIZE` (in MB) before `Images\Build.bat` for a larger one.

The PC needs:

- A BIOS or UEFI, with or without "Legacy" or "CSM" mode. Secure Boot must be turned off.
- A keyboard and a mouse, on USB or PS/2.
- For files, a disk. TediOS has drivers for NVMe disks, SATA disks (in AHCI or IDE mode), IDE disks, and USB disks and sticks. Other disks that the BIOS knows, like
  a SATA disk in RAID mode, are used through the BIOS. That is slower, and `diskman` can not format them yet. When the PC starts with UEFI, there is no BIOS
  for that.
- The disk controller must not be in RAID mode, which some PCs call "RST" or "VMD". TediOS does not find the disks then, also not NVMe disks. Many setup screens can
  change it to "AHCI". A Windows that is installed on the PC may not start anymore after that.
- A serial port, only to send it applications from another system that way. A USB serial adapter works on the other side.

From the stick, TediOS runs like from a hard disk: the stick has the next free letter, `C:` if there is no formatted hard disk.

Starting from USB was tested with the emulated USB sticks of Bochs (USB 1.1 and 2.0) and in Hyper-V on its IDE disk, not yet on a real
PC.

**`diskman` can erase the disks of the PC.** Only use a PC without important data, or disconnect its disks first.

### The network of a real PC

TediOS has drivers for [a few cards](../Kernel/Networking.md#cards), and they have not been tested on real ones yet. With a cable to the router, look at these in turn:

1. The start screen displays the card with its MAC address, or `no driver works with the card` with its numbers.
2. `ipconfig` displays the address from DHCP. `ipconfig /renew` asks again.
3. `ping` with the address of the gateway.
4. `cpuinfo` displays which CPU gets the interrupt of the card.
5. `start webserv`, and open `http://` with the address of TediOS in a browser on another PC.

## On a hard disk

1. Start TediOS from the CD or the USB stick. The installer starts at once, white on blue: it is an entry of `System\Startup.yaml`, see below.
2. Choose *Install*, then the disk, and confirm. **This erases the disk.** The disk that TediOS started from is not offered.
3. The disk is formatted and TediOS copied to it, with a progress bar.
4. Choose *Restart* to start from the hard disk: take out the CD, or unplug the USB stick first, the installer tells you when. *Exit* goes on with this session.

*Exit (Run Live)* on the first screen closes the installer and goes on with the rest of `Startup.yaml`: the desktop, without installing.
Typing `install` starts the screen again.

`install /StartIfNotInstalled` is the entry of `Startup.yaml` that does this. It ends at once when a disk has TediOS installed on it: a disk with a
file system, `KERNEL.BIN`, the boot loader and the marker `AppData\Install\Install.yaml`, which the installer writes when it is done, with the date and time, the drive letter and the version.
Only that it exists is checked. The CD and
the USB stick have no marker, so they start the installer, until there is an installed disk. The entry is on the installed disk too, and does nothing there.

Without the screen, `install E:` copies TediOS to a disk that is formatted already (`format`, or `diskman`), like to update it.

`install E:` copies from the CD in `D:`, or otherwise from another disk that has TediOS, like the USB stick that it started from:

| What | To | When it is there already |
|---|---|---|
| `Apps`, `System`, `Development` and `Documentation` | The same directories | Replaced. Files that do not come with TediOS stay |
| `Startup.yaml`, `Associations.yaml`, `Network.yaml` and `Preferences.yaml` | `\System` | Kept: they are yours |
| `AppData`, and all other directories and files of the disk | The same places | Each file that is there is kept: they are yours |
| The kernel | `\KERNEL.BIN` | Replaced |
| The boot loaders, for a BIOS and for UEFI | The space that the disk reserves for them | Replaced. After the files, so the disk only starts TediOS when everything is there |
| `AppData\Install\Install.yaml` | `\AppData\Install` | The marker that `install /StartIfNotInstalled` looks for. Last of all |

So a directory that you add to `FileSystem` of the source is installed too. Only `boot` is not copied: the boot loaders in it go to their own space.

Run `install E:` again after rebuilding, to update the disk. Formatting the disk removes the boot loader.

A disk that was formatted before TediOS could start with UEFI has no space for that boot loader. `install E:` says so on a PC with UEFI: format it again.

With TediOS on another disk than `C:`, add its directory to the `PATH`: `path E:\Apps;%PATH%`.

The shell runs `System\Startup.yaml` of the disk that TediOS started from, so the CD and the USB stick use their own.

## Drive letters

| Letter | What it is |
|---|---|
| `C:` | The first formatted hard disk or USB stick. The others get the letters after `D:` |
| `D:` | The CD drive, if there is one. It can only be read, and the disc can be replaced at any time |
| `X:` | A disk in memory that can only be read, with what the boot loader has loaded: the shell. Only there when TediOS can not read the disk or CD that it started from, see [Boot](../Kernel/Boot.md#when-there-is-an-x) |

IDE disks come first, then SATA disks in AHCI mode, then NVMe disks, then USB disks, then the disks that are used through the BIOS. A USB disk that is plugged in later gets the next free
letter. It is gone when the disk is unplugged.

Applications are in a directory `Apps` on each disk. The `PATH` has those of `C:`, `D:` and `X:`, so an application starts by its name.

## After installing

| File | What you can change |
|---|---|
| `C:\System\Startup.yaml` | [What runs at the start](Shell.md#startupyaml), also with the application [Startup](Applications.md#startup). Disable *Desktop* there to get the shell. *Installer* can stay, it only does something on a PC that has no installed disk |
| `C:\System\Associations.yaml` | [Which application opens which file](../Libraries/Associations.md) |
| `C:\System\Preferences.yaml` | [What all applications share](../API/Preferences.md), like how the date and time are displayed, the time zone and the mouse |
| `C:\System\Network.yaml` | [The address of the system](Network.md), the gateway and the DNS servers |
| `C:\AppData\Browser` | [The browser](Applications.md#browser): settings, bookmarks, history and downloads |
| `C:\AppData\Scheduler` | [The scheduler](Applications.md#scheduler): the tasks and the log |
| `C:\AppData\WebServ` | [The web server](Applications.md#webserv): its settings, the site and the log |
| `C:\AppData\SshServ` | [The SSH server](Applications.md#sshserv): its settings, password, keys and log |
| `C:\AppData\Ssh` | [`ssh` and `scp`](Applications.md#ssh): your key and those of the servers |
| `C:\AppData\RdpServ` | [The Remote Desktop server](Applications.md#rdpserv): its settings, password, certificate and log |
| `C:\AppData\GuestBook` | [The guest book](Applications.md#webserv) of the web server: its messages |
| `C:\AppData\NTPTime` | The time server of [`ntptime`](Applications.md) |
| `C:\AppData\Desktop` | [The icons of the desktop, its menu and its color](Desktop.md) |

`System` has what all applications share, and `AppData` has a directory for what belongs to one application.
