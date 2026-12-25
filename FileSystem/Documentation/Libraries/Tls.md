# TLS

Encrypted connections, like for HTTPS: TLS 1.3, and 1.2 for servers that have no 1.3. `TLS.BXL` is [Mbed TLS](https://github.com/Mbed-TLS/mbedtls)
4.1.2, unchanged, with `TlsConnection` and what it needs from TediOS around it.

The [browser](../Guide/Applications.md#browser) and `fetch https://example.com/` use it, and [`rdpserv`](../Guide/Applications.md#rdpserv) as a server.

## In an application

Name `Tls` in the `Build.bat` of the application. It uses [CRuntime](CRuntime.md) by itself.

```bat
CALL "%~dp0..\..\Common\BuildApplication.bat" "%~dp0" MYAPP Tls
```

```cpp
#include "../../../Common/Application/API.h"
#include "../../../Common/Tls/TlsConnection.h"
#include "../../../Common/sprintf.H"

extern "C" int ApplicationMain(void)
{
	uint uIp;
	TlsConnection Connection;
	if(!Network::Resolve("example.com", &uIp))
	{
		return 1;
	}
	if(!Connection.Connect("example.com", uIp, 443, 15000))
	{
		printf("\n%s", Connection.ErrorText());
		return 1;
	}
	Connection.SendText("GET / HTTP/1.0\r\nHost: example.com\r\n\r\n");

	char sLine[512];
	if(Connection.ReceiveLine(sLine, sizeof(sLine), 10000))		//"HTTP/1.1 200 OK"
	{
		printf("\n%s", sLine);
	}
	return 0;
}
```

It is a [TcpConnection](../API/Network.md#tcpconnection), with the same functions. A `TcpConnection *` can point to either one, so the code after
`Connect()` can be the same for both.

| Member | What it does |
|---|---|
| `Connect(sHost, uIp, uPort, uTimeout)` | Connects, agrees on the keys and checks the certificate, all within `uTimeout` |
| `Accept(&Certificate, uTimeout)` | For [a server](#a-server), on a connection that is open already |
| `Receive(pOut, uMaxBytes, uTimeout)` | 0 only when the server said that this was all. When the connection just ends it is `NET_ERROR` |
| `WasCutOff()` | That is what happened: what came is right, but there may have been more. Some servers always do this, so compare with the length that HTTP gives |
| `ErrorText()` | Why the last function failed, a sentence |
| `Version()`, `Cipher()` | Like `TLSv1.3` and `TLS1-3-AES-256-GCM-SHA384` |

- Only one thread at a time can use an object, also to send while another one receives. Different threads can each have their own.
- After an error the connection can not be used any more: `Connect()` again.

## A server

It needs a certificate with its key, for all connections together. `TlsCertificate` makes one that is signed by itself: enough for encryption, but a client
has to be told that it is the right one.

```cpp
#include "../../../Common/Tls/TlsCertificate.h"

TlsCertificate Certificate;
if(!Certificate.Load(sCertificateFile, sKeyFile) && !(Certificate.Make("TediOS") && Certificate.Save(sCertificateFile, sKeyFile)))
{
	printf("\n%s", Certificate.ErrorText());
	return 1;
}

TlsConnection Connection;
if(Listener.Accept(&Connection, WAIT_FOREVER) && Connection.Accept(&Certificate, 15000))
{
	Connection.SendText("Hello\r\n");
}
```

| Member of `TlsCertificate` | What it does |
|---|---|
| `Load(sCertificateFile, sKeyFile)` | Two files as text (PEM), also ones that others have signed |
| `Make(sName)` | A new one, with a new key (ECDSA P-256) |
| `Save(sCertificateFile, sKeyFile)` | Writes both |
| `GetThumbprint(sOut)` | What Windows displays for it, 40 digits. `sOut` has `TLS_THUMBPRINT_SIZE` characters |
| `ErrorText()` | Why the last function failed, a sentence |

It has to exist as long as its connections. Before `Connection.Accept()`, `TcpConnection::Send()` and `TcpConnection::Receive()` of the same object can be used
for what a protocol says without encryption. The server does not ask who the client is.

## Who the server is

Encryption is only worth something if the other side is who it says it is. `Connect()` fails if the certificate of the server

- is for another name,
- has expired, or is not valid yet,
- is not signed by one of the roots in `System\TrustedRoots.pem`, directly or through others that may sign,
- is signed with SHA-1, or has an RSA key of less than 2048 bits.

There is no way around it, not even for a test. Certificates that were withdrawn before their time (revoked) are not noticed.

**The clock and the time zone must be right.** The dates are in UTC, which TediOS calculates with `timeZone` and `summerTime` in
[Preferences.yaml](../API/Preferences.md). With a wrong zone, a certificate that was made a few hours ago can seem to be from the future.
`ntptime` sets the clock.

## The trusted roots

`System\TrustedRoots.pem` is the list of Mozilla, as text, from [curl](https://curl.se/docs/caextract.html). It changes a few times a year: replace
the file in `FileSystem\System` with a new `cacert.pem` now and then.

To trust a server of your own, add the certificate of its root (`-----BEGIN CERTIFICATE-----` to `-----END CERTIFICATE-----`) to the file. An
application reads it with its first connection. Everybody who has the key of a root in this file can pretend to be any server.

## The files

| In `Source/Common/Tls` | What it is |
|---|---|
| `TlsConnection` | The class |
| `TlsCertificate` | The certificate of a server |
| `TlsPlatform` | What Mbed TLS calls: the mutexes, the time, and the [random numbers](../API/System.md#random-numbers) of the kernel |
| `TlsConfig.h`, `CryptoConfig.h` | What is in it: only ciphers that also seal the data (AES-GCM and ChaCha20-Poly1305), and only keys that are new for each connection |
| `Library.txt` | Where the sources are, see [Libraries](README.md#sources-in-several-directories) |
| `README.txt` | The version, and how to update it |
| `Original` | Mbed TLS, as it came |
