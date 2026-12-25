# Imaging: pictures and icons

`Source/Common/Imaging` reads PNG and BMP files into an `Image`, has the icons of TediOS, and unpacks deflate data.
`Source/Common/ImageWriter` saves an `Image`. The Forms library uses Imaging, so an application with forms always names it:

```bat
CALL "%~dp0..\..\Common\BuildApplication.bat" "%~dp0" MyApp Forms Imaging
```

| To display a picture | Use |
|---|---|
| In a form | [Picture](../Controls/Picture.md) |
| A large one, with scroll bars and zoom | [ImageBox](../Controls/ImageBox.md) |
| In a control of your own | [Painter::DrawImage()](../Forms/Painter.md#pictures) |
| On a button, or an item of a menu | `SetImage()` of [Button](../Controls/Button.md) and [MenuItem](../Controls/Menu.md) |

## Image

`Width()` x `Height()` pixels of `0xAARRGGBB`, a row at a time from the top. Alpha 255 is opaque and 0 is transparent. The colors are not
multiplied by the alpha, like in a PNG file.

```cpp
#include "../../../Common/Application/API.h"
#include "../../../Common/Imaging/Imaging.h"
#include "../../../Common/ImageWriter/ImageWriter.h"
#include "../../../Common/sprintf.H"

//Makes a picture gray, and saves it under another name.
extern "C" int ApplicationMain(void)
{
	Image Photo;
	if(!Photo.Load("C:\\Pictures\\Photo.png"))
	{
		printf("\n%s", Photo.ErrorText());
		return 1;
	}
	uint *pPixels = Photo.Pixels();
	for(int iPixel = 0; iPixel < Photo.Width() * Photo.Height(); iPixel++)
	{
		const uint uColor = pPixels[iPixel];
		const uint uGray = (((uColor >> 16) & 0xFF) * 3 + ((uColor >> 8) & 0xFF) * 6 + (uColor & 0xFF)) / 10;
		pPixels[iPixel] = ARGB(ARGB_ALPHA(uColor), uGray, uGray, uGray);
	}

	const char *sError;
	if(!ImageWriter::Save(&Photo, "C:\\Pictures\\Gray.png", &sError))
	{
		printf("\n%s", sError);
		return 1;
	}
	return 0;
}
```

| Member | What it does |
|---|---|
| `Load(sPath)` | Reads a PNG or BMP file. `false` if it failed, and the image is empty |
| `LoadMemory(pData, uSize)` | The same from the bytes of a file, like one built into an application |
| `Create(iWidth, iHeight, uColor = 0)` | Makes one to draw on. 0 is transparent |
| `Clear()`, `IsEmpty()` | Frees the pixels |
| `Width()`, `Height()` | Its size |
| `Pixels()` | All pixels, `NULL` when it is empty |
| `GetPixel(iX, iY)`, `SetPixel(iX, iY, uColor)` | One pixel. 0, or nothing, outside of it |
| `Error()`, `ErrorText()` | Why the last `Load()`, `LoadMemory()` or `Create()` failed |
| `Image::ErrorText(uError)` | A message for an error |

An `Image` owns its pixels and frees them when it is destroyed. It can not be copied: pass a pointer. After changing the pixels of an image that
a control displays, call `Invalidate()` of the control.

| Name | What it is |
|---|---|
| `ARGB(uAlpha, uRed, uGreen, uBlue)` | Makes a color |
| `ARGB_ALPHA(uColor)` | Its alpha |
| `ARGB_OPAQUE(uRgb)` | A color `0x00RRGGBB` as an opaque pixel. One of the theme is `ARGB_OPAQUE(Theme::Color(COLOR_SELECT))` |
| `IMAGE_MAX_SIZE` | 16384, the most pixels on a side |
| `IMAGE_MAX_PIXELS` | 16 M, the most pixels in all. That is 64 MB |
| `IMAGE_MAX_FILE` | 64 MB, the largest file |

## Errors

| Error | Value | Meaning |
|---|---|---|
| `IMAGE_OK` | 0 | It worked |
| `IMAGE_ERROR_FILE` | 1 | The file could not be opened or read |
| `IMAGE_ERROR_FORMAT` | 2 | It is not a PNG or BMP file |
| `IMAGE_ERROR_DAMAGED` | 3 | It is one, but something in it is wrong or missing |
| `IMAGE_ERROR_UNSUPPORTED` | 4 | It uses something that is not read |
| `IMAGE_ERROR_SIZE` | 5 | It has no pixels, or too many |
| `IMAGE_ERROR_MEMORY` | 6 | There is not enough memory |

## Formats

`Load()` looks at the contents of the file, and not at its name.

**PNG**: every standard kind. Gray, gray with alpha, a palette, RGB and RGBA, 1 to 16 bits per sample, interlaced or not, and transparency from
`tRNS`. 16 bits are cut to 8. The checksums are checked. Chunks that only add something, like gamma, color profiles and text, are skipped,
so colors are taken as they are. A 640 x 480 RGBA picture takes about 60 ms.

**BMP**: 1, 4 and 8 bits with a palette, and 16, 24 and 32 bits, also with masks and alpha, from the bottom up or the top down. Not the
compressed ones (RLE).

There is no JPEG or GIF. `IsPNG()`, `DecodePNG()`, `IsBMP()` and `DecodeBMP()` are the readers themselves. `Load()` calls them.

Both were checked against files of every kind with known pixels, also from .NET and Pillow, and against damaged files, and fuzzed with
AddressSanitizer.

## Saving

| Function | What it does |
|---|---|
| `ImageWriter::Save(&Image, sPath, &sError)` | Saves it. The path must be complete. `false` with the reason in `sError` |
| `ImageWriter::CanSave(sPath)` | The name ends in `.png` or `.bmp` |

The extension says which kind it is. PNG files are RGB, or RGBA when something is transparent. BMP files have 24 bits and no alpha: what is
transparent gets mixed with white. The file is written under another name first, so the old one stays when the disk is full.

It is a library of its own because it needs zlib, which only a few applications use: name `Imaging ImageWriter Zip Zlib`, with `Forms` in front if
the application has forms.

`OUTPUT_SIZE` (32768) in `ImageWriter.cpp` is how much is written at once, and `PNG_FILTERS` (5) how many filters it tries for each row.

## Icons

TediOS comes with icons in `System\Icons`, in 16 and 32 pixels: files like `Folder_16.png` and `Folder_32.png`. An application asks for one by name
and size:

```cpp
const Image *pIcon = Icons::Get("Warning", ICONS_LARGE);
if(pIcon)
{
	pPainter->DrawImage(10, 10, pIcon);
}
```

| Member | What it does |
|---|---|
| `Icons::Get(sName, iSize = ICONS_SMALL)` | The icon, `NULL` if there is none. `ICONS_SMALL` is 16 and `ICONS_LARGE` is 32. Those of the taskbar are 24: `Icons::Get("Taskbar\\TaskButton", 24)` |
| `Icons::Directory()` | The directory, `NULL` if there is none |

- Each icon is read once and kept until the process exits. All callers get the same `Image`: do not change or delete it.
- A name that is not there gives `NULL` every time, without reading the disk again. Always look at the result.
- Names are letters, digits and `_`, up to `ICONS_MAX_NAME` (64) with the 0. An icon in a directory of `System\Icons` has the directory and a `\` before it. Capitals do not matter.
- The directory is `System\Icons` next to the directory of the application: `D:\System\Icons` for `D:\Apps\Explore.bxe`. Otherwise it is the first of
  `C:`, the CD and `X:` that has one.
- [Painter::DrawIcon()](../Forms/Painter.md#icons) draws the ones that lists, trees and message boxes use, and has simple ones when the directory
  is not there.

To see which there are, look in `FileSystem\System\Icons` of the source. To add one, put both sizes there, named `Name_16.png` and
`Name_32.png`, in up to 30 characters. The next build puts them on the disks.

## Inflate

`Inflate.h` unpacks deflate data, which PNG uses. The output does not grow: give it as much room as the result can need. Zip files use
[zlib](Zip.md#zlib) instead, which unpacks in pieces.

| Function | What it does |
|---|---|
| `Inflate(pIn, uInSize, pOut, uOutSize, &uWritten)` | Raw deflate data (RFC 1951) |
| `ZlibInflate(...)` | The same in the zlib format (RFC 1950), and checks the checksum |
| `Adler32(uAdler, pData, uSize)` | The checksum of the zlib format. Start with 1 |

| Result | Value | Meaning |
|---|---|---|
| `INFLATE_OK` | 0 | It worked |
| `INFLATE_DAMAGED` | 1 | It is not deflate data, or the checksum is wrong |
| `INFLATE_TOO_SMALL` | 2 | The result needs more room |
| `INFLATE_TRUNCATED` | 3 | The input ends too early |
| `INFLATE_NO_MEMORY` | 4 | |
