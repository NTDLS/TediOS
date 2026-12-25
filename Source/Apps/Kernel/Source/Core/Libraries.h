////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _LIBRARIES_H_
#define _LIBRARIES_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The libraries that processes share. See ElfImage.h for how their files are read.

    A library (.BXL) is in memory once, at an address that is the same in every process. Its code can have the addresses of
        other libraries in it, and is still the same for everyone. Only what it changes, its variables, is copied for each process.
    An application has a table with the addresses of what it uses from libraries, and so has each library. BindElfImage() fills it in.

    A library is loaded for the first application that uses it, and freed with the last one, see Images.h. When its file is replaced meanwhile,
        new processes get the new one, next to the old one. So TediOS can be updated while it runs.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"
#include "../../../../Common/SysCall.H"

#include "ElfImage.h"
#include "Paging.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Library LIBRARY;

//The libraries of one process. Each is there once, after those that it uses itself.
typedef struct _tag_Library_Set {
	LIBRARY *pLibraries[BINARY_MAX_LIBRARIES];
	uint uCount;
	char sFailed[LIBRARY_NAME_SIZE];	//The one that could not be used.
} LIBRARYSET;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The caller has gStorageLock.
namespace Libraries {
	//Finds the libraries that an application uses and those that they use, loads the ones that are not in memory yet, and puts the addresses in
	//	the application. Returns a PROCESSRESULT, PROCESS_EXITED if it worked. After an error, the set has those that it already got: call
	//	Release() for that too.
	uint Attach(const char *sApplication, ELFIMAGE *pImage, LIBRARYSET *pSet);

	//Would the application get the same ones, if it was loaded now? Not after a file was replaced.
	bool AreCurrent(const char *sApplication, const LIBRARYSET *pSet);

	//Makes them part of an address space. False if there is not enough memory.
	bool Map(PAGEENTRY *pSpace, const LIBRARYSET *pSet);

	void CountProcess(const LIBRARYSET *pSet, bool bStarts);	//For List(): a process uses them from now on, or not anymore.

	//When the application is freed, after the address spaces of its processes are gone.
	void Release(LIBRARYSET *pSet);

	uint PrivateBytes(const LIBRARYSET *pSet);	//What a process needs for them, in whole pages.
	uint List(LIBRARYINFO *pOut, uint uMaxCount);

	uint ListModules(const LIBRARYSET *pSet, DEBUGMODULE *pOut, uint uMaxCount);	//Returns how many there are.

	//Which library has this address? NULL if none has. *pOffset is how far it is from the start.
	const char *Find(const LIBRARYSET *pSet, uintptr_t uAddress, uint *pOffset);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
