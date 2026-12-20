/*
    Kinds of characters, only ASCII. See Characters.c.
*/
#ifndef _CRUNTIME_CTYPE_H_
#define _CRUNTIME_CTYPE_H_

int isspace(int c);
int isdigit(int c);
int isxdigit(int c);
int isalpha(int c);
int isalnum(int c);
int isupper(int c);
int islower(int c);
int isprint(int c);
int iscntrl(int c);
int ispunct(int c);
int tolower(int c);
int toupper(int c);

#endif
