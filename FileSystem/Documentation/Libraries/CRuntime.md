# CRuntime

The functions and headers of the C standard library that code from others needs, like [SQLite](SQLite.md) and [Mbed TLS](Tls.md). `.c` files get its directory as the place for
`#include <...>`, so `#include <string.h>` finds `Source/Common/CRuntime/string.h`. It is `CRUNTIME.BXL`, which a library that needs it uses by
itself.

A whole application from others needs more, like files: that is for [Newlib](Newlib.md).

The C++ code of TediOS does not use it: it has [its own functions](../API/Text.md), some with the same names. `malloc()` and the others of TediOS are
C++ functions, so `Bridge.cpp` gives the C ones their names with `asm()`. When a `.cpp` file includes a header from others that needs `<string.h>`,
`<stdlib.h>` or `<stdio.h>`, those give it the functions of TediOS.

| Header | What is in it | File |
|---|---|---|
| `string.h` | `memcmp`, `memchr`, `strlen`, `strcmp`, `strncmp`, `strcpy`, `strncpy`, `strcat`, `strchr`, `strrchr`, `strstr`, `strspn`, `strcspn`. `memcpy`, `memmove` and `memset` are those of `TEDIOS.BXL` | `Strings.c` |
| `stdlib.h` | `malloc`, `calloc`, `realloc`, `free`, `abort`, `exit` | `Bridge.cpp` |
| | `abs`, `atoi`, `strtol`, `strtoll`, `strtoul`, `strtoull`, `qsort` | `Numbers.c` |
| `ctype.h` | `isspace`, `isdigit`, `isalpha`, `toupper` and the others, only ASCII | `Characters.c` |
| `math.h` | `floor`, `ceil`, `trunc`, `fmod`, `sqrt`, `exp`, `log`, `log2`, `log10`, `pow`, `sin`, `cos`, `tan`, `asin`, `acos`, `atan`, `atan2`, the hyperbolic ones | `Math.c` |
| `time.h` | `time()`: seconds since 1970 in UTC, with the time zone of [Preferences.yaml](../API/Preferences.md) | `Bridge.cpp` |
| `assert.h` | `assert()`: the process crashes with the condition, the file and the line. Nothing with `NDEBUG` | `Bridge.cpp` |
| `stdio.h` | `snprintf`, `vsnprintf`, with what [printf](../API/Text.md) of TediOS supports. There are no streams | `Bridge.cpp` |
| `inttypes.h` | Only the types | |

`stdarg.h`, `stddef.h`, `stdint.h` and `limits.h` are those of GCC.

- The math functions use the x87 instructions of the CPU, which have 64 bits of precision: a result is exact, or one bit off. `fsin` and the others
  take angles below 2^63.
- `qsort()` is a heapsort: never slower than n log n, and it needs no memory.
- A function that is missing is a link error that names it. Add it to the header and to one of the files, and the library has it.
