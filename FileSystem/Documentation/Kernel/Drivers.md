# Drivers

The kernel loads drivers from `\System\Drivers`, on the disk that TediOS started from. Each is one file, `.bxd`, and says itself which devices it is for. The kernel compares that with what is
in the PC, and only loads those that it needs. There is no list to add a driver to: put a file there, and it is used after the next start.

`drivers` displays them:

```
Driver                 Kind     State       For
AC97.bxd               sound    not needed  AC'97 sound
HDAudio.bxd            sound    started     Intel HD Audio
Tulip.bxd              network  not needed  DEC 21140 and 21143 (Tulip), Hyper-V legacy
```

| State | What it means |
|---|---|
| `not needed` | The PC does not have the device, or another driver of the same kind works already |
| `started` | It works |
| `failed` | It was loaded, but the device did not work. The log says why |
| `not valid` | The file is damaged, or was built for another version of the kernel. The log says which |

## Which drivers there are

| Kind | Drivers |
|---|---|
| Network | See [Networking](Networking.md#cards) |
| Sound | [`AC97` and `HDAudio`](#sound) |
| Mouse | `VirtualBoxMouse`, for the [mouse integration](VirtualBox.md) of VirtualBox |

Not everything can be a file. What is needed to read `System\Drivers` has to be in the kernel already: PCI, and the disks on SATA, NVMe, IDE, USB and Hyper-V. The screen and the keyboard are in it too, so that the
kernel can say what went wrong. When TediOS started from disk `X:` because it has [no driver for the disk](Boot.md), there are no drivers at all.

## How the kernel finds the driver

A part of the kernel that needs a driver asks for one of a kind, with `DriverLoader::Start()`: the network, the sound card, and the mouse. It gets the first one that works, in this order:

1. The devices that Hyper-V offers on the [VMBus](HyperV.md).
2. The PCI devices, in the order of the bus. A driver names them by their vendor and device, or by their class, when all devices of a kind work in the same way.
3. ISA cards. Nobody can say whether one is there, so the driver looks for it.

When `StartDriver()` returns `false`, the next device or driver is tried. A PC with HD Audio in the graphics card and on the mainboard needs that.

## A driver is a part of the kernel

It is an ELF file, like a [library](Libraries.md), but its memory is that of the kernel. It can do everything, and an error in it stops the system. The blue screen then has the name of the driver and
the place in it, for `x86_64-elf-addr2line -f -C -e FileSystem\System\Drivers\E1000.bxd 0x1234`.

It calls the functions of the kernel directly. The kernel has a table with the names and addresses of all its functions and variables for that, and puts the addresses into the driver when it loads it. So a driver can use
everything that a header of the kernel has, and nothing has to be prepared for it.

A driver knows the structures of the kernel from its headers. When one of those changes, an old driver would write to the wrong places. So the build gives both a number that is made of all headers, like
`KERNEL_CDE3464B1FF04722`, and the kernel does not load a driver with another one: `it was built for another version of the kernel`.

A driver stays in memory until TediOS ends.

## A new driver

1. Make a directory in `Source\Drivers`. Its name is the name of the driver.
2. Put a `.cpp` file in it that includes `Driver.h`. That has the headers of the kernel, and the rest that a driver needs:

```cpp
#include "../../Apps/Kernel/Source/Core/Driver.h"

static const DRIVERNOTE gNote DRIVER_NOTE = { DRIVER_HEADER, "Realtek 8139", DRIVERKIND_NETWORK, {
	{ DRIVERBUS_PCI, { 0x10EC, 0x8139 } }
}};

bool StartDriver(DRIVERSTART *pStart)
{
	const uint uPort = PCI::IOBase(pStart->pPci);
	//Set up the card. False if it does not work.
	pStart->pNetwork->sName = "Realtek 8139";
	return true;
}
```

3. Run `Source\Apps\Kernel\Build.bat`, or `Build.bat`. The file is in `FileSystem\System\Drivers` then, and in the images.

| Kind | What `StartDriver()` fills in |
|---|---|
| `DRIVERKIND_NETWORK` | `pStart->pNetwork`, see [A new network card](Extending.md#a-new-network-card) |
| `DRIVERKIND_SOUND` | `pStart->pSound`, see [A new sound card](Extending.md#a-new-sound-card) |
| `DRIVERKIND_MOUSE` | `pStart->pMouse`: a `MOUSEHOST`, for the pointer of the system that a virtual machine runs on |

`pStart->pPci` is the device, or `NULL` when it is not on the PCI bus. The [rules for kernel code](Extending.md) are the same for a driver: no floating point, and no global objects with constructors.

## The build

`ApplicationBuilder` builds all drivers together with the kernel. Each directory in `Source\Drivers` is one, except `Common`, which has code for several. A driver names what it takes from there in `Driver.txt`:

```
source ..\Common\Intel.cpp
```

The other lines that are possible are those of [Library.txt](../Libraries/README.md#sources-in-several-directories).

The build fails when a driver uses something that the kernel does not have. Otherwise nobody would know before the driver is loaded.

## Sound

| Driver | For | Tested with |
|---|---|---|
| `HDAudio` | Intel HD Audio, whoever made it: nearly every PC since about 2005 | VirtualBox |
| `AC97` | The chipsets before that, from Intel, NVIDIA and AMD, about 1999 to 2005 | VirtualBox |

None of them has run on a real card yet. Hyper-V has no sound card, but [`rdpserv`](../Guide/Applications.md#rdpserv) works there.

`AC97` is simple, because every codec has the same registers. If the codec only has one rate, 48,000, the kernel converts.

HD Audio has a different codec in every PC. It is a net of DACs, mixers and pins, and `Codec.cpp` asks it what there is. From each pin that the BIOS describes as a socket for headphones, a line output or a speaker, it looks for the
shortest way to a DAC and opens it. All of them play the same. The speakers are silent while headphones are plugged in.

- Some notebooks need more than that, a command that only their manufacturer knows. Then the log has the pins, but nothing can be heard.
- Newer notebooks from Intel can have sound behind a signal processor, which needs software from Intel. There is no driver for that.
- Sound over HDMI or DisplayPort is digital, and not used.
- There is no recording from a microphone.

The log says what was found:

```
[Kernel] Driver HDAudio.bxd at 0x00CAB000, 72 KB
[Kernel] HD Audio: codec 0, pin 0x0a is for headphones
[Kernel] HD Audio: codec 0, pin 0x0b is a speaker
[Kernel] Sound: HD Audio (SigmaTel 7680), 44100 Hz.
```
