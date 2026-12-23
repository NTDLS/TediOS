# Network

TCP/IP over the first network card. The address comes from DHCP while TediOS starts, or from
[`System\Network.yaml`](../Guide/Network.md). `ipconfig` displays it.

| Class | Header | For |
|---|---|---|
| [Network](#network) | `API/Network.h` | Addresses, names, ping |
| [TcpConnection](#tcpconnection) | `API/TcpConnection.h` | A connection |
| [TcpListener](#tcplistener) | `API/TcpListener.h` | Waiting for connections |
| [UdpSocket](#udpsocket) | `API/UdpSocket.h` | Datagrams |

An IP address is a `uint` whose bytes in memory are its four numbers. Ports are normal numbers, and timeouts are in milliseconds. Every wait
also stops after Ctrl+C. To send whole messages, and to serve several clients, see [Packets](../Libraries/Packets.md).

## Example: a page over HTTP

```cpp
#include "../../../Common/Application/API.h"
#include "../../../Common/sprintf.H"

extern "C" int ApplicationMain(void)
{
	uint uIp;
	TcpConnection Connection;
	if(!Network::Resolve("example.com", &uIp) || !Connection.Connect(uIp, 80, 5000))
	{
		printf("\nThe server can not be reached.");
		return 1;
	}
	if(!Connection.SendText("GET / HTTP/1.0\r\nHost: example.com\r\n\r\n"))
	{
		return 1;
	}

	char sLine[512];
	if(Connection.ReceiveLine(sLine, sizeof(sLine), 10000))		//"HTTP/1.0 200 OK"
	{
		printf("\n%s\n", sLine);
	}
	uint uBytes;
	while((uBytes = Connection.Receive(sLine, sizeof(sLine) - 1, 10000)) != 0 && uBytes != NET_TIMEOUT && uBytes != NET_ERROR)
	{
		sLine[uBytes] = 0;
		printf("%s", sLine);
	}
	return 0;
}
```

## Example: a server

```cpp
#include "../../../Common/Application/API.h"
#include "../../../Common/sprintf.H"

extern "C" int ApplicationMain(void)
{
	TcpListener Listener;
	if(!Listener.Listen(8080))
	{
		printf("\nThe port is in use, or there is no network.");
		return 1;
	}
	while(!Keyboard::KillCommand())
	{
		TcpConnection Client;
		SYSNETPEER Peer;
		if(Listener.Accept(&Client, WAIT_FOREVER) && Client.GetPeer(&Peer))
		{
			char sIp[IP_TEXT_SIZE];
			Network::FormatIp(Peer.uRemoteIp, sIp);
			printf("\n%s", sIp);
			Client.SendText("Hello from TediOS\r\n");
		}
	}									//Client closes here, each time.
	return 0;
}
```

## Network

| Member | What it does |
|---|---|
| `GetInfo(&Info)` | The card and the addresses, a `SYSNETINFO`. `false` if there is no card |
| `Configure(&Info)` | A fixed address, from `uIp`, `uMask`, `uGateway` and `uDns`, until TediOS starts again |
| `WaitForAddress(&Info)` | Waits until the PC has an address, for a server that starts with TediOS. `false` without a network card, or after Ctrl+C |
| `UseDhcp()` | Asks DHCP for an address, for at most 10 seconds |
| `Resolve(sName, &uIp)` | The address of a name like `example.com`. Also takes `10.0.0.1` |
| `Ping(uIp, uTimeout, uSequence)` | Milliseconds, or `NET_TIMEOUT` or `NET_ERROR` |
| `FormatIp(uIp, sOut)` | Makes `10.0.0.1` of it. `sOut` needs `IP_TEXT_SIZE` (16) characters |
| `ParseIp(sText, &uIp)` | The other way around |

| Member of `SYSNETINFO` | Meaning |
|---|---|
| `sCard`, `uMac` | The name of the card, and its 6 bytes |
| `bDhcp`, `bConfigured` | The address came from DHCP, and there is one |
| `uIp`, `uMask`, `uGateway` | The addresses |
| `uDns[NET_DNS_SERVERS]` | The DNS servers, 0 for those that are not there |
| `bOwnDns` | The DNS servers were set, and do not come from DHCP |
| `uFramesIn`, `uFramesOut` | How much went through it |

## TcpConnection

| Member | What it does |
|---|---|
| `Connect(uIp, uPort, uTimeout)` | Connects, after closing the one that was open |
| `Close()`, `IsOpen()` | Sends what is left and closes it |
| `Send(pIn, uBytes)` | Returns `uBytes`, or `NET_ERROR`. Can wait for the other side |
| `SendText(sText)` | The same for text |
| `Receive(pOut, uMaxBytes, uTimeout)` | What has come until now: the number of bytes, 0 when the other side closed it, `NET_TIMEOUT` or `NET_ERROR` |
| `ReceiveExact(pOut, uBytes, uTimeout)` | Waits for all of it |
| `ReceiveLine(sOut, uMaxSize, uTimeout)` | Waits for a line, and leaves out the `\r\n`. `false` if it is too long |
| `GetPeer(&Peer)` | A `SYSNETPEER`: `uLocalIp`, `uLocalPort`, `uRemoteIp`, `uRemotePort` |

TCP is a stream: one `Send()` can arrive in pieces, and two can arrive as one. Use `ReceiveExact()` and `ReceiveLine()`, or Packets.
`IsOpen()` only says that this side has not closed it.

## TcpListener

| Member | What it does |
|---|---|
| `Listen(uPort)` | Takes the port. `false` if it is in use |
| `Accept(&Connection, uTimeout)` | Waits for the next connection. `false` if none came |
| `Close()`, `IsOpen()` | Stops listening. Connections stay |

Up to 16 connections wait until `Accept()`.

## UdpSocket

| Member | What it does |
|---|---|
| `Open(uPort)` | Takes the port. 0 picks a free one |
| `Send(uIp, uPort, pIn, uBytes)` | Returns `uBytes`, `NET_TIMEOUT` if the receiver was not found, or `NET_ERROR`. At most `NET_UDP_MAX_DATA` (1472) bytes |
| `Receive(pOut, uMaxBytes, uTimeout, &From)` | The bytes of one datagram, cut off at `uMaxBytes`, or `NET_TIMEOUT` or `NET_ERROR`. `&From` can be `NULL` |
| `GetPeer(&Peer)` | The local port, and who sent the last datagram |
| `Close()`, `IsOpen()` | Gives the port back |

There are 8 UDP ports in all applications together. A datagram can get lost, also when it was sent: ask again after a timeout.

## Constants

| Constant | Value | Meaning |
|---|---|---|
| `NET_ERROR` | 0xFFFFFFFF | It failed, or Ctrl+C was pressed |
| `NET_TIMEOUT` | 0xFFFFFFFE | The time was up |
| `NET_UDP_MAX_DATA` | 1472 | The most data of a datagram |
| `NET_DNS_SERVERS` | 3 | The most DNS servers |
| `IP_TEXT_SIZE` | 16 | Room for an address as text |

For HTTPS and other encrypted connections, use [TlsConnection](../Libraries/Tls.md). There is no IPv6.
