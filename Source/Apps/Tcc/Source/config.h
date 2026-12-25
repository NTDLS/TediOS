////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    TinyCC for TediOS. Elsewhere, its configure makes this file. TCC_TARGET and TARGETOS are what it makes code for, which is also what it runs on.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TCC_VERSION		"0.9.28rc"

#define TCC_TARGET_X86_64	1
#define TARGETOS_TediOS		1

#define CONFIG_TCC_STATIC	1		//No dlopen().
#define CONFIG_TCC_SEMLOCK	0		//Nothing uses the compiler from two threads.
#define CONFIG_TCC_PREDEFS	0		//tccdefs.h is read from the disk.
#define CONFIG_TCC_PIE		1		//Applications only get their addresses from tables, as the kernel wants it.

//-b and -bt need signals, which tell an application that it has crashed. TediOS has none.
#define CONFIG_TCC_BACKTRACE	0
#define CONFIG_TCC_BCHECK		0

//{B} is the disk that tcc is on, like "C:". See TediOS.cpp.
#define CONFIG_TCCDIR				GetTccDirectory()
#define CONFIG_TCC_SYSINCLUDEPATHS	"{B}/Development/Compilers/Tcc;{B}/Development/Includes/Newlib;{B}/Development/Includes"
#define CONFIG_TCC_LIBPATHS			"{B}/System/Libraries;{B}/Development/Libraries"
#define CONFIG_TCC_CRTPREFIX		"{B}/Development/Libraries"
#define TCC_LIBTCC1					"TCCRUNTIME.BXL"
