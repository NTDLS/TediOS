# ifndef _SPRINTF_H
# define _SPRINTF_H

/*///////////////////////////////////////////////////////////////////////////////////////////////////////////////////*/

#include "Types.H"
#include "VAList.H"

/*///////////////////////////////////////////////////////////////////////////////////////////////////////////////////*/

/* Called with pieces of the text, each with a terminating null. pContext is the value that was passed to FormatText(). */
typedef void (*TEXTWRITER)(const char *sText, void *pContext);

int FormatText(TEXTWRITER Writer, void *pContext, const char *sFormat, va_list args);
int snprintf(char *sOut, uint uMaxSize, const char *fmt, ...);
void printf(const char *fmt, ...); /* To the screen. Not here: the kernel and the program API each define it. */

/*///////////////////////////////////////////////////////////////////////////////////////////////////////////////////*/

# endif

