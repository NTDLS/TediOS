/*
    The functions of string.h, except memcpy(), memmove() and memset(), which are in TEDIOS.BXL.
*/
#include "string.h"

int memcmp(const void *p1, const void *p2, size_t uBytes)
{
	const unsigned char *a = (const unsigned char *)p1;
	const unsigned char *b = (const unsigned char *)p2;
	for(size_t i = 0; i < uBytes; i++)
	{
		if(a[i] != b[i])
		{
			return (a[i] < b[i]) ? -1 : 1;
		}
	}
	return 0;
}

void *memchr(const void *p, int iByte, size_t uBytes)
{
	const unsigned char *a = (const unsigned char *)p;
	for(size_t i = 0; i < uBytes; i++)
	{
		if(a[i] == (unsigned char)iByte)
		{
			return (void *)(a + i);
		}
	}
	return NULL;
}

size_t strlen(const char *s)
{
	size_t uLength = 0;
	while(s[uLength])
	{
		uLength++;
	}
	return uLength;
}

size_t strnlen(const char *s, size_t uMax)
{
	size_t uLength = 0;
	while(uLength < uMax && s[uLength])
	{
		uLength++;
	}
	return uLength;
}

int strcmp(const char *s1, const char *s2)
{
	return strncmp(s1, s2, (size_t)-1);
}

int strncmp(const char *s1, const char *s2, size_t uMax)
{
	for(size_t i = 0; i < uMax; i++)
	{
		const unsigned char a = (unsigned char)s1[i];
		const unsigned char b = (unsigned char)s2[i];
		if(a != b)
		{
			return (a < b) ? -1 : 1;
		}
		if(a == 0)
		{
			break;
		}
	}
	return 0;
}

char *strcpy(char *sTo, const char *sFrom)
{
	return (char *)memcpy(sTo, sFrom, strlen(sFrom) + 1);
}

//Like C: fills the rest with nulls, and does not end with one when sFrom is too long.
char *strncpy(char *sTo, const char *sFrom, size_t uMax)
{
	const size_t uLength = strnlen(sFrom, uMax);
	memcpy(sTo, sFrom, uLength);
	memset(sTo + uLength, 0, uMax - uLength);
	return sTo;
}

char *strcat(char *sTo, const char *sFrom)
{
	strcpy(sTo + strlen(sTo), sFrom);
	return sTo;
}

char *strchr(const char *s, int c)
{
	for(;; s++)
	{
		if(*s == (char)c)
		{
			return (char *)s;
		}
		if(*s == 0)
		{
			return NULL;
		}
	}
}

char *strrchr(const char *s, int c)
{
	const char *sFound = NULL;
	for(;; s++)
	{
		if(*s == (char)c)
		{
			sFound = s;
		}
		if(*s == 0)
		{
			return (char *)sFound;
		}
	}
}

char *strstr(const char *s, const char *sFind)
{
	const size_t uLength = strlen(sFind);
	for(; *s; s++)
	{
		if(strncmp(s, sFind, uLength) == 0)
		{
			return (char *)s;
		}
	}
	return (uLength == 0) ? (char *)s : NULL;
}

size_t strspn(const char *s, const char *sAccept)
{
	size_t uLength = 0;
	while(s[uLength] && strchr(sAccept, s[uLength]))
	{
		uLength++;
	}
	return uLength;
}

size_t strcspn(const char *s, const char *sReject)
{
	size_t uLength = 0;
	while(s[uLength] && !strchr(sReject, s[uLength]))
	{
		uLength++;
	}
	return uLength;
}
