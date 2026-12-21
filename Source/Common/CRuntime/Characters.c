/*
    The functions of ctype.h. Only ASCII: every other byte is none of these.
*/
#include "ctype.h"

int isspace(int c)	{ return c == ' ' || (c >= '\t' && c <= '\r'); }
int isdigit(int c)	{ return c >= '0' && c <= '9'; }
int isxdigit(int c)	{ return isdigit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }
int isupper(int c)	{ return c >= 'A' && c <= 'Z'; }
int islower(int c)	{ return c >= 'a' && c <= 'z'; }
int isalpha(int c)	{ return isupper(c) || islower(c); }
int isalnum(int c)	{ return isalpha(c) || isdigit(c); }
int isprint(int c)	{ return c >= ' ' && c < 127; }
int iscntrl(int c)	{ return (c >= 0 && c < ' ') || c == 127; }
int ispunct(int c)	{ return isprint(c) && c != ' ' && !isalnum(c); }
int tolower(int c)	{ return isupper(c) ? c + ('a' - 'A') : c; }
int toupper(int c)	{ return islower(c) ? c - ('a' - 'A') : c; }
