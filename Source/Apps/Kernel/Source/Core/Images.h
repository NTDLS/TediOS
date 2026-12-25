////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _IMAGES_H_
#define _IMAGES_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    An application is in memory once, also when several processes run it. They have the same pages of its code, and each gets a copy of its variables, as with
        libraries (see Libraries.h). The addresses of the libraries that it uses are in it already.
    It stays in memory after the last process, so that it starts at once the next time: a compiler can have 44 MB, and runs once for each file. Those that were
        not used for the longest time go first. When the file or one of the libraries has been replaced, the next process gets the new one.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "ElfImage.h"
#include "Libraries.h"
#include "Paging.H"

typedef struct _tag_Application_Image APPLICATIONIMAGE;

//The caller of all of these has gStorageLock, except for Map(), Entry() and PrivateBytes(): what they need stays the same while a process has the image.
namespace Images {
	//Finds or loads an application with its libraries, for a new process. Returns a PROCESSRESULT, PROCESS_EXITED if it worked: call Release() when
	//	the address space of the process is gone. sFailed gets the library that could not be used, and must have room for LIBRARY_NAME_SIZE characters.
	uint Attach(const char *sPath, APPLICATIONIMAGE **ppOut, char *sFailed);
	void Release(APPLICATIONIMAGE *pImage);

	PAGEENTRY *Map(const APPLICATIONIMAGE *pImage);	//A new address space with it and its libraries. NULL if there is not enough memory.
	bool FreeUnused(void);							//Those without a process, when memory is needed. False if there were none.

	uintptr_t Entry(const APPLICATIONIMAGE *pImage);	//The address where a process starts.
	uint PrivateBytes(const APPLICATIONIMAGE *pImage);	//What each process has for itself, also of the libraries.
	uint ListModules(const APPLICATIONIMAGE *pImage, DEBUGMODULE *pOut, uint uMaxCount);	//The application, and then its libraries. Returns how many there are.
	const LIBRARYSET *LibrariesOf(const APPLICATIONIMAGE *pImage);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
