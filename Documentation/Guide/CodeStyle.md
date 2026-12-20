# Code style

How the source is written. New code that looks the same is easier to read.

## Names

| Prefix | For | Like |
|---|---|---|
| `i` | `int` | `iCount` |
| `u` | `uint`, `ushort`, `byte` | `uBytes` |
| `b` | `bool` | `bOpen` |
| `s` | Text | `sPath` |
| `c` | One character | `cLetter` |
| `p` | A pointer | `pForm` |
| `r` | A `Rect` | `rClient` |
| `f`, `d` | `float`, `double` | `dValue` |
| `g` | A global variable | `gForms` |

| What | Like |
|---|---|
| Classes | `TextEditor`. Without a prefix: not `CTextEditor` |
| Functions and methods | `SetText()`, and `Text()` without `Get` for what is only looked up |
| Objects as members | `OkButton`, `Status` |
| Handlers | `OnOk()` |
| Constants | `MAX_PATH_SIZE` |
| Structures | `SYSFILEINFO` |
| Applications | The name of the directory, `Notepad`, and in capitals as a file, `NOTEPAD.BXE` |

Members are used with `this->`.

## Layout

- Indent with tabs in C++. Four spaces in C#.
- Braces are on a line of their own, also around a single line. After `else` on the same line: `else{`.
- No space after `if`, `for` and `while`.
- Lines up to about 120 characters.
- Files end their lines with CR LF.

## Files

One class for each `.h` and `.cpp`, with the name of the class. A source starts like this:

```cpp
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MYFORM_CPP_
#define _MYFORM_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What is in this file, in a few lines.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
```

and ends with `#endif`.

## Comments

In plain English, only where the code does not say it by itself: why something is done, what a value means, what `false` means. The header
of a class says how to use it, with an example. `//Like this.`, without a space.

## Design

- What more than one application needs goes to `Source\Common`, in a directory of its own, and is named in the `Build.bat` of the applications.
  Controls go to `Source\Common\Forms`.
- What an application has one of is a namespace, like `Console`. What it opens is a class that closes it when it is destroyed, like `File`.
- There are no global objects, see [Programming](Programming.md#no-global-objects).
- The kernel never gives an application a pointer to its own data, and checks every pointer that it gets.
- Breaking something that exists is fine when the result is better: there are no old applications to keep working. Then change everything
  that uses it.

## Tools in C#

.NET 10, with a class `Program` and a `Main()` method: no top-level statements. The windows of FileTransfer are made in the WinForms
designer, not in code.

## Documentation

A change of something that this documentation describes changes the page as well. The directory of a page says what it is about, see the
[table of contents](README.md).
