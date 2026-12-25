////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TOOLCHAIN_H_
#define _TOOLCHAIN_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The compilers, linker and assembler, with the full path of each. The kernel and the applications have different options for the compiler.
        They come from the variables that Source\Common\Toolchain.bat sets.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Strings.h"

class Toolchain {
public:
	Toolchain(const char *sCompilerOptions);	//The variable with the options: CFLAGS, KERNEL_CFLAGS or DRIVER_CFLAGS.

	String Compiler;
	String CompilerOptions;
	String CCompiler;
	String CCompilerOptions;
	String Linker;
	String LinkerOptions;
	String Assembler;
	String AssemblerOptions;
	String Archiver;
	String Stripper;
	String CompilerLibrary;		//libgcc.a: functions that the compiler calls for what the CPU has no instruction for.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
