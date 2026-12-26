libstdc++ of GCC 15.2.0, the C++ library. License: GPL 3 with the GCC Runtime Library Exception, see COPYING3 and COPYING.RUNTIME in Original.
Where it is from and how to update it is in Source/Common/Gcc/README.txt. Original is not changed.

It was configured without threads. What turns them on is changed by hand: _GLIBCXX_HAS_GTHREADS and the clock, sleep and lock macros in Generated/config.h and
in Include/x86_64-tedios/bits/c++config.h, and gthr-default.h next to it, which is the one for POSIX threads. ThreadTest tests that.
