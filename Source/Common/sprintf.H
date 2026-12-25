# ifndef _SPRINTF_H
# define _SPRINTF_H

/*///////////////////////////////////////////////////////////////////////////////////////////////////////////////////*/

#include "Types.H"
#include "VAList.H"

/*///////////////////////////////////////////////////////////////////////////////////////////////////////////////////*/

/* Called with pieces of the text, each with a terminating null. pContext is the value that was passed to FormatText(). */
typedef void (*TEXTWRITER)(const char *sText, void *pContext);

int FormatText(TEXTWRITER Writer, void *pContext, const char *sFormat, va_list args);

#ifdef HAS_C_LIBRARY
	#include <stdio.h>
#else
int vsnprintf(char *sOut, uint uMaxSize, const char *fmt, va_list args);
int snprintf(char *sOut, uint uMaxSize, const char *fmt, ...) __attribute__((format(printf, 3, 4)));
void printf(const char *fmt, ...) __attribute__((format(printf, 1, 2))); /* To the screen. Not here: the kernel and the application API each define it. */
#endif

/*///////////////////////////////////////////////////////////////////////////////////////////////////////////////////*/

# endif

