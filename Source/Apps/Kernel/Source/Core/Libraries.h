////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _LIBRARIES_H_
#define _LIBRARIES_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The files of applications and libraries, and the libraries that processes share.

    A library (.BXL) is in memory once, at an address that is the same in every process. Its code can have the addresses of
        other libraries in it, and is still the same for everyone. Only what it changes, its variables, is copied for each process.
    Nothing goes through a table when an application calls a library: BindBinary() puts the address in each call when it is loaded.

    A library is loaded for the first process that uses it, and freed with the last one. When its file is replaced meanwhile,
        new processes get the new one, next to the old one. So TediOS can be updated while it runs.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"
#include "../../../../Common/SysCall.H"

#include "Paging.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Library LIBRARY;

//What is before the memory in a file, see SysCall.H. ReadBinaryTables() has checked it.
typedef struct _tag_Binary_Tables {
	BINARYHEADER Header;
	byte *pMemory;						//All tables. Everything below points into it.
	const BINARYLIBRARY *pLibraries;
	const BINARYIMPORT *pImports;
	const BINARYEXPORT *pExports;
	const uint *pSites;
	const uint *pRebases;
} BINARYTABLES;

//The libraries of one process. Each is there once, after those that it uses itself.
typedef struct _tag_Library_Set {
	LIBRARY *pLibraries[BINARY_MAX_LIBRARIES];
	uint uCount;
	char sFailed[LIBRARY_NAME_SIZE];	//The one that could not be used.
} LIBRARYSET;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The results are a PROCESSRESULT, PROCESS_EXITED if it worked. The caller has gStorageLock.

//Opens an application, or a library with BINARYFLAG_LIBRARY for uLibraryFlag, and checks its header. Only leaves the file open if it
//	returns PROCESS_EXITED.
uint OpenBinary(const char *sPath, uint uLibraryFlag, uint *pHandle, BINARYHEADER *pHeader);

//Reads the tables after the header. Free them with FreeBinaryTables().
uint ReadBinaryTables(uint uHandle, const BINARYHEADER *pHeader, BINARYTABLES *pTables);
void FreeBinaryTables(BINARYTABLES *pTables);

//Reads the memory from the file, uDataBytes of it.
bool ReadBinaryMemory(uint uHandle, const BINARYHEADER *pHeader, void *pOut);

//Puts the addresses of what it uses from libraries in its memory. uAddress is where the process has it. Attach() has made the set.
void BindBinary(const BINARYTABLES *pTables, byte *pMemory, uintptr_t uAddress, const LIBRARYSET *pSet);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

namespace Libraries {
	//Finds the libraries that a binary uses and those that they use, and loads the ones that are not in memory yet. After an error,
	//	the set has those that it already got: call Release() for that too.
	uint Attach(const char *sApplication, const BINARYTABLES *pTables, LIBRARYSET *pSet);

	//Makes them part of an address space. False if there is not enough memory.
	bool Map(PAGEENTRY *pSpace, const LIBRARYSET *pSet);

	//After the address space is gone.
	void Release(LIBRARYSET *pSet);

	uint PrivateBytes(const LIBRARYSET *pSet);	//What a process needs for them, in whole pages.
	uint List(LIBRARYINFO *pOut, uint uMaxCount);

	//Which library has this address? NULL if none has. *pOffset is how far it is from the start.
	const char *Find(const LIBRARYSET *pSet, uintptr_t uAddress, uint *pOffset);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
