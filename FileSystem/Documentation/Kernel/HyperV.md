# Hyper-V and shutting down

In a virtual machine of Hyper-V, the kernel talks to Hyper-V itself. Anywhere else this part does nothing. It is in
`Source/Apps/Kernel/Source/HyperV`:

| File | What it does |
|---|---|
| `VMBus` | Finds the devices of Hyper-V, and moves packets to and from them |
| `Integration.cpp` | The heartbeat, and the request to shut down or restart |
| `Source\Drivers\HyperVNetwork` | The network adapter, the one that is not "legacy": a [driver](Drivers.md) that is loaded |
| `SyntheticMouse.cpp` | The mouse, which enters and leaves the window by itself |
| `SyntheticVideo.cpp` | The size of the screen, and hides the pointer that Hyper-V draws |
| `SyntheticKeyboard.cpp` | The keyboard |
| `SyntheticDisks` | The disks and CD drives on SCSI controllers |

A generation 1 machine also has the devices of an old PC: a PS/2 keyboard and mouse, and IDE disks. A generation 2 machine starts with UEFI and has none of those, only what is on the VMBus.

## The VMBus

It belongs to Hyper-V: other virtual machines have their own ways. A device has a channel, which is memory that both sides can see, with a
ring for each direction. `VMBus::Initialize()` starts the thread `VMBus`, which does the rest. It runs before the file system, which needs the disks. The other CPUs start later, and `VMBus::StartOnOthers()`
gives them their part then.

1. It agrees on a version with Hyper-V: 4.0, 3.0 or 2.4.
2. It asks which devices there are, and opens a channel to those in `gChannels` in `VMBus.cpp`.
3. It waits for the interrupt of the bus (`IRQ_AllocateVector()`), and gives each packet to `Received()` of its device.

The messages of the bus arrive on one CPU, so the thread is pinned to the first one. Without that it only connected in a virtual machine with one CPU, or by luck.
The events, which say that a channel has something to read, arrive on the CPU that was named when the channel was opened. Each CPU has its own page for them (`SetUpCpu()`).

The log on the serial port displays it:

```
[Kernel] VMBus: version 4.0
[Kernel] VMBus: SCSI controller connected
[Kernel] VMBus: Keyboard connected
[Kernel] VMBus: Heartbeat connected
[Kernel] VMBus: Shutdown connected
[Kernel] VMBus: Mouse connected
[Kernel] VMBus: Network connected
```

### Another device

1. Make a `VMBUSSERVICE` with the GUID of the device, and a function `Received()`. Declare it in `VMBus.h`.
2. Add it to `gChannels`, as often as there can be devices of that kind, and change `PRIMARY_CHANNELS`.
3. `VMBus::Send()` answers. Use the `uId` of the packet that it answers.

With `bInInterrupt`, `Received()` runs in the interrupt: it must be short and can not wait. Without it, the thread calls it. A ring holds 12 KB.

A device with many packets needs more than this:

- `uRingPages` makes its rings larger.
- `Arrived()` instead of `Received()`: the interrupt only calls that, and the driver takes the packets itself with `VMBus::Receive()`, in its own thread and on any CPU.
- `VMBus::Share()` lets Hyper-V use more memory, for the data. The packets then only say where it is.
- `VMBus::SendWithMemory()` sends a packet with the address of memory that is only for this one. Hyper-V reads or writes it before it answers.
- `VMBus::AllowInterrupts()` turns the interrupts off while the driver is reading anyway.
- `uMoreChannels` is how many more channels the device can have. Hyper-V only offers them after the driver asked for them, in the protocol of the device. `VMBus::Number()` says which one
  a channel is, and that number also chooses its CPU. Closing the first one closes the others before it.

## The network adapter

`HyperVNetwork.cpp` is a driver like [the others for the network](Networking.md#cards), but there is no card. Two protocols are on top of each other: NVS, whose messages are the packets of the channel, and
RNDIS, the messages in the shared memory, with the frames in them.

1. The thread of the VMBus opens the channel, and shares 4 MB for received frames and 2 MB for sent ones.
2. `SetUp()` asks one question after the other: the version, where the memory is, the address of the adapter, and which frames it wants. `Network::Initialize()` waits for that, about 8 ms.
3. A frame that is sent is copied to a free section of the memory. The section is free again when Hyper-V answers.
4. A packet that arrives lists where the frames are. They are read, and then the packet is answered, which gives the places back.

If the channel is closed and opened again, all of it starts over (`gOpenings`).

### A channel for each CPU

After `SetUp()`, `AskChannels()` asks for one channel for each CPU, 16 at most. The log says how many there are: `Network: 4 channels`. Each has its own rings, its own part of the memory for
sent frames and its own interrupt, so the CPUs do not wait for each other in the driver.

Hyper-V puts all frames of a connection in the same channel. It makes a number of the addresses and ports of the frame, and looks in a table which channel that is. The driver gives it the key
for that number and the table, the same ones that [the network code](Networking.md#lanes) uses. So a frame arrives on the CPU where its connection is handled.

### How fast it is

With 4 CPUs, `webserv` sends a file of 1.5 MB to the PC this fast:

| | Legacy adapter | This one |
|---|---|---|
| One connection | 10 MB/s | 36 MB/s |
| Eight connections | 11 MB/s | 72 MB/s |

With [`rdpserv`](../Guide/Applications.md#rdpserv), this long until all of a changed picture of 1024 x 768 has arrived. Compressed pictures are so small that the adapter hardly matters:

| | Legacy adapter | This one |
|---|---|---|
| Not compressed, 3.2 MB | 247 ms | 19 ms |
| Compressed, 92 KB, by a client that keeps nothing of earlier pictures | 17 ms | 10 ms |
| Compressed, 14 KB, when most of it was sent before | 23 ms | 23 ms |

For `webserv` the disk is the limit, so more channels change nothing. `netstress /server` uses no files. The PC talks to it, with one channel and with one for each CPU:

| | 4 CPUs, 1 channel | 4 CPUs, 4 channels | 8 CPUs, 1 channel | 8 CPUs, 8 channels |
|---|---|---|---|---|
| TediOS sends, one connection | 164 to 167 MB/s | 192 to 196 MB/s | 155 to 159 MB/s | 183 MB/s |
| TediOS sends, 8 connections | 170 to 252 MB/s | 399 to 642 MB/s | 134 to 142 MB/s | 510 to 585 MB/s |
| TediOS sends, 16 connections | 213 to 257 MB/s | 536 to 624 MB/s | 154 to 233 MB/s | 675 to 691 MB/s |
| TediOS receives, one connection | 78 to 84 MB/s | 75 to 81 MB/s | 78 to 79 MB/s | 78 MB/s |
| TediOS receives, 8 connections | 184 to 192 MB/s | 377 to 410 MB/s | 167 to 169 MB/s | 391 to 392 MB/s |
| Short connections, 12 at once | 955 to 1,025 per second | 1,019 to 1,077 per second | 966 to 1,001 per second | 1,089 to 1,098 per second |

One connection stays in one lane, so it gains little. Three to seven runs on 4 CPUs and one or two on 8.

## The disks

`SyntheticDisks.cpp` speaks SCSI: a packet has a command, and where the memory for the data is. Hyper-V copies the data itself, and answers with the status.

1. `Core/Entry.cpp` waits in `SyntheticDisks::WaitForDisks()` until the disks are known, because TediOS may have started from one.
2. The thread `SCSI` asks four questions at the start of a controller: begin, the version, its properties, end. Then it asks each of the 64 places what is in it.
3. A disk becomes a channel of `ATADisks`, like a SATA, NVMe or USB disk. So the file system, `diskman`, `format` and the installer use it like any other.
4. When a disk is added or taken out while the machine runs, Hyper-V says that something has changed, and the thread looks at all places again. A disk is recognized by its number, so
   another one in the same place counts as new.

The first CD drive is the drive `D:`, if there is none on IDE or SATA. Hyper-V says only once why a command failed, together with the answer. `CDDrive` asks for that later, so `Packet()` keeps it.
When the disc is replaced, Hyper-V takes the old one out, and only puts the new one in after the system has asked what happened (`CDDrive::TakeEvent()`).

- One command at a time for each controller, of up to 128 KB, through one buffer.
- Up to 4 controllers, and 16 disks over all. The file system uses 8 of them.
- If a command gets no answer within two minutes, the controller is not used anymore: Hyper-V could still write to the buffer.
- Not used: disks with sectors of 4096 bytes that do not emulate 512, what is past 2 TB, and a new size of a disk before the next start.

Take a disk out only when nothing is being written to it. The write cache does not know that it can go.

## The keyboard

It sends the same codes as a PS/2 keyboard, and the interrupt gives them to `Keyboard`. "Type clipboard text" sends characters instead: `Keyboard::HandleCharacter()` finds the key that types one, as on a US
keyboard. Others are left out. The channel is also used in a generation 1 machine, where the PS/2 keyboard is silent then.

## The mouse

The mouse of Hyper-V sends positions, not movements. `Mouse::HandlePosition()` puts the pointer there.

A game that [captures the mouse](../API/Mouse.md#looking-around) needs movements, which have no end at the edge of a window. So
`Mouse::Capture()` closes the channel, and Hyper-V goes back to the PS/2 mouse. After the game the channel is opened again.

A generation 2 machine has no PS/2 mouse. The channel stays open there, and the game gets the difference between two positions. Outside the
window there are no positions. So when the mouse goes over an edge, `Mouse::Push()` lets the movement go on at a fixed speed, until the mouse
comes back. The same goes for a USB mouse that sends positions.

## The pointer of Hyper-V

Hyper-V always draws a pointer where the mouse of Windows is. It is a small dot, until the system says what else. In a generation 2 machine
`SyntheticVideo.cpp` gives it one pixel that can almost not be seen, because TediOS draws its own pointer. It does that again when a window
to the machine is opened.

## The size of the screen

UEFI only has a screen of 1024 x 768 in a generation 2 machine. `SyntheticVideo.cpp` asks Hyper-V how large it can be, and `SetSize()` changes it. `GraphicsScreen`
offers the usual sizes up to that, all with 32 bits per pixel. In text mode, and for a blue screen, it goes back to the size of UEFI.

- Without a setting, the largest one is 1920 x 1080: Hyper-V allows 1920 x 1200, but gives 8 MB of memory, which is too little for that.
- `Set-VMVideo -VMName TediOS -ResolutionType Single -HorizontalResolution 2560 -VerticalResolution 1440` allows more, while the machine is off.
- The picture stays at the address that UEFI has given it. There is a message to set another one, but the memory is gone for a moment then,
  and the text that is displayed meanwhile causes a General Protection Fault.
- While a window to the machine is open, Hyper-V asks for the parts of the picture that changed. In the size of UEFI it finds them by itself, but after another
  size was set it misses most of them, and the window keeps old pointers and halves of menus. So everything that draws calls `SyntheticVideo::Changed()`, and a
  thread sends the parts, at most every 10 milliseconds. A blue screen has no threads: it calls `ShowAll()`. A screenshot of Hyper-V reads the memory, and is
  right without all this: test the screen in a window that is open while the size changes.
- A generation 1 machine has the sizes of its VGA card. The device is not used there.

## Shutting down

`Power::ShutDown(bRestart)` in `Core/Power.cpp` turns the system off or restarts it. Hyper-V calls it, and so do the power button and [`ShutDown()`](../API/System.md#ending) of an application, like
*End Session* on the desktop.

1. Every form gets `FORMEVENT_CLOSE`, and a form closes as if its X was clicked. Notepad asks about changes that are not saved.
2. After 15 seconds (`CLOSE_TIME`), or when all forms are closed, the other processes are terminated.
3. The kernel waits until no file is being written.
4. The system turns off or restarts. If it can not turn itself off, it says that it is safe to do so.

Changes that nobody saved within these 15 seconds are lost.

## ACPI

`Core/Acpi.cpp` reads the tables of the BIOS. The kernel uses them to find the [other CPUs](Scheduler-Design.md), to turn off, and for the
power button. It has no interpreter for the programs in those tables (AML), which has two results:

- Only a "fixed" power button works, which is a bit in a register. `Power` looks at it 5 times per second. With the other kind, ACPI stays
  off, and the BIOS turns the system off at once. The log says which one it is.
- The button of a laptop, its lid and its battery are not supported.
