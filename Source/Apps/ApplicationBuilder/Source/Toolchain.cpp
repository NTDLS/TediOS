////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TOOLCHAIN_CPP_
#define _TOOLCHAIN_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See Toolchain.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"

#include "Toolchain.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static String GetVariable(const char *sName)
{
	char *sValue = GetEnv(sName);
	if(!sValue)
	{
		FailBuild("The variable %s is missing, call Source\\Common\\Toolchain.bat first.", sName);
	}
	const String Value(sValue);
	free(sValue);
	return Value;
}

//The variable has the name that it has on Windows, see FindApplication().
static String GetApplication(const char *sVariable)
{
	const String Name = GetVariable(sVariable);
	char sPath[APPLICATION_MAX_PATH];
	if(!FindApplication(Name.Text(), sPath))
	{
		FailBuild("%s was not found. It is an application of TediOS, so it should be in \\Apps.", Name.Text());
	}
	return String(sPath);
}

static String GetCompilerLibrary(void)
{
	char sPath[APPLICATION_MAX_PATH];
	if(!FindSystemFile("Development\\Libraries\\libgcc.a", sPath))
	{
		FailBuild("There is no Development\\Libraries\\libgcc.a.");
	}
	return String(sPath);
}

Toolchain::Toolchain(bool bKernel)
	: Compiler(GetApplication("GXX")), CompilerOptions(GetVariable(bKernel ? "KERNEL_CFLAGS" : "CFLAGS")),
	CCompiler(GetApplication("GCC")), CCompilerOptions(GetVariable("C_FLAGS")),
	Linker(GetApplication("LD")), LinkerOptions(GetVariable("LDFLAGS")),
	Assembler(GetApplication("NASM_EXE")), AssemblerOptions(GetVariable("NASMFLAGS")),
	Archiver(GetApplication("AR")), Stripper(GetApplication("STRIP")), CompilerLibrary(GetCompilerLibrary())
{
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
