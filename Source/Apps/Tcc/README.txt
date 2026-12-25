TinyCC 0.9.28rc, from https://repo.or.cz/tinycc.git, branch mob, commit b7f9029d4683bb6081de7052bc5dbac2eb14c0bd. License: LGPL 2.1, see
Original/COPYING. Original/RELICENSING lists who also allows another license.

Original has the files of it for x86-64, and its headers. What its directory lib has is in Source/Common/TccRuntime, unchanged.

Changed, all marked with TARGETOS_TediOS or __TediOS__:
  tcc.h               Paths with a drive and with both separators, -run without code in the own memory, what TediOS.cpp has.
  tcc.c               -run makes an application and runs it. The names .BXE and .BXL. The help does not have what is missing.
  libtcc.c            -lNAME is NAME.BXL, -lc and -lm are NEWLIB.BXL. No unwind tables.
  tccpp.c             The macros __TediOS__ and __ELF__, and not __unix__.
  tccelf.c            What starts an application and which libraries it gets, only those that it uses, its address, no interpreter, the build ID of
                      a library, and errors for what the kernel would refuse: absolute addresses in the code, and thread-local variables.
  tcctools.c          Does not start a tcc for another CPU.
  x86_64-link.c       The address of applications.
  include/tccdefs.h   The types and functions as on Linux.

Ours:
  Application.txt     Tells the build where the files are, and copies the headers to Development/Compilers/Tcc.
  Source/config.h     The settings, which its configure would make.
  Source/TediOS.cpp   Where its files are, and running an application for -run.

To update: replace the files in Original and in Source/Common/TccRuntime/Original with those of a newer version, make the changes above again, and run
its tests, tests/tests2, in TediOS. Then let it compile itself twice: both results have to be the same.
