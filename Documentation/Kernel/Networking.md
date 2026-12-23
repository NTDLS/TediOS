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

The first card that is found is used.

| Driver | Card | Where |
|---|---|---|
| `../HyperV/SyntheticNetwork.cpp` | None, a device of the [VMBus](HyperV.md#the-network-adapter) | The network adapter of Hyper-V |
| `Tulip.cpp` | DEC 21140 | The legacy network adapter of Hyper-V |
| `NE2000.cpp` | NE2000 | Bochs, old PCs |
| `E1000.cpp` | Intel PRO/1000 | Many PCs, other virtual machines |
| `RTL8139.cpp` | Realtek RTL8139 | Many PCs |

[Changing the kernel](Extending.md#a-new-network-card) says how to
add a card.

## The address

`Network::Initialize()` reads [`System\Network.yaml`](../Guide/Network.md) from `C:`, and then uses that address or starts DHCP. `ParseNetworkSettings()` in
`Common/NetworkSettings.cpp` understands the file, also for `ipconfig /reload`. A name is asked of each DNS server in turn, for 2 seconds each, until one
answers. That a name does not exist is an answer, and an error of the server is not.

## How it works

The card interrupts when a frame arrives. The handler only turns off that interrupt and wakes the network thread. The thread takes all frames,
handles them, runs the timers of DHCP and TCP, and wakes the system calls that wait. It also looks every 100 ms without an interrupt, and the log
says so if frames keep arriving without one ("does not arrive anymore"). A card
whose interrupt does not work is polled every 5 ms.

PCI cards use the interrupt that the BIOS gave them. For an ISA NE2000, which is set with jumpers, the driver makes the card interrupt and looks
which one came.

All of the network code has one lock, `gNetworkLock`, which is only given back where it waits. Ping, DNS and DHCP also have `gNetQuestionLock`: each
remembers one question at a time. The drivers are only called with the lock, except for their interrupt handlers.

The network works while processes do other things: the PC answers pings, and connections go on. Connections belong to the process that made them, and
are closed when it ends.

Packets to its own address or to `127.x.x.x` never go to the card: `SendIp()` puts them in a queue that the network thread reads first. So a process
can talk to a server on the same system. It still needs a network card and an address.

## TCP

Sockets are made when they are first needed, up to 16,384 for the whole system, and used again. Each one in use has a receive and a send buffer of
16 KB, which are freed when it closes. Without memory for them, a connection is refused. Up to 16 connections can wait for `Accept()` on a port.

## What is left out

- IPv6, and IP fragments: they are dropped, and packets that are sent have "don't fragment".
- A routing table: there is one gateway.
- Congestion control, and keeping TCP segments that arrive out of order: they are dropped, and the other side sends them again. That is fine in a
  local network.
- TCP options except the segment size, so no window larger than 64 KB.

## Constants

| Constant | Where | Value | Meaning |
|---|---|---|---|
| `TCP_SOCKETS` | `TCP.cpp` | 16384 | The most connections |
| `TCP_RX_SIZE`, `TCP_TX_SIZE` | `TCP.cpp` | 16384 | The buffers of a connection, in bytes |
| `TCP_MAX_PENDING` | `TCP.cpp` | 16 | Connections that wait for `Accept()` |
| `TCP_MSS` | `TCP.cpp` | 1460 | The most data in one packet |
| `TCP_FIRST_RTO`, `TCP_MAX_RTO`, `TCP_MAX_RETRIES` | `TCP.cpp` | 1000, 8000, 8 | Milliseconds before something is sent again, at first and at most, and how often |
| `TCP_TIME_WAIT` | `TCP.cpp` | 2000 | Milliseconds that a closed connection is remembered. Much shorter than the standard |
| `TCP_ORPHAN_LIMIT` | `TCP.cpp` | 30000 | Milliseconds until a closed connection that the other side does not finish is reset |
| `UDP_SOCKETS`, `UDP_BUFFER_SIZE` | `UDP.cpp` | 8, 8192 | UDP ports of all processes, and the buffer of each |
| `ARP_ENTRIES`, `ARP_LIFETIME` | `Network.cpp` | 16, 600000 | Addresses that are remembered, and for how many milliseconds |
| `NET_DNS_SERVERS` | `SysCall.H` | 3 | The most DNS servers |
| `DHCP_RETRY` | `Network.cpp` | 3000 | Milliseconds between questions for an address |
| `NET_WAIT_INTERRUPT`, `NET_WAIT_POLLING` | `Network.cpp` | 100, 5 | Milliseconds that the network thread waits, with and without interrupts |

A UDP port of 0 picks a free one from 40000 to 49151.
