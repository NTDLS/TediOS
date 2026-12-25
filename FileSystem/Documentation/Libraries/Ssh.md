# SSH

What [`ssh`](../Guide/Applications.md#ssh), [`scp`](../Guide/Applications.md#scp) and [`sshserv`](../Guide/Applications.md#sshserv) share: name
`Ssh Text TweetNaCl Crypto` in the `Build.bat`. With it, an application can run commands on another system and copy files from and to it.

| Header | What is in it |
|---|---|
| `Ssh/SshLogin.h` | Connects, checks the key of the server and logs in, with the questions to the user |
| `Ssh/SshClient.h` | The connection: a terminal, a command, or a subsystem like SFTP |
| `Ssh/SftpClient.h` | The files of the server |
| `Ssh/SshKeys.h` | Ed25519 keys in the forms of OpenSSH, and their files |
| `Ssh/TerminalKeys.h` | Keys as the sequences that terminals send, and back |
| `Ssh/SshTransport.h`, `Ssh/SshPacket.h` | Encryption, the key exchange and the messages, for the client and the server |
| `Ssh/SftpProtocol.h` | The numbers of SFTP, and its times |

## Files of a server

```cpp
#include "../../../Common/Application/API.h"
#include "../../../Common/Ssh/SftpClient.h"
#include "../../../Common/Ssh/SshLogin.h"
#include "../../../Common/sprintf.H"

static bool OnEntry(void *, const char *sName, const SFTPINFO *pInfo)
{
	printf("%s%s\n", sName, IsSftpDirectory(pInfo) ? "/" : "");
	return true;
}

extern "C" int ApplicationMain(void)
{
	SSHTARGET Target;
	Target.uPort = SSH_DEFAULT_PORT;
	SshClient *pClient = new SshClient(); //Both are large for a stack.
	SftpClient *pFiles = new SftpClient();
	if(!pClient || !pFiles || !SshLogin::ParseTarget("user@10.0.0.5", &Target) || !SshLogin::Open(pClient, &Target))
	{
		return 1; //Open() has displayed why.
	}
	if(!pFiles->Start(pClient) || !pFiles->ListDirectory(".", OnEntry, NULL))
	{
		printf("%s.\n", pFiles->Error());
		return 1;
	}
	pClient->Disconnect();
	return 0;
}
```

| Function of `SftpClient` | What it does |
|---|---|
| `GetInfo(sPath, pOut)` | The size, the kind and the time |
| `ListDirectory(sPath, pOnEntry, pUserData)` | Calls a function for each name |
| `Download(sFrom, pTo, pProgress, pUserData)` | Copies to an open `File` |
| `Upload(pFrom, sTo, pProgress, pUserData)` | Copies from an open `File` |
| `MakeDirectory(sPath)`, `SetTime(sPath, uModified)`, `GetRealPath(sPath, sOut)` | |

The names that a server gives are not to be trusted: one can be `..\System\Startup.yaml`. Check them before they become a path here, as `scp` does.

## A command

After `SshLogin::Open()`, give `OpenChannel()` an `SshReceiver` that gets the text, call `Run()`, and then `Process()` until it returns `SSH_CLOSED`:

```cpp
class Printer : public SshReceiver {
public:
	virtual void OnData(const byte *pData, uint uBytes, bool) { printf("%.*s", (int)uBytes, (const char *)pData); }
};

Printer Text;
if(Client.OpenChannel(&Text, 65536) && Client.Run("uname -a"))
{
	while(Client.Process(10000) != SSH_CLOSED);
	printf("Exit code: %d\n", Client.ExitCode());
}
```

`AskTerminal()` before `Run()` gives the command a terminal. `Send()` is its input, also from another thread, and `SendEnd()` ends that.

An application that asks its own questions, like one with forms, does what `SshLogin` does with `SshClient` itself: `Connect()`, compare `ServerKey()`
with the one from before, `StartLogin()`, and `TryKey()`, `TryQuestions()` or `TryPassword()`. Never leave out comparing the key: without it, somebody
between the two systems can read everything, also the password.

## What it can do

| | |
|---|---|
| Key exchange | `curve25519-sha256`, with new keys during the connection when either side wants them |
| Keys | `ssh-ed25519` |
| Encryption | `chacha20-poly1305@openssh.com` |
| Login | `publickey`, `password`, `keyboard-interactive` |
| Files | SFTP version 3, the one of OpenSSH |

Every OpenSSH since 6.5, from 2014, has these. There is no compression, no agent and no forwarding of ports, and a client has one channel.
