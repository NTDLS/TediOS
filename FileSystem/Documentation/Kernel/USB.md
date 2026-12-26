# USB

TediOS has drivers of its own for USB keyboards, mice, hubs and disks, on all four kinds of controllers. They are in `Source/Apps/Kernel/Source/USB`:

| File | What it does |
|---|---|
| `USB.cpp`, `USB.h` | Finds the controllers, and the devices on their ports |
| `UsbHost.h` | What the parts share: controllers ("hosts"), devices, pipes and transfers |
| `XHCI.cpp` | Controllers of USB 3, which also have the USB 2 and 1.1 devices of the PC |
| `EHCI.cpp` | Controllers of USB 2, only for high speed devices |
| `OHCI.cpp`, `UHCI.cpp` | Controllers of USB 1.1, also next to an EHCI one, for the slower devices |
| `Hub.cpp` | The ports of hubs, up to 5 hubs behind each other |
| `UsbInput.cpp` | Keyboards and mice |
| `UsbDisks.cpp` | Disks, sticks and card readers |

## The BIOS

Before the kernel starts a controller, the BIOS has it. It makes USB keyboards and mice look like PS/2 ones, and reads USB disks. The kernel takes the controllers
away from it, and it can do neither after that. A BIOS call for a USB disk could then hang. So the order in `Core/Entry.cpp` matters:

1. `BiosDisks::Initialize()` reads what it needs, and counts the USB disks that the BIOS knows.
2. `USB::Initialize()` finds the controllers. A thread takes them from the BIOS and looks for devices, while the kernel goes on.
3. `BiosDisks::Choose()` leaves out the USB disks.
4. `USB::WaitForDisks()` waits for as many disks as the BIOS knows, before the file system looks for the letters. A disk that the BIOS did not see is
   not waited for: it gets its letter a little later.
   With UEFI there is no such number. If the loader came from a USB disk, `USB::WaitForBootDisk()` waits for the disk with its UID.
5. `USB::StartInterrupts()`, after the other CPUs have started. Until then the controllers are polled.

A PC without a PS/2 controller works too: its port then reads 0xFF, and `PS2Controller` leaves it alone.

## Devices

One thread does all that takes long: it resets a port, gives the device an address, reads its descriptors, and offers each of its interfaces to
`Hub_Attach()`, `UsbInput_Attach()` and `UsbDisks_Attach()`. It also sees what is plugged in or out later. The log has a line for each device:

```
[Kernel] USB: xHCI controller 8086:1e31 with 14 ports.
[Kernel] USB: a keyboard, 80ee:0010.
[Kernel] USB: disk VBOX HARDDISK with 65536 sectors is channel 3.
```

A device that no driver wants has the line `there is no driver for device`, with its numbers.

**Keyboards and mice** describe in their report descriptor what is where in their reports, and `ParseReports()` reads that. So a mouse has its wheel, and a tablet
its position. If it can not be read, a keyboard or mouse is asked for the simple reports that were made for the BIOS. The keys and movements go on to
`Keyboard.cpp` and `Mouse.cpp`, like those of PS/2, and several keyboards and mice work together.

**Disks** are channels of `ATADisks`, after those of SATA and NVMe. So the file system, `diskman`, `format` and the installer use them like any other disk. The
[write cache](DiskCache.md) leaves them out: a stick can be pulled out at any time. When it is, its letter is gone, and it comes back with the stick. Do not
do that while something is written to it.

## Interrupts

A controller sends its interrupts as messages (MSI) if it can. Otherwise it uses its line, which PCI devices can share: see `IRQ_InstallPci()` in `Core/IRQ.H`.
If no interrupt ever arrives, or there is no line, it is polled every 4 ms. All controllers are also asked every 100 ms, in case an interrupt got lost.

If something holds a shared line and no driver is responsible for it, the CPU would do nothing but handle that interrupt. After 20,000 such interrupts in a row the line is
turned off, the log says so, and the drivers on it poll.

## Locks

`gStorageLock` comes first, then the lock of a disk (`BULKDEVICE::Lock`), of the requests to a device (`USBDEVICE::Lock`) and of the commands of a controller
(`HOST::CommandLock`). `HOST::Lock` is a `KLOCK` for the transfers, which the interrupt handler takes too. The function in `USBTRANSFER::pDone` is called with it: it must not wait.

## Constants

| Constant | File | Value | What it is |
|---|---|---|---|
| `USB_HOSTS` | `UsbHost.h` | 12 | Controllers |
| `USB_MAX_PORTS`, `HUB_MAX_PORTS` | `UsbHost.h`, `Hub.cpp` | 64, 15 | Ports of a controller and of a hub |
| `POOL_PAGES` | `USB.cpp` | 384 | 1.5 MB for all that the controllers read and write, below 4 GB |
| `POLL_TIME`, `RESCUE_TIME` | `USB.cpp` | 4, 100 | Milliseconds between two looks at a controller without and with interrupts |
| `DISK_WAIT_TIME` | `USB.cpp` | 10000 | Milliseconds that the start waits at most for the disks |
| `REPEAT_DELAY`, `REPEAT_TIME` | `UsbInput.cpp` | 500, 30 | Milliseconds until a key repeats, and between its repeats |
| `DISK_TIMEOUT`, `TRIES` | `UsbDisks.cpp` | 10000, 3 | Milliseconds for one command of a disk, and how often it is tried |
| `IRQ_UNWANTED` | `Core/IRQ.cpp` | 20000 | Interrupts in a row that no driver wanted, before the line is turned off |

## Not there

- Other devices, like sound, cameras, serial and network adapters.
- Disks with sectors that are not 512 bytes, and the faster UAS protocol. Disks with UAS also have the older one, which is used.
- The controllers of the newest PCs can be hidden behind Thunderbolt: those are not looked for.

## Testing

Hyper-V has no USB controller for a generation 1 machine. VirtualBox has all but UHCI (`--usb-ohci`, `--usb-ehci`, `--usb-xhci`, with `--keyboard usb` and `--mouse usb` or
`usbtablet`). Bochs has all four, and hubs, for example with `pci: enabled=1, chipset=i440fx, slot1=usb_uhci` and
`usb_uhci: enabled=1, port1=mouse, port2=disk, options2="path:stick.img"`. Three things that fail in Bochs 3.1 are its own mistakes:

- A keyboard or mouse on UHCI, or on the slower controller next to EHCI, stops working after a while. Disks there do work.
- Devices behind a hub on xHCI are not found.
- Its keyboard sends Shift too late when keys are typed fast.
