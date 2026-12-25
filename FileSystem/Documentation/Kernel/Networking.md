# Networking

TCP/IP is in `Source/Apps/Kernel/Source/Network`. What processes use is in [Network](../API/Network.md).

| File | What it does |
|---|---|
| `Network.cpp` | Ethernet, ARP, IPv4, ping, DHCP and DNS, and the network thread |
| `TCP.cpp` | TCP |
| `UDP.cpp` | UDP for processes |
| `NetDevice.h` | What a driver has to have |
| `NetStack.h` | What these files share |

## Cards

Each driver is a [file](Drivers.md) in `System\Drivers`, with its source in a directory of `Source\Drivers`. The kernel only loads the one for the card that the PC has. With several cards, the first that works is used.

| Driver | Card | Where |
|---|---|---|
| `HyperVNetwork` | None, a device of the [VMBus](HyperV.md#the-network-adapter) | The network adapter of Hyper-V |
| `Tulip` | DEC 21140 | The legacy network adapter of Hyper-V |
| `NE2000` | NE2000, ISA or PCI (Realtek 8029) | Bochs, PCs of the 1990s |
| `E1000` | Intel PRO/1000 for PCI: 82540, 82541, 82543, 82545, 82547 | VirtualBox, Bochs, other virtual machines, PCs from about 2001 to 2006 |
| `I217` | Intel I217, I218 and I219, 1 Gbit/s, all versions up to the Core Ultra | Part of Intel's chipsets since 2013, in many office PCs and notebooks |
| `I225` | Intel I225 and I226, 2.5 Gbit/s, also the I220 and I221 | On mainboards since about 2020 |
| `RTL8111` | Realtek 8111 and 8168, 1 Gbit/s, also the 8411 | On the mainboards of many PCs since about 2006 |
| `RTL8125` | Realtek 8125, 2.5 Gbit/s, also the 8125K, the 9151A and the Killer E3000 | On the mainboards of many PCs since about 2019 |
| `RTL8139` | Realtek RTL8139, 100 Mbit/s | PCs from about 1998 to 2008 |

Some newer PCs have a Realtek 8126 (5 Gbit/s) or an Intel I210 or I211, and there is no driver for those yet, nor for Wi-Fi. The start screen and the log then display which card it
is, like `Network: no driver works with the card 8086:1533.`

| Driver | Tested with |
|---|---|
| `HyperVNetwork`, `Tulip` | Hyper-V |
| `E1000` | VirtualBox, with several CPUs and many connections at once. Bochs |
| `NE2000` | Bochs: DHCP, ping, and connections in both directions with every byte checked |
| `RTL8139` | Only a model of the card on Windows: 880,000 received frames, with damaged ones between them |
| `I217` | Only a model of the card on Windows, for each of its 63 device numbers, with and without a management engine, asleep or awake: 6 million received and 8 million sent frames, with damaged frames, full rings, unplugged cables and a card that stops |
| `I225` | Only a model of the card on Windows, for each of its 14 device numbers: 1.8 million received and 2.5 million sent frames, with the same trouble |
| `RTL8111` | Only a model of the card on Windows, for each of its 17 versions: 5 million received and 8 million sent frames, with damaged frames, full rings and errors of the bus |
| `RTL8125` | Only a model of the card on Windows, for each of its 8 versions, cold and warm: 2.4 million received and 4 million sent frames, with the same trouble. Its settings are compared with the source of Linux |

No driver has run on a real card yet. The tests before December 2026 are from when the drivers were a part of the kernel. [A real PC](../Guide/Installing.md#the-network-of-a-real-pc) says what to look at.

[Changing the kernel](Extending.md#a-new-network-card) says how to
add a card.

## The address

`Network::Initialize()` reads [`System\Network.yaml`](../Guide/Network.md) from `C:`, and then uses that address or starts DHCP. `ParseNetworkSettings()` in
`Common/NetworkSettings.cpp` understands the file, also for `ipconfig /reload`. A name is asked of each DNS server in turn, for 2 seconds each, until one
answers. That a name does not exist is an answer, and an error of the server is not.

DHCP was tested with the server of Windows on the "Default Switch", and with one that ignores the first question, gives an address for 16 seconds, and refuses it later: TediOS asks again after 3 seconds, renews the address after half of its time,
and asks for a new one at once when it is refused. A server that starts with TediOS uses `Network::WaitForAddress()`, which only waits. It must not ask by itself, that would throw away an address that has just come.

## The Realtek 8111

All versions of the chip have the same numbers on the PCI bus. The driver reads which one it is, and displays it: `Network: Realtek 8111H at port 0xe000`. A version that it does not know is not used, the
log says which. `gVersions` in `RTL8111.cpp` has them all, in families that are set up in the same way.

- The driver uses the I/O ports of the card, like those of the other cards. Interrupts come over the interrupt line, not as messages (MSI).
- `PCI::PowerOn()` wakes the card, because Windows can leave it asleep, and forbids it to turn off its PCI Express connection when it is idle.
- From the 8111G on, the chip can still work for the BIOS. `TakeFromBios()` ends that.
- If there is a link already, it stays. Otherwise the card and the switch agree on a speed, which takes about 3 seconds. DHCP asks again until then.
- After an error of the bus the card does nothing anymore. The driver starts it again, and the log says `the card stopped`.

## The Realtek 8125

It is the successor of the 8111 and sends and receives in the same way. `Common\Realtek.cpp` has that part, the rings of descriptors, for both drivers. The log displays the version too, for example
`Network: Realtek 8125B`.

- Its registers are memory and not I/O ports. `PCI::MemoryBase()` says where, and `Paging_MapRegisters()` makes the pages available that the driver uses. That must be below 512 GB.
- It needs many settings that Realtek does not explain. They are tables in `RTL8125.cpp`, one for each version and part of the chip, with the values that the drivers of Linux and OpenBSD use.
- The PHY is the part of the chip that drives the cable. Realtek has newer software for it, in files that other systems load into the chip at each start. TediOS does not: the chip works with the software that it came with.
  If a link is slower than with Windows, or gets lost, that is the first suspect.
- The PHY always starts again with its new settings, so there is no link in the first few seconds. DHCP asks again until then.
- It does not save power: no Energy Efficient Ethernet, and the PCI Express connection stays on.

## The Intel I217 to I219

They have two halves: the MAC is a part of the chipset, and the PHY, which drives the cable, is a chip of its own. The log only displays the name, like `Network: Intel I219`. `gVersions` in `I217.cpp` has the
device numbers and the generation of each. `Common\Intel.cpp` has the registers and the rings of descriptors, for this driver and the next.

- The management engine of the chipset (ME) uses the PHY too. The driver takes a flag before each access and gives it back afterwards. The ME can also forbid to reset the PHY, then the driver leaves that out.
- The PHY can be in a deep sleep, or on its slow connection, when TediOS starts. `WakePhy()` tries one way after the other until it answers. If it does not, the log says `the PHY of the Intel card does not answer`.
- Some settings of the PHY are in the flash memory of the BIOS. The driver reads them there. It never writes to the flash memory.
- `LinkChanged()` sets the connection of the two halves for the speed of the link, each time that this changes.
- An I219 can hang in a reset while it still has descriptors. `FlushRings()` prevents that.

## The Intel I225 and I226

One chip with everything, and simpler. Its firmware uses the PHY too, so there is a semaphore for that. The first revision of the I225 loses frames at 2.5 Gbit/s that come too close together. The driver then leaves
a larger gap, but the other side does not know about it.

Both drivers start the card again if it has not sent a frame for 2 seconds although there is a link, and the log says `the card stopped`. Neither saves power: no Energy Efficient Ethernet, and the PCI Express connection
stays on.

## How it works

The card interrupts when a frame arrives. The handler only turns off that interrupt and wakes a network thread. The thread takes all frames,
handles them, runs the timers of DHCP and TCP, and wakes the system calls that wait. It also looks every 100 ms without an interrupt, and the log
says so if frames keep arriving without one ("does not arrive anymore"). A card
whose interrupt does not work is polled every 5 ms.

PCI cards use the interrupt that the BIOS gave them. For an ISA NE2000, which is set with jumpers, the driver makes the card interrupt and looks
which one came.

ARP, ping, UDP, DNS and DHCP have one lock, `gNetworkLock`, which is only given back where they wait. Ping, DNS and DHCP also have `gNetQuestionLock`: each
remembers one question at a time. TCP has its own locks, see [Lanes](#lanes). A driver is only called with `gDeviceLock`, except for its interrupt handler, or if it says that it can work on
several CPUs at once (`bParallel`).

The network works while processes do other things: the PC answers pings, and connections go on. Connections belong to the process that made them, and
are closed when it ends.

Packets to its own address or to `127.x.x.x` never go to the card: `SendIp()` puts them in the queue of a lane, which its thread reads first. So a process
can talk to a server on the same system. It still needs a network card and an address.

## Lanes

TCP works on all CPUs at once. There is a lane (`NETLANE`) for each CPU, 16 at most, with its own thread, lock, sockets and buffers. Every connection belongs to one lane for as long as it
exists, so connections of different lanes never wait for each other.

`FlowLane()` chooses the lane from the addresses and ports, with the "Toeplitz" hash that network cards use too. A card that can sort the frames itself gets the same key, and puts each
frame in the queue of the right lane. Only [the adapter of Hyper-V](HyperV.md#a-channel-for-each-cpu) does that so far. With all other cards, the thread of the first lane takes every frame
and does the work of the other lanes with their locks. That is also what happens to a frame in the wrong queue, so nothing depends on the card doing it right.

A handle says which lane it belongs to: 1 + index * 16 + lane. A port that listens has no lane, because its connections come in all of them. It is a `LISTENER`, with a queue of the connections
that are ready.

A system call waits for its own socket (`WaitSocket()`), and is only woken when something happens to that one.

Scroll Lock writes to the log how many frames and interrupts each lane had, and how long threads waited for its lock.

## TCP

Sockets are made when they are first needed, up to 16,384 for the whole system, and used again. Each one in use has a send and a receive
buffer, which start with 16 KB. They are freed as soon as the connection is closed on both sides, before the time that it is remembered. Without memory for them, a connection is refused. Up to 16 connections can wait for `Accept()` on a port.

**Receiving.** The other side can only send as much as fits in the receive buffer in the time that a packet and its ACK take. With 16 KB and 40 ms that is
400 KB/s, however fast the line is. So the buffer doubles while the process reads fast (`GrowReceiveBuffer()`), up to 256 KB. It stays that large until the connection
ends. All buffers together get at most 1/16 of the memory for growing; after that, connections keep what they have. Connections of the system to
itself don't grow: they are fast enough with 16 KB.

A window above 64 KB needs the option "window scale" (RFC 7323), which both sides must have. Without it the buffer grows to 64 KB.

Segments that arrive after a lost one are kept in the buffer, at the place where they belong, and `Ranges` says which parts are there. The ACKs tell the
other side ("SACK", RFC 2018), so it only has to send the lost one again. A connection remembers up to 32 such parts.

**Sending.** The send buffer has everything that is on the way, so it grows like the receive buffer: it doubles when it is full and the connection could have more on the
way (`GrowSendBuffer()`), up to 256 KB.

How much is on the way at once is limited by the window of the other side, and by the congestion window (RFC 5681), which guesses what the line can take. It starts with 10
segments and doubles with every round trip. When something gets lost it is halved, and from then on grows by one segment per round trip. After a pause it starts with 10
segments again.

The SACKs of the other side say what is missing. A segment counts as lost when more than two segments after it arrived, and only the lost ones are sent again (RFC 6675). If the
other side has no SACK, three ACKs for the same byte mean that the segment there is lost, and one lost segment is sent again per round trip.

When no ACK comes in time, everything after the last confirmed byte is sent again, starting with one segment. That time comes from the measured round trips (RFC 6298): at least
300 ms, 1 second until one was measured, and twice as long after each try. When the other side has no room, one byte is sent from time to time: the answer says if there
is room again, in case the message about that got lost.

[`netstress`](../Guide/Running.md#applications-that-test-tedios) tests all of this. Run it after every change.

## What is left out

- IPv6, and IP fragments: they are dropped, and packets that are sent have "don't fragment".
- A routing table: there is one gateway.
- TCP options except the segment size, window scale and SACK.

## Constants

| Constant | Where | Value | Meaning |
|---|---|---|---|
| `TCP_SOCKETS` | `TCP.cpp` | 16384 | The most connections |
| `TCP_RX_SIZE`, `TCP_TX_SIZE` | `TCP.cpp` | 16384 | The buffers of a connection at first, in bytes |
| `TCP_RX_MAX`, `TCP_RX_UNSCALED` | `TCP.cpp` | 262144, 65536 | How large the receive buffer gets, with and without window scale |
| `TCP_TX_MAX` | `TCP.cpp` | 262144 | How large the send buffer and the congestion window get |
| `TCP_FIRST_WINDOW` | `TCP.cpp` | 14600 | The congestion window of a new connection, 10 segments |
| `TCP_GROW_TIME` | `TCP.cpp` | 500 | The receive buffer doubles when half of its size is read within so many milliseconds |
| `TCP_GROW_SHARE`, `TCP_GROW_MOST` | `TCP.cpp` | 16, 1 GB | All buffers together grow by at most this part of the memory, and never by more than 1 GB |
| `TCP_MAX_RANGES` | `TCP.cpp` | 32 | Parts of a connection that can wait for something missing before them |
| `TCP_MAX_PENDING` | `TCP.cpp` | 16 | Connections that wait for `Accept()` |
| `TCP_MSS` | `TCP.cpp` | 1460 | The most data in one packet |
| `TCP_FIRST_RTO`, `TCP_MIN_RTO`, `TCP_MAX_RTO`, `TCP_MAX_RETRIES` | `TCP.cpp` | 1000, 300, 8000, 10 | Milliseconds before something is sent again: before a round trip was measured, at least, and at most. And how often |
| `TCP_DUPLICATES` | `TCP.cpp` | 3 | ACKs for the same byte until it is sent again at once |
| `TCP_TIME_WAIT` | `TCP.cpp` | 2000 | Milliseconds that a closed connection is remembered. Much shorter than the standard |
| `TCP_ORPHAN_LIMIT` | `TCP.cpp` | 30000 | Milliseconds until a closed connection that the other side does not finish is reset |
| `NET_MAX_LANES` | `NetStack.h` | 16 | The most lanes |
| `NET_FLOWS` | `NetStack.h` | 128 | Values of the hash, which are dealt out to the lanes in turn |
| `LOOP_FRAMES` | `NetStack.h` | 256 | Packets of the system to itself that can wait in a lane. More are lost, and sent again |
| `UDP_SOCKETS`, `UDP_BUFFER_SIZE` | `UDP.cpp` | 8, 8192 | UDP ports of all processes, and the buffer of each |
| `ARP_ENTRIES`, `ARP_LIFETIME` | `Network.cpp` | 16, 600000 | Addresses that are remembered, and for how many milliseconds |
| `NET_DNS_SERVERS` | `SysCall.H` | 3 | The most DNS servers |
| `DHCP_RETRY` | `Network.cpp` | 3000 | Milliseconds between questions for an address |
| `NET_WAIT_INTERRUPT`, `NET_WAIT_POLLING` | `Network.cpp` | 100, 5 | Milliseconds that a network thread waits, with and without interrupts |

A UDP port of 0 picks a free one from 40000 to 49151.
