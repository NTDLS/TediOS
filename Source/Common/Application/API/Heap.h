////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_HEAP_H_
#define _API_HEAP_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The heap of the application: malloc(), calloc(), realloc() and free(). The heap itself is an object in Heap.cpp that
        nothing else sees, so that nothing can use it but these functions. new and delete use them too, see Runtime.cpp.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SystemCall.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The heap of the application. All threads use it, one at a time.
#ifdef HAS_C_LIBRARY
	#include <stdlib.h> //It gets its memory from the same heap.
#else
void *malloc(size_t uBytes);
void *calloc(size_t uElementCount, size_t uElementSize);	//Zeroed.
void *realloc(void *pAddress, size_t uTotalBytes);		//pAddress can be NULL. Returns NULL if it failed, pAddress is still valid then.
void free(void *pAddress);								//NULL is allowed and does nothing.
#endif
char *DuplicateText(const char *sText);					//A copy, for free(). NULL if there is not enough memory.
//At a multiple of uAlignment, which is a power of 2. All others are at a multiple of 16. realloc() does not keep that.
void *AllocateAligned(size_t uAlignment, size_t uBytes);
size_t GetAllocationSize(void *pAddress);				//How many bytes it can hold, which can be some more than were asked for.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
