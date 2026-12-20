# Serial file transfer

How `comrecv` on TediOS receives a file from `SendFile` on Windows, over a serial port. [Running](../Guide/Running.md#a-new-application-in-a-running-tedios)
says how to use it. The code is in `Source/Apps/ComRecv` and `Tools/SendFile`.

The line is 115,200 bits per second, 8 bits, no parity, 1 stop bit. `comrecv` listens on COM1 and COM2, and uses the first one that receives something.

## Parts

The file is sent in numbered parts. All numbers have their lowest byte first.

| Offset | Size | What |
|---|---|---|
| 0 | 2 | `0xA5 0x5A` |
| 2 | 1 | The type |
| 3 | 4 | The number of the part, from 0 |
| 7 | 2 | The size of the data, at most 1024 |
| 9 | | The data |
| | 4 | CRC-32 of everything after the first 2 bytes |

| Type | Meaning |
|---|---|
| `S` | Start. The data is the size of the file, 4 bytes |
| `D` | A piece of the file |
| `E` | The end |
| `C` | The sender gives up |

## Replies

Two bytes: what happened, and the lowest 7 bits of the number of the part, plus 0x80. The log of the kernel, which is on the same port until `comrecv`
opens it, never has such bytes.

| Reply | Value | Meaning |
|---|---|---|
| `REPLY_OK` | 0x86 | The part is there |
| `REPLY_SAVED` | 0x87 | The whole file is saved |
| `REPLY_REFUSED` | 0x98 | It can not be received, or not be saved |

The sender waits for the reply to each part, and sends the part again when none comes within a second. A part with a wrong checksum gets no reply. A part
that comes twice gets one, and is not used again.

`comrecv` keeps the file in memory and only writes it when all of it has arrived, so a transfer that fails does not damage the old file. It gives up after
10 seconds of silence.

## Constants

In `ComRecv`:

| Constant | Value | Meaning |
|---|---|---|
| `PART_HEADER`, `PART_CHECKSUM` | 9, 4 | Bytes before and after the data |
| `PART_MAX_DATA` | 1024 | The most data in a part |
| `WAIT_TIME` | 300 | Milliseconds. The rest of a part never takes this long |
| `LOST_TIME` | 10000 | Milliseconds until the sender is gone |
