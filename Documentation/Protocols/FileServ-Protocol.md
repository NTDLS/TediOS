# FileServ protocol

`fileserv` lets another system manage the files of TediOS over the network. FileTransfer, in `Tools/FileTransfer`,
is the application for Windows that uses it.

```
fileserv                   On port 2424, without a password.
fileserv <port> [password] Like "fileserv 2424 secret".
```

It displays its address and port, prints what clients change, and runs until Ctrl+C. Up to 8 clients at once, each on a
thread of its own; a client that sends nothing for 15 minutes is closed. The source is `Source/Apps/FileServ`, with the
message numbers in `Protocol.h`; FileTransfer has the same numbers in `Protocol/Protocol.cs`.

## Messages

FILESERV uses the [Packets library](../Libraries/Packets.md): its packets are a 12-byte header and data. Every request gets one answer
with the same id: `MSG_OK` (0x8000) with what was asked, or `MSG_ERROR` (0x8001) with a `uint` code and a string that
says it in words. Paths are complete, like `C:\Folder\File.txt`; a backslash at the end is ignored.

| Type | Message | Request | Answer |
|---|---|---|---|
| 1 | `MSG_HELLO` | uint version, string client name | uint version, string server name, bool password, 20 bytes challenge |
| 2 | `MSG_LOGIN` | 20 bytes: SHA1(challenge + password) | nothing |
| 3 | `MSG_DISKS` | nothing | uint count, each: byte letter, byte type, bool read-only, 8 bytes capacity, 8 bytes free |
| 4 | `MSG_LIST` | string directory | uint count, each an entry |
| 5 | `MSG_INFO` | string path | an entry |
| 6 | `MSG_CREATE_DIRECTORY` | string path | nothing |
| 7 | `MSG_DELETE` | string path | nothing. A directory with everything in it. |
| 8 | `MSG_MOVE` | string from, string to | nothing. Renames, moves, also to another disk (a copy, then a delete). |
| 9 | `MSG_COPY` | string from, string to | nothing. A directory with everything in it. "to" must not exist. |
| 10 | `MSG_OPEN_READ` | string path | uint handle, 8 bytes size |
| 11 | `MSG_READ` | uint handle, uint most bytes (at most 65,536) | block of bytes, empty at the end |
| 12 | `MSG_OPEN_WRITE` | string path, bool replace | uint handle |
| 13 | `MSG_WRITE` | uint handle, block of bytes (at most 65,536) | nothing |
| 14 | `MSG_CLOSE` | uint handle, bool keep | nothing |
| 15 | `MSG_HASH` | string path | 20 bytes, the SHA1 of the file |
| 16 | `MSG_SYSTEM` | nothing | uint SYSCALL_VERSION, string address, uint CPUs, 8 bytes memory, 8 bytes memory used, uint milliseconds since the start, uint clients |

A disk type is 1 for a hard disk, 2 for a CD and 3 for the boot disk. An entry is: string name, uint attributes (1 used,
2 directory, 4 read-only), 8 bytes size (0 for directories), then the times it was created and modified, 8 bytes each: `ushort`
year, then a byte each for month, day, hour, minute and second, and a 0.

## Starting

The client sends `MSG_HELLO` first; anything else ends the connection. If the answer says there is a password, the client
sends `MSG_LOGIN`, and nothing but `MSG_HELLO` and `MSG_LOGIN` works until it was right. A wrong one ends the connection.
A server that has as many clients as it takes sends `PACKET_BUSY` (0xFF00) instead of an answer, and closes.

## Transfers

A download opens the file, reads it a piece at a time until an empty block, and closes it. An upload opens the file,
writes the pieces, and closes it with keep set. Each client can have 4 files open at once.

An upload is written to `~FILESERV<client>-<handle>.TMP` in the same directory, and only takes the name it should have when
it is closed with keep: a transfer that fails or is cancelled leaves the old file as it was. Closing without keep, or
a connection that ends, deletes it. There is no message for the time of a file, so an uploaded one has the time it arrived.

## Errors

The codes up to 20 are those of the file system (`SFSERROR_*` in `Source/Common/SysCall.H`): 2 not found, 3 path not found,
4 invalid name, 5 exists, 6 is a directory, 7 not a directory, 8 not empty, 9 in use, 10 read-only, 11 disk full, 19 into
itself, and so on. FILESERV adds:

| Code | |
|---|---|
| 100 | Log in first |
| 101 | The password is wrong |
| 102 | A bad request: missing values, or a path that is not complete |
| 103 | The message is not known |
| 104 | No file is open with that handle |
| 105 | Too many files are open |
| 106 | Not enough memory |

## Constants

In `Source/Apps/FileServ/Source/Protocol.h`:

| Constant | Value | Meaning |
|---|---|---|
| `FILESERV_PORT` | 2424 | The port, if none is given |
| `FILESERV_MAX_CLIENTS` | 8 | Clients at the same time |
| `FILESERV_MAX_FILES` | 4 | Files that each client can have open |
| `FILESERV_MAX_READ` | 65536 | The most bytes in one read or write |
| `FILESERV_IDLE_TIME` | 900000 | Milliseconds that a client can be silent: 15 minutes |
| `FILESERV_PATH_SIZE`, `FILESERV_PASSWORD_SIZE` | 512, 64 | The longest path and password, with the 0 |
| `FILESERV_VERSION` | 2 | The version in `MSG_HELLO`. Version 1 had 4 bytes for sizes. The server answers another version with `FSERROR_BAD_REQUEST` |

## FileTransfer and tft

`Tools/FileTransfer` is in the .NET 10 solution `Tools/TOSTools.slnx`. `BuildTools.bat` builds it into `Tools\Bin`.

- `Protocol` is a library with `TediConnection`: `ConnectAsync()`, then a method for each message, and `DownloadAsync()`
  and `UploadAsync()` with progress and cancelling. One request at a time.
- `App` is the application, laid out like Explorer: disks and directories on the left, the directory on the right, transfers below.
  Download, upload (files, directories, by dragging them from Explorer, or by pasting files copied in Explorer), new directory,
  rename in place (F2), delete, cut, copy and paste on TediOS (copies on the server), dragging inside it to move (Ctrl
  to copy), opening a file with its Windows application, and the system information. Transfers use a second connection,
  so browsing goes on meanwhile. `FileTransfer [address[:port] [directory]]` connects at the start. It remembers the
  addresses, never the password. Dragging files out of it into Explorer is not possible yet: use Download.
- `Cli` is `tft.exe`, for scripts and builds: `tft [options] <command> [arguments]`, one command per run, or
  `tft script <file>` for many on one connection. The commands are `disks`, `ls`, `info`, `get`, `put`, `mkdir`, `rm`,
  `mv`, `cp`, `hash`, `sysinfo` and `script`; `tft help` explains them. The system comes from `--server host[:port]`
  or `TEDIOS_SERVER`, the password from `--password` or `TEDIOS_PASSWORD`.
  - `-r` takes directories with everything in them.
  - Something that is there already is an error, unless `-y` replaces it or `-n` skips it.
  - `--verify` compares the SHA1 on both sides after each file.
  - `*` and `?` work in the last part of a path, on TediOS and on Windows.
  - A target that is a directory, or ends with `\`, gets what is copied into it, and missing directories are created.
  - A download goes to `name.tft-part` first, so a broken one never replaces a file.
  - Exit codes: 0 done, 1 wrong usage, 2 failed, 3 could not connect, 130 Ctrl+C. Example:
    `tft -s 192.168.1.50 -p secret put -r -y FileSystem\Apps\*.BXE C:\APPS`.
- `Test` tries every message against a TediOS that runs `fileserv`:
  `dotnet run --project Test -- <address> [port] [password] [--keep]`. It works in `C:\TFTEST`, which it deletes at the
  end unless `--keep` is given, and its exit code is the number of checks that failed.
