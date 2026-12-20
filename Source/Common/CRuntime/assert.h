/*
    assert() terminates the process as crashed, unless NDEBUG is defined.
*/
#ifndef _CRUNTIME_ASSERT_H_
#define _CRUNTIME_ASSERT_H_

void __assert_fail(const char *sCondition, const char *sFile, int iLine) __attribute__((noreturn));

#ifdef NDEBUG
	#define assert(x) ((void)0)
#else
	#define assert(x) ((x) ? (void)0 : __assert_fail(#x, __FILE__, __LINE__))
#endif

#endif
