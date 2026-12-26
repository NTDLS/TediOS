newlib 4.6.0 (4.6.0.20260123), from https://sourceware.org/pub/newlib/newlib-4.6.0.20260123.tar.gz. License: BSD and others like it, see
Original/COPYING.NEWLIB.
SHA-512 ffa16d6465c0b429264c46395fa760fbcf072d3ff86e87330ba1f483efcfe66393ef83b03932759444a0ebeaef94d3ca58a59e91ab7b97b2a6ac6be2e7589657

Original has the directories libc and libm of it, with the files that TediOS uses.

Changed, all marked or listed here:
  libc/stdio/vfprintf.c, vfwprintf.c, vfscanf.c and vfwscanf.c: get_arg() gets "(va_list *) ap" instead of "&ap". On x86-64 a va_list that is a
    parameter is a pointer already, so printf("%2$s %1$s") did not even compile.
  libc/stdlib/getopt.c: optind starts as 1, and an application can also set it to 1 before the first call.

Not there, because TediOS has it or can not have it:
  malloc() and the others for memory (Memory.cpp), memcpy(), memmove(), memset(), setjmp() and longjmp() (TEDIOS.BXL), the locks (Threads.cpp),
  system() (Processes.cpp), scandir() (Directories.cpp), signal() and raise() (Signals.cpp), wordexp(), iconv(), what is for other CPUs, and libm/common/frexpl.c, which is a second
  frexpl().

Ours:
  Library.txt       Tells the build where the files are, and which ones are only included by others.
  Include           newlib.h, which its configure would make, and headers that add to those of newlib. They come before them.
                    sys/_pthreadtypes.h, sys/features.h and sys/signal.h replace those of newlib: compare them when updating.
                    Some are for tcc, which newlib takes for a very old compiler: sys/cdefs.h, machine/_default_types.h, math.h.
                    machine/_types.h makes ino_t larger.
  Platform.h        For the files below: the headers of newlib and of TediOS together.
  Files.cpp         open(), read(), write() and the others with a file number.
  Directories.cpp   stat(), rename(), opendir() and the others with a path.
  Processes.cpp     The start and the end, the environment, the user, system().
  Signals.cpp       signal(), sigaction(), raise() and alarm(), instead of libc/signal/signal.c.
  Clock.cpp         The time, and sleeping.
  Threads.cpp       errno and the like for each thread, and the locks.
  Pthreads.cpp      pthread.h, with the threads of TediOS.
  Unix.cpp          mmap(), statvfs(), uname(), getrlimit() and ioctl().
  Memory.cpp        malloc() with the heap of TediOS.
  Errors.cpp        The errors of TediOS as errno.
  ComplexLong.c     The complex functions for a long double.
  Application       Start.cpp, which is linked into each application: it calls main().

To update: replace the files in Original with those of a newer release, make the changes above again if they are still needed, compare newlib.hin with
Include/newlib.h, and run CLIBTEST in TediOS.
