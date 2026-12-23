# Hyper-V and shutting down

In a virtual machine of Hyper-V, the kernel talks to Hyper-V itself. Anywhere else this part does nothing. It is in
`Source/Apps/Kernel/Source/HyperV`:

| File | What it does |
|---|---|
| `VMBus` | Finds the devices of Hyper-V, and moves packets to and from them |
| `Integration.cpp` | The heartbeat, and the request to shut down or restart |
| `SyntheticNetwork.cpp` | The network adapter, the one that is not "legacy" |
| `SyntheticMouse.cpp` | The mouse, which enters and leaves the window by itself |

## The VMBus

It belongs to Hyper-V: other virtual machines have their own ways. A device has a channel, which is memory that both sides can see, with a
ring for each direction. `VMBus::Initialize()` starts the thread `VMBus`, which does the rest:

1. It agrees on a version with Hyper-V: 4.0, 3.0 or 2.4.
2. It asks which devices there are, and opens a channel to those in `gChannels` in `VMBus.cpp`.
3. It waits for the interrupt of the bus (`IRQ_AllocateVector()`), and gives each packet to `Received()` of its device.

The messages of the bus arrive on one CPU, so the thread is pinned to the first one. Without that it only connected in a virtual machine with one CPU, or by luck.
The events, which say that a channel has something to read, arrive on the CPU that was named when the channel was opened. Each CPU has its own page for them (`SetUpCpu()`).

The log on the serial port displays it:

```
[Kernel] VMBus: version 4.0
[Kernel] VMBus: Heartbeat connected
[Kernel] VMBus: Shutdown connected
[Kernel] VMBus: Mouse connected
[Kernel] VMBus: Network connected
```

### Another device

1. Make a `VMBUSSERVICE` with the GUID of the device, and a function `Received()`. Declare it in `VMBus.h`.
2. Add it to `gChannels`.
3. `VMBus::Send()` answers. Use the `uId` of the packet that it answers.

With `bInInterrupt`, `Received()` runs in the interrupt: it must be short and can not wait. Without it, the thread calls it. A ring holds 12 KB.

A device with many packets needs more than this:

- `uRingPages` makes its rings larger.
- `Arrived()` instead of `Received()`: the interrupt only calls that, and the driver takes the packets itself with `VMBus::Receive()`, in its own thread and on any CPU.
- `VMBus::Share()` lets Hyper-V use more memory, for the data. The packets then only say where it is.
- `VMBus::AllowInterrupts()` turns the interrupts off while the driver is reading anyway.
- `uMoreChannels` is how many more channels the device can have. Hyper-V only offers them after the driver asked for them, in the protocol of the device. `VMBus::Number()` says which one
  a channel is, and that number also chooses its CPU. Closing the first one closes the others before it.

## The network adapter

`SyntheticNetwork.cpp` is a driver like those in [`Network`](Networking.md#cards), but there is no card. Two protocols are on top of each other: NVS, whose messages are the packets of the channel, and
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

There the disk is the limit, so more channels change nothing. `netstress /server` uses no files. The PC talks to it, with one channel and with one for each CPU:

| | 4 CPUs, 1 channel | 4 CPUs, 4 channels | 8 CPUs, 1 channel | 8 CPUs, 8 channels |
|---|---|---|---|---|
| TediOS sends, one connection | 164 to 167 MB/s | 192 to 196 MB/s | 155 to 159 MB/s | 183 MB/s |
| TediOS sends, 8 connections | 170 to 252 MB/s | 399 to 642 MB/s | 134 to 142 MB/s | 510 to 585 MB/s |
| TediOS sends, 16 connections | 213 to 257 MB/s | 536 to 624 MB/s | 154 to 233 MB/s | 675 to 691 MB/s |
| TediOS receives, one connection | 78 to 84 MB/s | 75 to 81 MB/s | 78 to 79 MB/s | 78 MB/s |
| TediOS receives, 8 connections | 184 to 192 MB/s | 377 to 410 MB/s | 167 to 169 MB/s | 391 to 392 MB/s |
| Short connections, 12 at once | 955 to 1,025 per second | 1,019 to 1,077 per second | 966 to 1,001 per second | 1,089 to 1,098 per second |

One connection stays in one lane, so it gains little. Three to seven runs on 4 CPUs and one or two on 8.

## The mouse

The mouse of Hyper-V sends positions, not movements. `Mouse::HandlePosition()` puts the pointer there.

A game that [captures the mouse](../API/Mouse.md#looking-around) needs movements, which have no end at the edge of a window. So
`Mouse::Capture()` closes the channel, and Hyper-V goes back to the PS/2 mouse. After the game the channel is opened again.

## Shutting down

`Power::ShutDown(bRestart)` in `Core/Power.cpp` turns the system off or restarts it. Hyper-V calls it, and so does the power button.

1. Every window gets `WINDOWEVENT_CLOSE`, and a form closes as if its X was clicked. Notepad asks about changes that are not saved.
2. After 15 seconds (`CLOSE_TIME`), or when all windows are closed, the other processes are terminated.
3. The kernel waits until no file is being written.
4. The system turns off or restarts. If it can not turn itself off, it says that it is safe to do so.

Changes that nobody saved within these 15 seconds are lost.

## ACPI

`Core/Acpi.cpp` reads the tables of the BIOS. The kernel uses them to find the [other CPUs](Scheduler-Design.md), to turn off, and for the
power button. It has no interpreter for the programs in those tables (AML), which has two results:

- Only a "fixed" power button works, which is a bit in a register. `Power` looks at it 5 times per second. With the other kind, ACPI stays
  off, and the BIOS turns the system off at once. The log says which one it is.
- The button of a laptop, its lid and its battery are not supported.
