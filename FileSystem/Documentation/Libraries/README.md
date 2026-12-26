# Libraries

Directories of `Source/Common` that an application can use, next to the [API](../API/README.md) that it always has. An application names them in its
`Build.bat`:

```bat
CALL "%~dp0..\..\Common\BuildApplication.bat" "%~dp0" MyApp Forms Imaging Text
```

| Library | What it does | Name in `Build.bat` | Include |
|---|---|---|---|
| [Forms](../Forms/README.md) | Forms and controls | `Forms Imaging` | `Forms/Forms.h` |
| [Scintilla](../Controls/ScintillaEditor.md) | An editor for source code | `Forms Imaging Scintilla` | `Scintilla/ScintillaEditor.h` |
| [Imaging](Imaging.md) | Reads PNG and BMP pictures, icons | `Imaging` | `Imaging/Imaging.h` |
| [Sound](Sound.md) | Plays WAV files | `Sound` | `Sound/SoundEffect.h`, `Sound/WaveFile.h` |
| [Fonts](Fonts.md) | TrueType fonts | `Forms Imaging Fonts` | `Fonts/Font.h` |
| [ImageWriter](Imaging.md#saving) | Saves pictures | `Imaging ImageWriter Zip Zlib` | `ImageWriter/ImageWriter.h` |
| [Text](Text.md) | Reads JSON, YAML and XML, converts UTF-8 and entities | `Text` | `Text/Text.h` |
| [Zip](Zip.md) | Reads and makes zip files | `Zip Zlib` | `Zip/ZipReader.h`, `Zip/ZipWriter.h` |
| [SQLite](SQLite.md) | Databases in a file, with SQL | `SQLite` | `SQLite/sqlite3.h` |
| [CRuntime](CRuntime.md) | The C functions that code from others needs | Used by itself | `<string.h>` and the others, in `.c` files |
| [Newlib](Newlib.md) | The whole C library, for applications from others with a `main()` | `Newlib` | `<stdio.h>` and the others |
| [Binutils](Binutils.md) | What `as`, `ld`, `ar`, `strip` and `objcopy` share | `Binutils Newlib` | `bfd.h` |
| [LibStdCxx](GCC.md#the-c-library-in-the-build-on-the-pc) | The C++ library, for applications from others with a `main()` | `LibStdCxx Newlib` | `<string>` and the others |
| [Gcc, Gmp](GCC.md) | What the parts of the compiler share | `LibStdCxx Gcc Gmp Newlib` | None |
| [TccRuntime](TinyCC.md) | What code of the C compiler `tcc` calls | Used by `tcc` | None |
| [Game](Game.md) | Frames, held keys, sprites, math, several CPUs | `Forms Imaging Game` | `Game/Game.h` |
| [Cards](Cards.md) | Card games for one player | `Forms Imaging Game Cards` | `Cards/Cards.h` |
| [Game3D](Game3D.md) | 3D objects with textures and light | `Forms Imaging Game Game3D` | `Game3D/Game3D.h` |
| [Packets](Packets.md) | Messages over TCP, and servers | `Packets SHA1` | `Packets/Packets.h` |
| [Associations](Associations.md) | Which application opens a file | `Forms Imaging Text Associations` | `Associations/OpenWith.h` |
| [FileTools](FileTools.md) | The menu for files, dragging them, shortcuts, the properties of a disk | `Forms Imaging Text Associations FileTools` | `FileTools/FileCommands.h`, `FileTools/Shortcut.h` |
| [StartupFile](StartupFile.md) | What runs when TediOS starts | `Text StartupFile` | `StartupFile/StartupFile.h` |
| [Web](Web.md) | Applications that make a page of the web server | `Web` | `Web/WebRequest.h` |
| [UI](UI.md) | The whole screen, without forms | `UI` | `UI/Canvas.h`, `UI/Dialogs.h` |
| [SHA1](Hashes.md) | SHA1 hashes | `SHA1` | `SHA1/SHA1.h` |
| [Crypto](Crypto.md) | Keys, signatures, encryption, SHA-256 and SHA-512 | `TweetNaCl Crypto` | `TweetNaCl/NaCl.h`, `Crypto/ChaCha20.h`, `Crypto/Sha256.h` |
| [Ssh](Ssh.md) | Commands and files on another system | `Ssh Text TweetNaCl Crypto` | `Ssh/SshLogin.h`, `Ssh/SftpClient.h` |
| [Tls](Tls.md) | Encrypted connections, like for HTTPS | `Tls` | `Tls/TlsConnection.h` |
| [ServiceLog](#the-log-of-a-service) | The log of an application in the background | `ServiceLog` | `ServiceLog/ServiceLog.h` |
| [ServiceLogin](#the-password-of-a-service) | The password that the clients of a server need | `ServiceLogin Text TweetNaCl` | `ServiceLogin/ServicePassword.h` |
| [Base64](Crypto.md#base64) | Bytes as text | Nothing | `Base64.h` |
| [CRC-32](Hashes.md#crc-32) | Checksums | Nothing | `Crc32.h` |

An application can name seven at most. Paths for `#include` start with `../../../Common/`.

Each is a file in `System\Libraries`, like `FORMS.BXL`, which all processes share: see [how libraries work](../Kernel/Libraries.md). A library can
use another one, that is found by itself. Still name all of them, as in the table: the build only links with those that are named.

## The log of a service

`ServiceLog` is for running processes in the background, like `webserv` and `sshserv`:

```cpp
ServiceLog Log("MyServer", true);		//AppData\MyServer\Log.txt. With false, only the console.
Log.Write("Started", true);				//Adds the time. With false, not on the console.
Log.Flush(false);						//Call this often: it writes to the file about once a second.
Log.Flush(true);						//At the end: everything, now.
```

Several threads can use it. At 1 MB (`LOG_MAX_FILE`) the file becomes `LogOld.txt`, and a new one starts.

## The password of a service

`ServiceLogin` is for a server with one password for everybody, like `sshserv` and `rdpserv`:

```cpp
ServicePassword Password("MyServer");	//AppData\MyServer\Password.yaml, as a hash.
Password.Change("");					//Asks for a new one in the console. Or the text of it, for a startup file.
Password.IsSet();						//Do not start without one.
Password.Check(uIp, sPassword);			//Of a client at this address. Slower after each wrong one, up to 10 seconds.
```

Several threads can use `Check()`. It takes a while on purpose, so call it in the thread of the connection.

## A library of your own

Make a directory in `Source/Common` with its `.h` and `.cpp` files, and name it in the `Build.bat` of the applications. Nothing else has to be changed:
the build compiles every source in it, and makes `System\Libraries\NAME.BXL` of it. Two files of one library can not have the same name with another
extension.

- A global object must not have a constructor or destructor: nothing calls them, and the build stops with an error. Use a pointer, made when it is
  first needed. Only applications with [Newlib](Newlib.md) can have them, and a library with the line `constructors` below.
- Each process has its own copy of the global variables of a library.
- An application with another version of its headers can not use it. After a change in a `.cpp` file only, the new `.BXL` works with the
  applications that are there.

## Sources in several directories

Only the files in the directory itself are compiled. Code from others often has directories of its own, like [Mbed TLS](Tls.md). `Library.txt` in the
directory of the library says where the rest is:

```
# Paths are from the directory of the library.
sources Original\library
include Original\include
define MBEDTLS_CONFIG_FILE="TlsConfig.h"
```

| Line | What it does |
|---|---|
| `sources <directory> [options]` | Compiles the sources in it too, but not those in its directories. The options are for the compiler |
| `source <file> [options]` | Compiles that file. When its directory is there too, only the options are for this file |
| `exclude <file>` | Does not compile that one, because another file includes it |
| `include <directory>` | Where `#include` looks, in this order |
| `define <name>=<value>` | A macro |
| `option <option>` | An option for the compiler, after those of the libraries that it uses |
| `cpp-option <option>` | The same, but only for C++ |
| `constructors` | The library calls the constructors of its global objects itself, like `Start.cpp` of `Scintilla` does. Without this line, they are an error |
| `copy <directory or file> <directory of TediOS>` | Copies all its files to TediOS, like headers for `tcc`. A file that an earlier line copied stays |
| `copy-headers <directory> <directory of TediOS>` | Only the headers, and not those of the directories in it. `SDK` has these lines for [the SDK](../Guide/SDK.md) |

Except for `copy`, they are only for the files of this library, `.cpp` files too. An application can have the same lines in `Application.txt`, next to its `Build.bat`, like
[`as` and `ld`](Binutils.md) or [`tcc`](TinyCC.md). There, `output <directory of TediOS>` puts it somewhere else than in `Apps`.

A library can also change how its applications are built, like [Newlib](Newlib.md) and [Binutils](Binutils.md):

| Line | What it does |
|---|---|
| `separate` | Only what names it uses it. All other libraries are also found by themselves, when another one needs them |
| `user-include <directory>` | Where `#include <...>` looks, in the library and in the applications |
| `user-option <option>` | An option for the compiler, for the applications |
| `user-cpp-option <option>` | The same, but only for C++ |
| `user-sources <directory>` | Linked into each application |
| `uses <library>` | In another library: it needs this separate one |
| `archive [file in TediOS]` | There is no `.BXL`: what uses it gets its own copy of the parts that it needs. The file is for `ld` in TediOS |
