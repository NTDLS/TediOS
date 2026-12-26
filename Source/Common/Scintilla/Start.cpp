////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SCINTILLA_START_CPP_
#define _SCINTILLA_START_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Scintilla, Lexilla and the C++ library have global objects with constructors, and exceptions. The kernel knows neither, and most applications that use
        this library have no newlib that would take care of it. So the library does it itself, before the first editor is made.
    Newlib/Application/Start.cpp does the same for applications.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Bridge.h"

typedef void (*CONSTRUCTOR)(void);

//From link.ld, of this library.
extern "C" CONSTRUCTOR __init_array_start[] __attribute__((visibility("hidden")));
extern "C" CONSTRUCTOR __init_array_end[] __attribute__((visibility("hidden")));
extern "C" const char __eh_frame_start[] __attribute__((visibility("hidden")));

//In libgcc, which this library has a copy of. It keeps what it needs in the second argument, 6 pointers.
extern "C" void __register_frame_info(const void *pTables, void *pObject);

//The compiler gives this to newlib with each global object. It says which file the object is in.
extern "C" {
	__attribute__((visibility("hidden"))) void *__dso_handle = &__dso_handle;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Editors are only made by the thread with the forms, so two can not start it at once.
void StartScintilla(void)
{
	static bool bStarted;
	static void *pObject[8];
	if(bStarted)
	{
		return;
	}
	bStarted = true;
	__register_frame_info(__eh_frame_start, pObject);
	for(CONSTRUCTOR *pConstructor = __init_array_start; pConstructor < __init_array_end; pConstructor++)
	{
		(*pConstructor)();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
