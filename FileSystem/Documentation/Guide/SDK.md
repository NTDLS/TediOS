# The SDK: applications made in TediOS

[Visual Dev](VisualDev.md) uses the SDK with projects and a window. This page is about what is in it, and how to use it from the command line.

An application with windows can be written and compiled in TediOS, without the source of TediOS. Everything for it is in `C:\Development`:

| Directory | What it is |
|---|---|
| `\Development\Includes` | The headers of the C library, [Newlib](../Libraries/Newlib.md), and in `c++` those of the C++ library |
| `\Development\Includes\TediOS` | The headers of TediOS: the [API](../API/README.md), [Forms](../Forms/README.md) and the other [libraries](../Libraries/README.md) |
| `\Development\Includes\Newlib` | Headers that add to those of the C library for TediOS. The compilers look here first |
| `\Development\Libraries` | [What is linked into an application](../Libraries/Binutils.md#the-files-for-linking) |
| `\Development\Compilers` | The parts of [`gcc`](../Libraries/GCC.md) and [`tcc`](../Libraries/TinyCC.md) that they start and read themselves |
| `\Development\Examples` | Applications to start with |
| `\Development\SDK.rsp` | The options for `g++`, with all libraries of TediOS |

**Do not put your own files in it.** [`install`](Installing.md#on-a-hard-disk) writes all files of it again, also the ones that you
changed, like the examples. The build makes this directory, it is not in git.

The commands themselves, like `g++`, are in `\Apps`. The libraries that applications share when they run are in `\System\Libraries`: an application needs those, also
on a disk without `Development`.

## The first application

Copy the example, compile it, and start it on the [desktop](Desktop.md):

```bat
md \Projects\Hello
copy \Development\Examples\Hello\*.* \Projects\Hello
cd \Projects\Hello
Build.bat
Hello
```

This is all that `Build.bat` does:

```bat
g++ Hello.cpp @\Development\SDK.rsp -o Hello.bxe
```

`SDK.rsp` comes after the source, because the linker only takes a library that something before it uses. The application then has only the libraries that it needs.

## The headers

```cpp
#include <stdio.h>
#include <string>

#include <TediOS/API.h>
#include <TediOS/Forms/Forms.h>
```

| Header | What it has |
|---|---|
| `<TediOS/API.h>` | The whole [API](../API/README.md), and the functions for [text](../API/Text.md) |
| `<TediOS/Forms/Forms.h>` | [Forms](../Forms/README.md) and controls, with the API |
| `<TediOS/Imaging/Imaging.h>`, `<TediOS/SQLite/SQLite.h>`, ... | The other [libraries](../Libraries/README.md). The directories are those of `Source\Common` |

## Different from an application of `Source\Apps`

The pages of this documentation are for both. These are the differences:

| | `Source\Apps` | With the SDK |
|---|---|---|
| It starts in | `extern "C" int ApplicationMain(void)` | `int main()`, also with arguments |
| Headers | `"../../../Common/Forms/Forms.h"` | `<TediOS/Forms/Forms.h>` |
| `printf()`, `malloc()`, `strlen()` | Those of TediOS | Those of the C library. `new` and `delete` use the same heap |
| Global objects with a constructor | Not possible | Work |
| C++ | C++98, without the C++ library | C++17 if there is no `-std`, with the C++ library |
| Exceptions | None | In your own code. One must not leave a function that a library calls, like the handler of an event |
| `dynamic_cast` and `typeid` | None | None: `SDK.rsp` has `-fno-rtti`, because the libraries do not have what they need. Without it, a class made from `Form` is a link error |

`tcc` only compiles C, so it can not use these headers.

An application only starts with the version of a library that it was linked with. After TediOS was updated, compile it again.

## In the source

`Source\Common\SDK`: `Library.txt` lists the headers that the build copies, `Include` has `API.h`, and `Options` has `SDK.rsp`. A new library belongs in both
lists. A header that is deleted in the source also goes in `\Development\Includes`.

`HAS_C_LIBRARY`, in `Source\Common\Types.h`, is what lets the headers work together with a C library: what both have only comes from the C library then.
