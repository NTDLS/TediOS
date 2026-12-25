///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_RUNTIME_CPP_
#define _API_RUNTIME_CPP_
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What the compiler needs for new, delete and virtual functions. new never returns NULL: when the memory is gone, the
        process exits with a message, like an application in C++ ends with an exception that nobody catches. There are no
        exceptions here, and a constructor would otherwise run on NULL.
    Global objects still get no constructors or destructors, see FormSurface.h.
*/
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../sprintf.H"
#include "Heap.h"
#include "System.h"

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void *Allocate(__SIZE_TYPE__ uBytes)
{
	void *pMemory = malloc(uBytes ? (uint)uBytes : 1);
	if(!pMemory)
	{
		printf("Out of memory: %u bytes could not be allocated.\n", (uint)uBytes);
		Exit(1);
	}
	return pMemory;
}

void *operator new(__SIZE_TYPE__ uBytes)
{
	return Allocate(uBytes);
}

void *operator new[](__SIZE_TYPE__ uBytes)
{
	return Allocate(uBytes);
}

void operator delete(void *pMemory)
{
	free(pMemory);
}

void operator delete[](void *pMemory)
{
	free(pMemory);
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Called when a pure virtual function runs, which only happens in a constructor or destructor of the class itself.
extern "C" void __cxa_pure_virtual(void)
{
	printf("A pure virtual function was called.\n");
	Exit(1);
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
