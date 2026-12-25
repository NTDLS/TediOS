////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _ELF_IMAGE_H_
#define _ELF_IMAGE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Reads the files of applications, libraries and drivers. They are ordinary ELF files, see Common/Elf.h and Common/Application/link.ld.

    Nothing in a file is trusted: every number is checked before it is used, so that a damaged file can only harm the process that uses it.

    OpenElf() only looks at the start of the file: which kind it is, and for which version of TediOS. ReadElfImage() reads its memory, and finds in there
        what BindElfImage() needs to put the addresses in it. That is done in the memory of the kernel, before a process has it.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"
#include "../../../../Common/Elf.h"
#include "../../../../Common/SysCall.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ELF_MAX_SEGMENTS	16
#define BUILD_ID_SIZE		20

//An open file.
typedef struct _tag_Elf_File {
	uint uHandle;
	ui64 uBytes;
	ELFHEADER Header;
	ELFSEGMENT Segments[ELF_MAX_SEGMENTS];	//Header.uSegments of them.
	uint uVersion;							//SYSCALL_VERSION it was built with, 0 if it does not say that.
	byte BuildId[BUILD_ID_SIZE];			//Files with the same number are the same.
	bool bBuildId;
	ui64 uDriverOffset;						//Of a driver: where the data of its ELFNOTE_DRIVER is in the file.
	uint uDriverBytes;						//0 if it is no driver.
} ELFFILE;

//A library that a file uses.
typedef struct _tag_Elf_Library {
	const char *sName;						//The name of its file, like "FORMS.BXL".
	const char *sVersion;					//The version that it must have, NULL for any.
	uint uIndex;							//Of the version, for the symbols that are in this library.
} ELFLIBRARY;

//The memory of a file, as it is when it starts. All texts and tables are in pMemory.
typedef struct _tag_Elf_Image {
	byte *pMemory;							//uDataBytes, in whole pages. Zeros after that, up to uMemoryBytes. See ReadElfImage().
	uint uPages;							//That pMemory has.
	ui64 uBase;								//The address of the first page in the file.
	uint uSharedBytes;						//The code and what else never changes. Whole pages.
	uint uDataBytes;
	uint uMemoryBytes;
	uint uEntry;							//From the start.

	const char *sVersion;					//Of a library: its own one, NULL for none.
	ELFLIBRARY Libraries[BINARY_MAX_LIBRARIES];
	uint uLibraries;

	const char *sStrings;
	uint uStringBytes;
	const ELFSYMBOL *pSymbols;
	uint uSymbols;
	const ushort *pVersions;				//The index of the version of each symbol. NULL for none.
	const uint *pBuckets;					//The first symbol for a number of a name, and then the next one with the same number.
	const uint *pChains;
	uint uBuckets;
	const ELFRELOCATION *pRelocations[2];
	uint uRelocations[2];
} ELFIMAGE;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//These return a PROCESSRESULT, PROCESS_EXITED if it worked. The caller has gStorageLock, see LoadFiles.h.

//Opens a file and checks its start. uType is ELFTYPE_*, and that of a driver is ELFTYPE_LIBRARY. Only leaves the file open if it returns PROCESS_EXITED.
uint OpenElf(const char *sPath, uint uType, ELFFILE *pFile, bool bDriver = false);
void CloseElf(ELFFILE *pFile);

//Reads the memory of an open file, also after an earlier error. Free it with FreeElfImage(). bAll: pMemory also has the zeros at the end, so it can be
//	used where it is.
uint ReadElfImage(const ELFFILE *pFile, ELFIMAGE *pImage, bool bAll = false);
void FreeElfImage(ELFIMAGE *pImage);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Finds something in a library, from the start of its memory.
bool FindElfSymbol(const ELFIMAGE *pImage, const char *sName, uint *pOffset);

//Puts the addresses in the memory. uAddress is where the process will have it, pLibraries and pAddresses are what it uses, in the order of
//	pImage->Libraries. False if something is not there: *pFailed is the library that should have it, or uLibraries if that is not known.
//	pFindOther looks for what is in none of them. Can be NULL.
bool BindElfImage(ELFIMAGE *pImage, uintptr_t uAddress, const ELFIMAGE *const *pLibraries, const uintptr_t *pAddresses, uint *pFailed,
	bool (*pFindOther)(const char *sName, uintptr_t *pAddress) = NULL);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
