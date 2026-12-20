/*
    Numbers and sorting from stdlib.h. The memory and the end of the process are in Bridge.cpp.
*/
#include "stdlib.h"
#include "ctype.h"
#include "string.h"

int abs(int i)					{ return (i < 0) ? -i : i; }
long labs(long i)				{ return (i < 0) ? -i : i; }
long long llabs(long long i)	{ return (i < 0) ? -i : i; }

//The value of a digit or letter in any base up to 36, or 99.
static int DigitValue(char c)
{
	if(isdigit(c))
	{
		return c - '0';
	}
	if(isalpha(c))
	{
		return tolower(c) - 'a' + 10;
	}
	return 99;
}

//Reads a whole number like strtoull(). Without overflow checks: too large numbers wrap around. *pNegative is set for a "-".
static unsigned long long ReadNumber(const char *s, char **ppEnd, int iBase, int *pNegative)
{
	const char *sStart = s;
	while(isspace(*s))
	{
		s++;
	}
	*pNegative = (*s == '-');
	if(*s == '-' || *s == '+')
	{
		s++;
	}
	if((iBase == 0 || iBase == 16) && s[0] == '0' && (s[1] == 'x' || s[1] == 'X') && isxdigit(s[2]))
	{
		s += 2;
		iBase = 16;
	}
	else if(iBase == 0)
	{
		iBase = (s[0] == '0') ? 8 : 10;
	}

	unsigned long long uValue = 0;
	const char *sDigits = s;
	while(DigitValue(*s) < iBase)
	{
		uValue = (uValue * iBase) + DigitValue(*s);
		s++;
	}
	if(ppEnd)
	{
		*ppEnd = (char *)((s == sDigits) ? sStart : s);
	}
	return uValue;
}

unsigned long long strtoull(const char *s, char **ppEnd, int iBase)
{
	int bNegative;
	const unsigned long long uValue = ReadNumber(s, ppEnd, iBase, &bNegative);
	return bNegative ? (unsigned long long)-(long long)uValue : uValue;
}

long long strtoll(const char *s, char **ppEnd, int iBase)
{
	int bNegative;
	const unsigned long long uValue = ReadNumber(s, ppEnd, iBase, &bNegative);
	return bNegative ? -(long long)uValue : (long long)uValue;
}

unsigned long strtoul(const char *s, char **ppEnd, int iBase)	{ return (unsigned long)strtoull(s, ppEnd, iBase); }
long strtol(const char *s, char **ppEnd, int iBase)				{ return (long)strtoll(s, ppEnd, iBase); }
long atol(const char *s)										{ return strtol(s, NULL, 10); }
int atoi(const char *s)											{ return (int)strtol(s, NULL, 10); }

//Swaps two items of uSize bytes.
static void Swap(char *a, char *b, size_t uSize)
{
	for(size_t i = 0; i < uSize; i++)
	{
		const char c = a[i];
		a[i] = b[i];
		b[i] = c;
	}
}

//Heapsort: no recursion and no extra memory, and never slower than n log n.
void qsort(void *pItems, size_t uCount, size_t uSize, int (*Compare)(const void *, const void *))
{
	char *p = (char *)pItems;
	for(size_t uStart = uCount / 2; uCount > 1;)
	{
		size_t uRoot;
		if(uStart > 0)
		{
			uRoot = --uStart;
		}
		else{
			uCount--;
			Swap(p, p + (uCount * uSize), uSize);
			uRoot = 0;
		}
		for(size_t uChild; (uChild = (uRoot * 2) + 1) < uCount; uRoot = uChild)
		{
			if(uChild + 1 < uCount && Compare(p + (uChild * uSize), p + ((uChild + 1) * uSize)) < 0)
			{
				uChild++;
			}
			if(Compare(p + (uRoot * uSize), p + (uChild * uSize)) >= 0)
			{
				break;
			}
			Swap(p + (uRoot * uSize), p + (uChild * uSize), uSize);
		}
	}
}
