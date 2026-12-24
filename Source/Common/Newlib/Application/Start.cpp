////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The start of an application that uses newlib, which has a main() instead of an ApplicationMain(). ApplicationBuilder links this into each one, see
        Library.txt. It also calls the constructors of global objects, which other applications of TediOS can not have. exit() calls the destructors.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int CMain(int iCount, char **psArguments, char **psEnvironment) asm("main");
extern "C" char **StartNewlib(int *pCount);		//Processes.cpp
extern "C" void exit(int iCode) __attribute__((noreturn));
extern "C" char **environ;

typedef void (*CONSTRUCTOR)(void);

//From link.ld.
extern "C" CONSTRUCTOR __init_array_start[] __attribute__((visibility("hidden")));
extern "C" CONSTRUCTOR __init_array_end[] __attribute__((visibility("hidden")));

//The compiler gives this to newlib with each global object. It says which file the object is in.
extern "C" {
	__attribute__((visibility("hidden"))) void *__dso_handle = &__dso_handle;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	int iCount;
	char **psArguments = StartNewlib(&iCount);
	for(CONSTRUCTOR *pConstructor = __init_array_start; pConstructor < __init_array_end; pConstructor++)
	{
		(*pConstructor)();
	}
	exit(CMain(iCount, psArguments, environ));
}
