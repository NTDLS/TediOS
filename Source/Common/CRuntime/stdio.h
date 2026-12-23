/*
    Text to a buffer, for C code from others. Of streams there are only the names, for code that mentions them. See Bridge.cpp.
*/
#ifndef _CRUNTIME_STDIO_H_
#define _CRUNTIME_STDIO_H_

#include <stddef.h>
#include <stdarg.h>

#ifdef __cplusplus //A header from others in the C++ code of TediOS, which has functions of its own with these names.
#include "../sprintf.H"
#else

#define EOF	(-1)
typedef struct _tag_C_File FILE;

//With what FormatText() in Common/sprintf.cpp supports: no "%.*s", "%zu" or "%hd".
int snprintf(char *sOut, size_t uMaxSize, const char *sFormat, ...) __attribute__((format(printf, 3, 4)));
int vsnprintf(char *sOut, size_t uMaxSize, const char *sFormat, va_list Arguments);

#endif

#endif
