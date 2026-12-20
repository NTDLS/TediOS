# API reference

What a program can ask of TediOS, with or without forms. One header has all of it, and [Forms.h](../Forms/README.md) includes it:

```cpp
#include "../../../Common/Program/API.h"
```

Every program gets this library. Nothing has to be named in its `Build.bat`.

| Page | What is in it |
|---|---|
| [Console](Console.md) | `Console`, `printf()`: text on the screen |
| [Keyboard](Keyboard.md) | `Keyboard`, all `KEY_*`, Ctrl+C |
| [Mouse](Mouse.md) | `Mouse`, `WaitForInput()` |
| [Files](Files.md) | `File`, `FileSystem` |
| [Disks](Disks.md) | `ATADisks`, formatting |
| [Programs](Programs.md) | Arguments, starting programs, `PipedProgram`, variables, paths |
| [Threads](Threads.md) | `CreateThread()`, `Mutex`, `MutexGuard`, `Event`, atomic functions |
| [Settings](Settings.md) | `AppSettings`: settings and best times on the disk |
| [Preferences](Preferences.md) | `Preferences`: what all programs share, like how the time is shown |
| [Memory and system](System.md) | `malloc()`, `new`, `Exit()`, `Reboot()` |
| [Time](Time.md) | The clock, `Sleep()` |
| [Network](Network.md) | `Network`, `TcpConnection`, `TcpListener`, `UdpSocket` |
| [Serial ports](SerialPort.md) | `SerialPort` |
| [Graphics](Graphics.md) | `Graphics`: the whole screen |
| [Desktop and windows](Desktop.md) | `Desktop`, `Window`, `HostedConsole` |
| [Text and numbers](Text.md) | What a standard library would have |
| [System calls](SystemCalls.md) | The contract with the kernel, with every structure |

## How it is made

- **What a program has one of is a namespace**, like `Console`, `Keyboard`, `FileSystem` and `Network`: `Console::Clear()`.
- **What it opens is a class**, like `File` and `TcpConnection`. The object closes it when it is destroyed, and the kernel closes
  everything when the program ends. These objects can not be copied, and can not be global, see
  [Programming](../Guide/Programming.md#no-global-objects).
- **Functions for the program itself** have no namespace: `Sleep()`, `GetArguments()`, `StartProgram()`.

## In a program with forms

Files, programs, threads, time and the network work the same. These do not, because the forms do it:

| Do not use | Use |
|---|---|
| `Keyboard::GetKey()`, `Mouse`, `WaitForInput()` | Events of controls |
| `Graphics` | [Painter](../Forms/Painter.md) |
| `Console` | Controls. `printf()` still writes to the log |
| `Desktop`, `Window` | [Form](../Forms/Form.md) |
| A long `Sleep()` or timeout in a handler | A [Timer](../Controls/Timer.md), or a thread |
