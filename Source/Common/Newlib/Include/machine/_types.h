/*
    machine/_types.h of newlib, with 64 bits for the number of a file instead of 16. Compilers take two files with the same number for one, and with
    16 bits that happens with a few hundred headers. See GetNumber() in Directories.cpp.
*/
#ifndef _TEDIOS_MACHINE__TYPES_H_
#define _TEDIOS_MACHINE__TYPES_H_

#include_next <machine/_types.h>

#define __machine_ino_t_defined
typedef unsigned long __ino_t;

#endif
