////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The start of an application that uses newlib, which has a main() instead of an ApplicationMain(). ApplicationBuilder links this into each one, see
        Library.txt. It also calls the constructors of global objects, which other applications of TediOS can not have. exit() calls the destructors.
    An application in C++ that uses exceptions also has functions of the compiler that need to know where its tables are.
    In C, the attributes "constructor" and "destructor" of a function do the same.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int CMain(int iCount, char **psArguments, char **psEnvironment) asm("main");
extern "C" char **StartNewlib(int *pCount);		//Processes.cpp
extern "C" void exit(int iCode) __attribute__((noreturn));
extern "C" int atexit(void (*Function)(void));
extern "C" char **environ;

typedef void (*CONSTRUCTOR)(void);

//From link.ld.
extern "C" CONSTRUCTOR __init_array_start[] __attribute__((visibility("hidden")));
extern "C" CONSTRUCTOR __init_array_end[] __attribute__((visibility("hidden")));
extern "C" CONSTRUCTOR __fini_array_start[] __attribute__((visibility("hidden")));
extern "C" CONSTRUCTOR __fini_array_end[] __attribute__((visibility("hidden")));

//The tables for exceptions, from link.ld. Weak, because TinyCC does not make them.
extern "C" const char __eh_frame_start[] __attribute__((weak));

//In libgcc, and only in the application when it uses exceptions. It keeps what it needs in the second argument, 6 pointers.
extern "C" void __register_frame_info(const void *pTables, void *pObject) __attribute__((weak));

//The compiler gives this to newlib with each global object. It says which file the object is in.
extern "C" {
	__attribute__((visibility("hidden"))) void *__dso_handle = &__dso_handle;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The functions with the attribute "destructor", the last one first.
static void CallDestructors(void)
{
	for(CONSTRUCTOR *pDestructor = __fini_array_end; pDestructor > __fini_array_start; )
	{
		(*--pDestructor)();
	}
}

extern "C" int ApplicationMain(void)
{
	int iCount;
	char **psArguments = StartNewlib(&iCount);
	if(__register_frame_info && __eh_frame_start)
	{
		static void *pObject[8];
		__register_frame_info(__eh_frame_start, pObject);
	}
	atexit(CallDestructors); //The first one here is the last one that exit() calls.
	for(CONSTRUCTOR *pConstructor = __init_array_start; pConstructor < __init_array_end; pConstructor++)
	{
		(*pConstructor)();
	}
	exit(CMain(iCount, psArguments, environ));
}
