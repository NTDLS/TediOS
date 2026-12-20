# Zip files

`zip` makes zip files and `unzip` extracts them. Explore can do both too. They are the same as everywhere else: Windows opens those of TediOS, and TediOS
those of Windows.

```
zip [-y] <zip file> <file or directory> [more files and directories]
unzip [-l] [-t] [-y] <zip file> [directory]
```

- `zip backup C:\Docs "My notes.txt"` makes `backup.zip` in the current directory, with the directory `Docs` and everything in it, and the
  file. Put a name with spaces between quotes. `zip C:\all.zip C:\` takes the whole disk, without `all.zip` itself.
- `unzip backup.zip C:\Restore` extracts it there, and creates the directories. Without a directory it uses the current one.
- `unzip -l` only lists the files, and `unzip -t` only tests if all of them can be read.
- Both ask before they replace a file, `-y` does not ask. `zip` replaces the whole zip file, it can not add to one.
- Ctrl+C stops them.

A file only gets its name when all of it is there and correct. After an error, a full disk or Ctrl+C, the file that had that name
before is still there.

Files and directories keep the date that they were last changed, to 2 seconds, as zip files store it.

## In Explore

The File menu and the menu of the right button have both:

- *Extract here* extracts the selected zip files into the directory that they are in. If some of the files exist already it asks once:
  Yes replaces them, No skips them.
- *Add to zip* makes a zip file of what is selected, in the same directory. It asks for the name.

The status bar displays the progress, and Ctrl+C stops. They are gray on a disk that is read-only, like a CD.

## Not supported

- Passwords.
- Zip64: zip files of 4 GB or more, or with 65,535 files or more.
- Compression methods other than deflate, like LZMA. Files that are not compressed are fine.
- Names that a disk of TediOS can not have: parts of 96 characters or more, a `:`, or control characters. `unzip` also refuses names
  with `..`, which could lead out of the directory. It extracts the other files, and says which ones failed.
- Letters like é in names are kept as they are stored, TediOS does not translate them.

## In an application

`Source/Common/Zip` has `ZipReader` and `ZipWriter`. Name `Zip Zlib` in the `Build.bat` of the application:

```bat
CALL "%~dp0..\..\Common\BuildApplication.bat" "%~dp0" BACKUP Zip Zlib
```

```cpp
#include "../../../Common/Application/API.h"
#include "../../../Common/Zip/ZipReader.h"
#include "../../../Common/Zip/ZipWriter.h"
#include "../../../Common/sprintf.H"

static bool Progress(void *pUser, const char *sName, uint uDone, uint uTotal)
{
	if(uDone == 0)
	{
		printf("\n%s", sName);
	}
	return !Keyboard::KillCommand();		//False stops.
}

extern "C" int ApplicationMain(void)
{
	ZipWriter Writer;
	if(Writer.Create("C:\\Backup.zip") != ZIP_OK || Writer.Add("C:\\Docs", Progress) != ZIP_OK || Writer.Finish() != ZIP_OK)
	{
		printf("\n%s", Writer.ErrorText());
		return 1;
	}

	ZipReader Reader;
	if(Reader.Open("C:\\Backup.zip") != ZIP_OK)
	{
		printf("\n%s", Reader.ErrorText());
		return 1;
	}
	for(uint uIndex = 0; uIndex < Reader.Count(); uIndex++)
	{
		if(Reader.Extract(uIndex, "C:\\Restore", Progress) != ZIP_OK)
		{
			printf(": %s", Reader.ErrorText());
		}
	}
	return 0;
}
```

Files go through in pieces, so they can be larger than the memory. `ZipWriter` needs about 400 KB of the heap, `ZipReader` about 150 KB, and
both a little more for each file. All paths must be complete.

### ZipWriter

| Member | What it does |
|---|---|
| `Create(sPath)` | Starts a zip file. Until `Finish()`, it is a temporary file next to it |
| `Add(sPath, Progress = NULL, pUser = NULL)` | Adds a file, or a directory with everything in it: `C:\Docs` becomes the directory `Docs`. After an error, nothing more can be added |
| `Finish()` | Completes it, and replaces a file that has its name. Without it, nothing is left |
| `Count()`, `Size()` | The files in it, and its size until now |
| `ErrorText()` | Why the last call failed |

### ZipReader

| Member | What it does |
|---|---|
| `Open(sPath)`, `Close()` | Reads the list of files |
| `Count()` | Files and directories. Not every directory has to be in it |
| `GetEntry(uIndex, &Entry)` | What one is, a `ZIPENTRY` |
| `GetTarget(&Entry, sDirectory, sOut)` | The path that `Extract()` uses, to ask before replacing a file. `false` if the name is not valid |
| `Extract(uIndex, sDirectory, Progress = NULL, pUser = NULL)` | Extracts it, with the directories in its name, and replaces a file that is there. With `NULL` as the directory, it only tests it |
| `ErrorText()` | Why the last call failed |

| Member of `ZIPENTRY` | Meaning |
|---|---|
| `sName` | Like `Docs\Notes.txt`, up to `ZIP_MAX_NAME` (512) with the 0 |
| `bDirectory` | It is a directory |
| `bValidName`, `bPassword`, `bSupported` | Whether it can be extracted |
| `uSize`, `uPackedSize`, `uCrc` | Its size, what it takes in the zip file, and its checksum |
| `Modified` | When it was changed. `uMonth` is 0 if that is not known |

### ZIPPROGRESS

`bool Progress(void *pUser, const char *sName, uint uDone, uint uTotal)` is called at the start of each file with `uDone` 0, and after each
piece. Return `false` to stop.

### Errors

Most functions return one of these. `ZipErrorText(uError)` is a message for one, and `ErrorText()` of the object also has the reason of the disk.

| Error | Value | Meaning |
|---|---|---|
| `ZIP_OK` | 0 | It worked |
| `ZIP_FILE_ERROR` | 1 | A file or directory could not be read or written |
| `ZIP_NOT_ZIP` | 2 | It is not a zip file, or its end is missing |
| `ZIP_DAMAGED` | 3 | The contents are not valid, or do not match their checksum |
| `ZIP_NOT_SUPPORTED` | 4 | See [above](#not-supported) |
| `ZIP_PASSWORD` | 5 | It has a password |
| `ZIP_BAD_NAME` | 6 | A disk can not have this name, or it leads out of the directory |
| `ZIP_DUPLICATE` | 7 | The zip file would get two files with the same name |
| `ZIP_TOO_LARGE` | 8 | It would be 4 GB or more, or have too many files |
| `ZIP_NO_MEMORY` | 9 | |
| `ZIP_CANCELLED` | 10 | The progress function returned `false` |

### Inside the library

`ZipFormat.h` has the structures of the format and `ZlibSetup.h` the settings of zlib. Both are only for the sources of the library.

| Constant | Value | Meaning |
|---|---|---|
| `ZIP_IN_SIZE`, `ZIP_OUT_SIZE` | 32768, 65536 | The pieces in which files are read and written |
| `ZIP_MAX_ENTRIES` | 0xFFFE | The most files. 0xFFFF and 0xFFFFFFFF (`ZIP_IS_ZIP64`) mean Zip64, which is not supported |
| `ZIP_MAX_COMMENT` | 0xFFFF | Bytes that can come after the end record, so it is looked for there |
| `ZIP_LOCAL_SIGNATURE`, `ZIP_ENTRY_SIGNATURE`, `ZIP_END_SIGNATURE` | `PK..` | The start of each structure |
| `ZIP_LOCAL_SIZES` | 14 | Where the checksum and the sizes are in the structure before a file |
| `ZIP_VERSION` | 20 | Version 2.0 is needed to extract it, for directories and deflate |
| `ZIP_FLAG_ENCRYPTED` | 0x0001 | The file has a password |
| `ZIP_METHOD_STORED`, `ZIP_METHOD_DEFLATED` | 0, 8 | Not packed, or packed |
| `ZIP_ATTRIBUTE_DIRECTORY` | 0x10 | A directory, like in DOS |
| `DIRECTORY_STEP` | 16384 | Bytes that the list of files grows by |
| `MAX_DEPTH` | 256 | Directories in each other |

## zlib

`Source/Common/Zlib` has the files of zlib 1.4 that are needed to compress and decompress, unchanged, with its license. `README.txt`
there says where they come from and how to update them. They are the only C files: `Tools\ApplicationBuilder` compiles those with the C
compiler and the options in `C_FLAGS` of `Source\Common\Toolchain.bat`.
