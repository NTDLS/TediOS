# Text and numbers

There is no standard library. These files in `Source/Common` have what applications need of one. Every application gets them, only the headers have
to be included.

| Header | What it has |
|---|---|
| [`sprintf.H`](#printf-and-snprintf) | `printf()`, `snprintf()` |
| [`STDLib.H`](#stdlibh) | The names that every C programmer knows |
| [`String.H`](#stringh) | Searching, cutting and changing text |
| [`Float.H`](#floath) | `double` |
| [`Math.H`](#mathh) | Bits |
| [`VAList.H`](#valisth) | Functions with `...` |
| [`setjmp.h`](#setjmph) | `setjmp()`, `longjmp()` |
| [`Types.h`](#typesh) | `uint` and the others |

Text is bytes that end with a 0. On the screen it is code page 437.

## printf() and snprintf()

```cpp
#include "../../../Common/Application/API.h"
#include "../../../Common/sprintf.H"

extern "C" int ApplicationMain(void)
{
	char sText[64];
	snprintf(sText, sizeof(sText), "%s: %d of %u, %.1f%%", "Copied", 3, 4u, 75.0);
	printf("\n%s\n%08X %5u|", sText, 0xBEEF, 42);		//0000BEEF    42|
	return 0;
}
```

| Function | What it does |
|---|---|
| `printf(sFormat, ...)` | To the screen of the application, and the log |
| `vsnprintf(sOut, uMaxSize, sFormat, args)` | `snprintf()` for a function that has a `...` itself |
| `snprintf(sOut, uMaxSize, sFormat, ...)` | To a buffer, never more than `uMaxSize` with the 0. Returns the length of the whole text: it was cut off if that is `uMaxSize` or more |
| `FormatText(Writer, pContext, sFormat, args)` | Calls `Writer(sText, pContext)`, a `TEXTWRITER`, with pieces of the text. For a `printf()` of your own |

| Format | For |
|---|---|
| `%s` | Text. `NULL` becomes `(null)` |
| `%c` | One character |
| `%d`, `%l` | `int` |
| `%u` | `uint` |
| `%x`, `%X` | Hexadecimal |
| `%p` | A pointer: 8 hexadecimal digits, or 16 if it does not fit. Cast a `uintptr_t` to `void *` |
| `%f`, `%.2f` | `double`, with this many decimals. 8 if not given, 15 at most |
| `%%` | A `%` |
| `%8u`, `%08u` | A minimum width for a number, with spaces or zeros in front |
| `%20s`, `%-20s`, `%-8u` | A minimum width for text too. With the `-` the spaces come after it |
| `%.20s` | At most so many characters of the text |
| `%*u`, `%-*.*s` | Each `*` takes the number from the arguments, before the value, as `int` |
| `%llu`, `%lld`, `%llx` | 64 bits, like `ui64`. One `l` is the same |

**Others do not exist**, like `%i`, `%o`, `%e` and `%+d`. There is no `sprintf()`, `sscanf()` or `strtok()`.

## STDLib.H

| Function | What it does |
|---|---|
| `strlen(sText)` | The length. 0 for `NULL` |
| `strcpy(sTo, sFrom)`, `strncpy(sTo, sFrom, uMax)` | Copies. `snprintf(sTo, sizeof(sTo), "%s", sFrom)` is safer |
| `strcat(sTo, sFrom)`, `strncat(sTo, sFrom, uMax)` | Adds at the end |
| `strcmp(s1, s2)`, `strncmp(s1, s2, uMax)` | Compares. 0 if they are the same |
| `strcmpi(s1, s2)`, `strnicmp(s1, s2, uMax)` | The same, and capitals do not matter |
| `memcpy(pTo, pFrom, uBytes)`, `memmove(...)`, `memset(pTo, iByte, uBytes)`, `memsetw(pTo, uValue, iCount)` | Memory. `memmove()` when they overlap, `memsetw()` sets `ushort` values |
| `memcmp(p1, p2, iBytes)` | Compares memory |
| `atoi(sText)`, `HexToDec(sText)` | A number from text, and from hexadecimal text |
| `itoa(iValue, sOut)`, `utoa(uValue, sOut)` | Text from a number. Returns its length |
| `isdigit(c)`, `isalpha(c)`, `isxdigit(c)` | What a character is. `isalnum()` only knows letters |
| `CHECK_FLAG(uFlags, uBit)` | This bit is set |

## String.H

Positions start at 0, and -1 is "not found". Functions that change text do it in place, and the ones with a size take the length if it is
left out.

| Function | What it does |
|---|---|
| `IndexOf(sText[, iLength], c)`, `LastIndexOf(...)`, `CharIndex(...)` | Where a character is |
| `InStr(sFind, sText[, iLength, iStart])`, `InStrI(...)` | Where a text is. `InStrI()` ignores capitals |
| `CountOccurrences(sFind, sText[, iLength])` | How often a text is in it |
| `UCase(sText[, iLength])`, `LCase(...)` | Capitals, or none |
| `ToUpper(c)`, `ToLower(c)`, `IsUpper(c)`, `IsLower(c)` | The same for a character |
| `Trim(sText[, iLength])`, `LTrim(...)`, `RTrim(...)` | Removes spaces at both ends, the start or the end. Returns the new length |
| `CleanWhiteSpaces(sText[, iLength])` | Makes one space of several. Returns the new length |
| `Left(sOut, iMaxSize, sText, iLength, iCount)`, `Right(...)` | The first or last characters. Returns the length, -1 if `sOut` is too small. Gives `""` if `iCount` is larger than the text |
| `Mid(sText, iLength, iStart, iCount, sOut, iMaxSize)` | A part. An `iCount` of 0 or less is all the rest. Returns the length, -1 if `sOut` is too small |
| `PadLeft(sText, c, iWidth)`, `PadRight(...)` | Adds a character until it is this long. There must be room for it |
| `ReverseString(sText, iLength)` | Turns it around |
| `IsNumeric(sText)`, `IsNumeric(c)` | Only digits |
| `IsWhiteSpace(c)` | A space, tab or line break, and also the 0 at the end |
| `GetFirstCharPos(sText[, iLength])`, `GetLastCharPos(...)` | The first and last character that is no white space |
| `SkipWhiteSpaces(sText, iLength, &iPosition)` | Moves the position to the next one |
| `GetToken(sText, iLength, sOut, iMaxSize[, sStops, iStopCount])` | The first word. `sOut` needs one more than `iMaxSize`. Returns its length |
| `GetNextToken(sText, iLength, sOut, iMaxSize, &iPosition[, sStops, iStopCount])` | The word at the position, which moves past it |
| `FormatNumeric(sOut, iMaxSize, iValue)`, `FormatNumeric(sOut, iMaxSize, dValue, iDecimals)` | `1,234,567`. `NULL` if it does not fit |
| `FormatIString(sOut, iMaxSize, sNumber)`, `FormatDString(...)` | The same for a number that is text already |
| `FriendlySize(sOut, iMaxSize, uBytes, iDecimals)` | `1.50 KB` |
| `FileSizeText(sOut, iMaxSize, uBytes)` | The size of a file for a list: `1,031 B` below 10 KB, then `188.2 KB` or `66.2 MB` |

`KILOBYTE`, `MEGABYTE`, `GIGABYTE`, `TERABYTE` and `PETABYTE` are numbers of bytes. The last two are 64 bits.

To take the arguments of the application apart, [NextArgument()](Applications.md#arguments) is easier than `GetNextToken()`.

## Float.H

| Function | What it does |
|---|---|
| `floor(d)`, `ceil(d)` | Rounds down, or up |
| `fabs(d)` | Without its sign |
| `modf(d, &dWhole)` | The part after the point, and the whole part |
| `ftoa(d, iDecimals, sOut)` | Text, with at most `FTOA_MAX_DECIMALS` (15) decimals. Returns its length |

There is no `sin()`, `sqrt()` or `pow()`. `Source/Apps/Clock` has a small table instead of a sine.

The limits are those of C: `FLT_MAX`, `FLT_MIN`, `FLT_EPSILON`, `FLT_DIG`, `FLT_MANT_DIG`, `FLT_MAX_EXP`, `FLT_MIN_EXP`, `FLT_RADIX`,
`FLT_ROUNDS`, and `DBL_MAX`, `DBL_MIN`, `DBL_EPSILON`, `DBL_DIG`, `DBL_MANT_DIG`, `DBL_MAX_EXP`, `DBL_MIN_EXP`. A number as text never needs
more than `_CVTBUFSIZE` (349) characters.

## Math.H

| Name | What it does |
|---|---|
| `SetBit(uValue, uBit)`, `ClearBit(uValue, uBit)`, `IsBitSet(uValue, uBit)` | One bit, from 0. The first two change the variable |
| `labs(iValue)` | Without its sign |
| `BCD2BIN(uBcd)` | A number of the clock of the PC |

`MAKEWORD`, `MAKELONG`, `LOWORD`, `HIWORD`, `LOBYTE` and `HIBYTE` use types that TediOS does not define, so they do not compile. `LinAddress`
and `FarAddress` are for real mode. Nothing uses them.

## VAList.H

`va_list`, `va_start(args, Last)`, `va_arg(args, Type)` and `va_end(args)`, like everywhere else. Small types arrive as an `int` or `double`: `(char)va_arg(args, int)`.

```cpp
static void Put(const char *sText, void *pContext)
{
	((File *)pContext)->Write(sText, strlen(sText));
}

static void WriteFormat(File *pFile, const char *sFormat, ...)
{
	va_list args;
	va_start(args, sFormat);
	FormatText(Put, pFile, sFormat, args);
	va_end(args);
}
```

## setjmp.h

`setjmp(Buffer)` and `longjmp(Buffer, iValue)` with a `jmp_buf`, to jump out of many functions at once. Destructors do not run.

## Types.h

| Type | Is |
|---|---|
| `uint`, `dword`, `uint32` | 32 bits, without a sign |
| `size_t` | The size of something in memory, what `sizeof()` gives |
| `uintptr_t` | A number that can hold an address, see [Programming](../Guide/Programming.md#64-bit) |
| `ushort`, `usint`, `word`, `sshort`, `sint` | 16 bits. The first three without a sign |
| `byte`, `uchar`, `schar` | 8 bits. The first two without a sign |
| `ui64`, `si64` | 64 bits. They can not be [divided](../Guide/Programming.md#the-compiler) |
| `true`, `false`, `NULL` | 1, 0 and an empty pointer. `NULL` is not for numbers |

`S_OK`, `E_FAIL`, `E_INVALIDARG`, `E_NOMEM`, `E_NOSYS` and `E_BUSY` (0 to 5) are results that parts of the kernel use. `LITTLE_ENDIAN` says
how numbers are in memory.
