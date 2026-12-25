////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    malloc() and the others of C, with the heap of TediOS: an application has only one heap, also when C and C++ code are mixed in it. The names of
        the C functions are given with asm(), because TediOS has C++ functions with the same names.
    malloc(0) returns an address here, like on other systems. That of TediOS returns NULL, which C code from others takes for an error.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../Application/API/Heap.h"
#include <sys/errno.h>

struct _reent;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" {
	void *CMalloc(size_t uBytes) asm("malloc");
	void *CCalloc(size_t uCount, size_t uSize) asm("calloc");
	void *CRealloc(void *p, size_t uBytes) asm("realloc");
	void CFree(void *p) asm("free");
	void cfree(void *p);
	void *memalign(size_t uAlignment, size_t uBytes);
	void *aligned_alloc(size_t uAlignment, size_t uBytes);
	int posix_memalign(void **ppOut, size_t uAlignment, size_t uBytes);
	void *valloc(size_t uBytes);
	void *pvalloc(size_t uBytes);
	size_t malloc_usable_size(void *p);

	//newlib itself uses these.
	void *_malloc_r(struct _reent *, size_t uBytes);
	void *_calloc_r(struct _reent *, size_t uCount, size_t uSize);
	void *_realloc_r(struct _reent *, void *p, size_t uBytes);
	void _free_r(struct _reent *, void *p);
	void *_memalign_r(struct _reent *, size_t uAlignment, size_t uBytes);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void *Check(void *p)
{
	if(!p)
	{
		errno = ENOMEM;
	}
	return p;
}

void *CMalloc(size_t uBytes)
{
	return Check(malloc(uBytes ? uBytes : 1));
}

void *CCalloc(size_t uCount, size_t uSize)
{
	return Check((uCount && uSize) ? calloc(uCount, uSize) : calloc(1, 1));
}

void *CRealloc(void *p, size_t uBytes)
{
	return Check(realloc(p, uBytes ? uBytes : 1));
}

void CFree(void *p)
{
	free(p);
}

void cfree(void *p)
{
	free(p);
}

void *memalign(size_t uAlignment, size_t uBytes)
{
	return Check(AllocateAligned(uAlignment, uBytes ? uBytes : 1));
}

void *aligned_alloc(size_t uAlignment, size_t uBytes)
{
	return memalign(uAlignment, uBytes);
}

//Returns the error instead of setting errno.
int posix_memalign(void **ppOut, size_t uAlignment, size_t uBytes)
{
	if(uAlignment < sizeof(void *) || (uAlignment & (uAlignment - 1)))
	{
		return EINVAL;
	}
	void *p = AllocateAligned(uAlignment, uBytes ? uBytes : 1);
	if(!p)
	{
		return ENOMEM;
	}
	*ppOut = p;
	return 0;
}

void *valloc(size_t uBytes)
{
	return memalign(MEMORY_PAGE_SIZE, uBytes);
}

void *pvalloc(size_t uBytes)
{
	return memalign(MEMORY_PAGE_SIZE, (uBytes + MEMORY_PAGE_SIZE - 1) & ~(size_t)(MEMORY_PAGE_SIZE - 1));
}

size_t malloc_usable_size(void *p)
{
	return GetAllocationSize(p);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void *_malloc_r(struct _reent *, size_t uBytes)
{
	return CMalloc(uBytes);
}

void *_calloc_r(struct _reent *, size_t uCount, size_t uSize)
{
	return CCalloc(uCount, uSize);
}

void *_realloc_r(struct _reent *, void *p, size_t uBytes)
{
	return CRealloc(p, uBytes);
}

void _free_r(struct _reent *, void *p)
{
	free(p);
}

void *_memalign_r(struct _reent *, size_t uAlignment, size_t uBytes)
{
	return memalign(uAlignment, uBytes);
}
