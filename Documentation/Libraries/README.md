# Libraries

Directories of `Source/Common` that an application can use, next to the [API](../API/README.md) that it always has. An application names them in its
`Build.bat`, so that it only gets what it needs:

```bat
CALL "%~dp0..\..\Common\BuildApplication.bat" "%~dp0" MYAPP Forms Imaging Data
```

| Library | What it does | Name in `Build.bat` | Include |
|---|---|---|---|
| [Forms](../Forms/README.md) | Windows and controls | `Forms Imaging` | `Forms/Forms.h` |
| [Imaging](Imaging.md) | Reads PNG and BMP pictures, icons | `Imaging` | `Imaging/Imaging.h` |
| [ImageWriter](Imaging.md#saving) | Saves pictures | `Imaging ImageWriter Zip Zlib` | `ImageWriter/ImageWriter.h` |
| [Data](Data.md) | Reads JSON, YAML and XML | `Data` | `Data/Data.h` |
| [Zip](Zip.md) | Reads and makes zip files | `Zip Zlib` | `Zip/ZipReader.h`, `Zip/ZipWriter.h` |
| [Game](Game.md) | Frames, held keys, sprites, math, several CPUs | `Forms Imaging Game` | `Game/Game.h` |
| [Cards](Cards.md) | Card games for one player | `Forms Imaging Game Cards` | `Cards/Cards.h` |
| [Game3D](Game3D.md) | 3D objects with textures and light | `Forms Imaging Game Game3D` | `Game3D/Game3D.h` |
| [Packets](Packets.md) | Messages over TCP, and servers | `Packets SHA1` | `Packets/Packets.h` |
| [Associations](Associations.md) | Which application opens a file | `Forms Imaging Data Associations` | `Associations/OpenWith.h` |
| [Web](Web.md) | Applications that make a page of the web server | `Web` | `Web/WebRequest.h` |
| [UI](UI.md) | The whole screen, without forms | `UI` | `UI/Canvas.h`, `UI/Dialogs.h` |
| [SHA1](Hashes.md) | SHA1 hashes | `SHA1` | `SHA1/SHA1.h` |
| [Crypto](Crypto.md) | Keys, signatures, encryption, SHA-256 and SHA-512 | `TweetNaCl Crypto` | `TweetNaCl/NaCl.h`, `Crypto/ChaCha20.h`, `Crypto/Sha256.h` |
| [ServiceLog](#the-log-of-a-service) | The log of an application in the background | `ServiceLog` | `ServiceLog/ServiceLog.h` |
| [Base64](Crypto.md#base64) | Bytes as text | Nothing | `Base64.h` |
| [CRC-32](Hashes.md#crc-32) | Checksums | Nothing | `Crc32.h` |

An application can name seven at most. Paths for `#include` start with `../../../Common/`.

## The log of a service

`ServiceLog` is for running processes in the background, like `webserv` and `sshserv`:

```cpp
ServiceLog Log("MyServer", true);		//AppData\MyServer\Log.txt. With false, only the console.
Log.Write("Started", true);				//Adds the time. With false, not on the console.
Log.Flush(false);						//Call this often: it writes to the file about once a second.
Log.Flush(true);						//At the end: everything, now.
```

Several threads can use it. At 1 MB (`LOG_MAX_FILE`) the file becomes `LogOld.txt`, and a new one starts.

## A library of your own

Make a directory in `Source/Common` with its `.h` and `.cpp` files, and name it in the `Build.bat` of the applications. Nothing else has to be changed:
`BuildApplication.bat` compiles every source in it. Two files of one library can not have the same name with another extension.
