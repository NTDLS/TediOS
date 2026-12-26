/* TediOS: the threads of POSIX, from Pthreads.cpp of Newlib. They are always there, so nothing has to look for them with weak symbols. */
#undef _GLIBCXX_GTHREAD_USE_WEAK
#define _GLIBCXX_GTHREAD_USE_WEAK 0
#include <bits/gthr-posix.h>
