////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _ELF_IMAGE_CPP_
#define _ELF_IMAGE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Reads the files of applications and libraries. See ElfImage.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/String.H"

#include "ElfImage.h"
#include "LoadFiles.h"
#include "MemoryManager.h"

#include "../Drivers/SerialPort.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define IMAGE_MAX_MEMORY	(64u * ONEMEGABYTE)
#define MAX_NOTE_BYTES		4096

static uint WholePages(ui64 uBytes)
{
	return (uint)((uBytes + MEMORY_PAGE_SIZE - 1) / MEMORY_PAGE_SIZE);
}

//Is this part of the file really there?
static bool IsInFile(const ELFFILE *pFile, ui64 uOffset, ui64 uBytes)
{
	return uOffset <= pFile->uBytes && uBytes <= pFile->uBytes - uOffset;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Finds the version of TediOS, the build ID and what a driver is for in a segment with notes, which is in memory.
static bool FindNotes(ELFFILE *pFile, const ELFSEGMENT *pSegment, const byte *Notes)
{
	const uint uBytes = (uint)pSegment->uFileBytes;
	for(uint uPlace = 0; uBytes - uPlace >= sizeof(ELFNOTE); )
	{
		const ELFNOTE *pNote = (const ELFNOTE *)(Notes + uPlace);
		uPlace += sizeof(ELFNOTE);
		if(pNote->uNameBytes > MAX_NOTE_BYTES || pNote->uDataBytes > MAX_NOTE_BYTES)
		{
			return false;
		}
		const uint uName = (pNote->uNameBytes + 3) & ~3u;
		const uint uData = (pNote->uDataBytes + 3) & ~3u;
		if(uName + uData > uBytes - uPlace)
		{
			return false;
		}
		const byte *pName = Notes + uPlace;
		const byte *pData = pName + uName;
		const bool bOurs = pNote->uNameBytes == sizeof(ELFNOTE_TEDIOS) && memcmp((void *)pName, (void *)ELFNOTE_TEDIOS, sizeof(ELFNOTE_TEDIOS)) == 0;
		if(bOurs && pNote->uType == ELFNOTE_VERSION && pNote->uDataBytes == sizeof(uint))
		{
			pFile->uVersion = *(const uint *)pData;
		}
		else if(bOurs && pNote->uType == ELFNOTE_DRIVER)
		{
			pFile->uDriverOffset = pSegment->uOffset + (pData - Notes);
			pFile->uDriverBytes = pNote->uDataBytes;
		}
		else if(pNote->uNameBytes == sizeof(ELFNOTE_GNU) && memcmp((void *)pName, (void *)ELFNOTE_GNU, sizeof(ELFNOTE_GNU)) == 0
			&& pNote->uType == ELFNOTE_BUILD_ID && pNote->uDataBytes == BUILD_ID_SIZE)
		{
			memcpy(pFile->BuildId, pData, BUILD_ID_SIZE);
			pFile->bBuildId = true;
		}
		uPlace += uName + uData;
	}
	return true;
}

static bool ReadNotes(ELFFILE *pFile, const ELFSEGMENT *pSegment)
{
	byte *pNotes = (pSegment->uFileBytes <= MAX_NOTE_BYTES) ? (byte *)malloc(MAX_NOTE_BYTES) : NULL;
	const bool bFound = pNotes && LoadFiles::ReadAt(pFile->uHandle, pSegment->uOffset, pNotes, (uint)pSegment->uFileBytes)
		&& FindNotes(pFile, pSegment, pNotes);
	if(pNotes)
	{
		free(pNotes);
	}
	return bFound;
}

//Everything of OpenElf() after the file is open.
static uint ReadStart(ELFFILE *pFile, uint uType, bool bDriver)
{
	ELFHEADER *pHeader = &pFile->Header;
	if(!IsInFile(pFile, 0, sizeof(ELFHEADER)))
	{
		return PROCESS_INVALID;
	}
	if(!LoadFiles::ReadAt(pFile->uHandle, 0, pHeader, sizeof(ELFHEADER)))
	{
		return PROCESS_FILE_ERROR;
	}
	if(memcmp(pHeader->Magic, (void *)ELF_MAGIC, sizeof(pHeader->Magic)) != 0
		|| pHeader->uClass != ELF_CLASS_64 || pHeader->uOrder != ELF_ORDER_LITTLE || pHeader->uMachine != ELF_MACHINE_X64
		|| pHeader->uType != uType
		|| pHeader->uSegments > ELF_MAX_SEGMENTS || pHeader->uSegmentBytes != sizeof(ELFSEGMENT)
		|| !IsInFile(pFile, pHeader->uSegmentOffset, pHeader->uSegments * sizeof(ELFSEGMENT)))
	{
		return PROCESS_INVALID;
	}
	if(!LoadFiles::ReadAt(pFile->uHandle, pHeader->uSegmentOffset, pFile->Segments, pHeader->uSegments * sizeof(ELFSEGMENT)))
	{
		return PROCESS_FILE_ERROR;
	}
	for(uint uSegment = 0; uSegment < pHeader->uSegments; uSegment++)
	{
		const ELFSEGMENT *pSegment = &pFile->Segments[uSegment];
		if(!IsInFile(pFile, pSegment->uOffset, pSegment->uFileBytes) || (pSegment->uType == ELFSEGMENT_NOTE && !ReadNotes(pFile, pSegment)))
		{
			return PROCESS_INVALID;
		}
	}
	if(bDriver)
	{
		return pFile->uDriverBytes ? PROCESS_EXITED : PROCESS_INVALID; //Its version is that of the kernel, see DriverLoader.cpp.
	}
	if(!pFile->uVersion || (uType == ELFTYPE_LIBRARY && !pFile->bBuildId))
	{
		return PROCESS_INVALID; //An application of another system, or not made with link.ld.
	}
	return (pFile->uVersion == SYSCALL_VERSION) ? PROCESS_EXITED : PROCESS_WRONG_VERSION;
}

uint OpenElf(const char *sPath, uint uType, ELFFILE *pFile, bool bDriver)
{
	SYSFILEINFO Info;
	memset(pFile, 0, sizeof(ELFFILE));
	if(!LoadFiles::GetInfo(sPath, &Info) || !(pFile->uHandle = LoadFiles::Open(sPath)))
	{
		return PROCESS_FILE_ERROR;
	}
	pFile->uBytes = Info.uSize;
	const uint uResult = ReadStart(pFile, uType, bDriver);
	if(uResult != PROCESS_EXITED)
	{
		CloseElf(pFile);
	}
	return uResult;
}

void CloseElf(ELFFILE *pFile)
{
	LoadFiles::Close(pFile->uHandle);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Decides where everything goes: the segments that are never written to first, and the others from another page on.
static bool PlaceSegments(const ELFFILE *pFile, ELFIMAGE *pImage)
{
	ui64 uEnd = 0;				//Of the previous segment.
	ui64 uSharedEnd = 0;
	ui64 uDataEnd = 0;
	bool bFirst = true;
	bool bPrivate = false;
	for(uint uSegment = 0; uSegment < pFile->Header.uSegments; uSegment++)
	{
		const ELFSEGMENT *pSegment = &pFile->Segments[uSegment];
		if(pSegment->uType != ELFSEGMENT_LOAD || (pSegment->uMemoryBytes == 0 && pSegment->uFileBytes == 0))
		{
			continue; //An application without variables has an empty one.
		}
		if(bFirst)
		{
			bFirst = false;
			pImage->uBase = pSegment->uAddress - (pSegment->uAddress % MEMORY_PAGE_SIZE);
		}
		const ui64 uStart = pSegment->uAddress - pImage->uBase; //Too large for one that is before the first.
		if(uStart < uEnd || uStart > IMAGE_MAX_MEMORY || pSegment->uMemoryBytes > IMAGE_MAX_MEMORY - uStart || pSegment->uFileBytes > pSegment->uMemoryBytes)
		{
			return false;
		}
		uEnd = uStart + pSegment->uMemoryBytes;
		if(pSegment->uFlags & ELFFLAG_WRITE)
		{
			if(!bPrivate)
			{
				pImage->uSharedBytes = (uint)(uStart - (uStart % MEMORY_PAGE_SIZE));
				bPrivate = true;
			}
		}
		else if(!bPrivate)
		{
			uSharedEnd = uEnd;
		}
		if(pSegment->uFileBytes > 0)
		{
			uDataEnd = uStart + pSegment->uFileBytes;
		}
	}
	if(!bPrivate)
	{
		pImage->uSharedBytes = WholePages(uEnd) * MEMORY_PAGE_SIZE;
	}
	pImage->uMemoryBytes = (uEnd > pImage->uSharedBytes) ? (uint)uEnd : pImage->uSharedBytes;
	pImage->uDataBytes = (uDataEnd > pImage->uSharedBytes) ? (uint)uDataEnd : pImage->uSharedBytes;
	return uDataEnd > 0 && uSharedEnd <= pImage->uSharedBytes;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A place of the file in memory, NULL if not all of it is there. uAddress is as in the file.
static byte *PlaceOf(const ELFIMAGE *pImage, ui64 uAddress, ui64 uBytes)
{
	const ui64 uPlace = uAddress - pImage->uBase;
	return (uPlace <= pImage->uDataBytes && uBytes <= pImage->uDataBytes - uPlace) ? pImage->pMemory + uPlace : NULL;
}

//All strings end in the table, see ReadTables().
static const char *StringAt(const ELFIMAGE *pImage, ui64 uString)
{
	return (uString < pImage->uStringBytes) ? pImage->sStrings + uString : NULL;
}

//The values of the dynamic segment that are needed.
typedef struct _tag_Dynamic_Values {
	ui64 uHash;
	ui64 uStrings;
	ui64 uStringBytes;
	ui64 uSymbols;
	ui64 uVersions;
	ui64 uRelocations[2];
	ui64 uRelocationBytes[2];
	ui64 uDefined;
	ui64 uDefinedCount;
	ui64 uNeeded;
	ui64 uNeededCount;
} DYNAMICVALUES;

static void AddValue(DYNAMICVALUES *pValues, const ELFDYNAMIC *pEntry)
{
	switch(pEntry->uType)
	{
		case ELFDYNAMIC_HASH:				pValues->uHash = pEntry->uValue; break;
		case ELFDYNAMIC_STRINGS:			pValues->uStrings = pEntry->uValue; break;
		case ELFDYNAMIC_STRING_BYTES:		pValues->uStringBytes = pEntry->uValue; break;
		case ELFDYNAMIC_SYMBOLS:			pValues->uSymbols = pEntry->uValue; break;
		case ELFDYNAMIC_SYMBOL_VERSIONS:	pValues->uVersions = pEntry->uValue; break;
		case ELFDYNAMIC_RELOCATIONS:		pValues->uRelocations[0] = pEntry->uValue; break;
		case ELFDYNAMIC_RELOCATION_BYTES:	pValues->uRelocationBytes[0] = pEntry->uValue; break;
		case ELFDYNAMIC_CALLS:				pValues->uRelocations[1] = pEntry->uValue; break;
		case ELFDYNAMIC_CALL_BYTES:			pValues->uRelocationBytes[1] = pEntry->uValue; break;
		case ELFDYNAMIC_DEFINED:			pValues->uDefined = pEntry->uValue; break;
		case ELFDYNAMIC_DEFINED_COUNT:		pValues->uDefinedCount = pEntry->uValue; break;
		case ELFDYNAMIC_NEEDED:				pValues->uNeeded = pEntry->uValue; break;
		case ELFDYNAMIC_NEEDED_COUNT:		pValues->uNeededCount = pEntry->uValue; break;
		default:							break; //For other systems.
	}
}

//The version that the library itself has. The first one in the table is the name of its file.
static bool ReadOwnVersion(ELFIMAGE *pImage, const DYNAMICVALUES *pValues)
{
	ui64 uAddress = pValues->uDefined;
	for(ui64 uVersion = 0; uVersion < pValues->uDefinedCount; uVersion++)
	{
		const ELFDEFINEDVERSION *pVersion = (const ELFDEFINEDVERSION *)PlaceOf(pImage, uAddress, sizeof(ELFDEFINEDVERSION));
		const uint *pName = pVersion ? (const uint *)PlaceOf(pImage, uAddress + pVersion->uFirstName, sizeof(uint)) : NULL;
		if(!pName)
		{
			return false;
		}
		if(!(pVersion->uFlags & ELFVERSION_FILE))
		{
			return (pImage->sVersion = StringAt(pImage, *pName)) != NULL;
		}
		if(!pVersion->uNext)
		{
			break;
		}
		uAddress += pVersion->uNext;
	}
	return true;
}

//The versions that the libraries must have. The linker makes one for each library.
static bool ReadNeededVersions(ELFIMAGE *pImage, const DYNAMICVALUES *pValues)
{
	ui64 uAddress = pValues->uNeeded;
	for(ui64 uCount = 0; uCount < pValues->uNeededCount; uCount++)
	{
		const ELFNEEDEDVERSIONS *pNeeded = (const ELFNEEDEDVERSIONS *)PlaceOf(pImage, uAddress, sizeof(ELFNEEDEDVERSIONS));
		const ELFVERSIONNAME *pName = pNeeded ? (const ELFVERSIONNAME *)PlaceOf(pImage, uAddress + pNeeded->uFirstName, sizeof(ELFVERSIONNAME)) : NULL;
		const char *sLibrary = pName ? StringAt(pImage, pNeeded->uLibrary) : NULL;
		const char *sVersion = pName ? StringAt(pImage, pName->uName) : NULL;
		if(!sLibrary || !sVersion)
		{
			return false;
		}
		for(uint uLibrary = 0; uLibrary < pImage->uLibraries; uLibrary++)
		{
			ELFLIBRARY *pLibrary = &pImage->Libraries[uLibrary];
			if(strcmp(pLibrary->sName, sLibrary) == 0)
			{
				pLibrary->sVersion = sVersion;
				pLibrary->uIndex = pName->uIndex;
			}
		}
		if(!pNeeded->uNext)
		{
			break;
		}
		uAddress += pNeeded->uNext;
	}
	return true;
}

//Finds the tables in the memory. False if they are damaged.
static bool ReadTables(ELFIMAGE *pImage, const ELFSEGMENT *pSegment)
{
	const uint uEntries = (uint)(pSegment->uFileBytes / sizeof(ELFDYNAMIC));
	const ELFDYNAMIC *pEntries = (const ELFDYNAMIC *)PlaceOf(pImage, pSegment->uAddress, pSegment->uFileBytes);
	if(!pEntries)
	{
		return false;
	}
	DYNAMICVALUES Values;
	memset(&Values, 0, sizeof(Values));
	for(uint uEntry = 0; uEntry < uEntries && pEntries[uEntry].uType != ELFDYNAMIC_END; uEntry++)
	{
		AddValue(&Values, &pEntries[uEntry]);
	}

	pImage->sStrings = (const char *)PlaceOf(pImage, Values.uStrings, Values.uStringBytes);
	pImage->uStringBytes = (uint)Values.uStringBytes;
	const uint *pHash = (const uint *)PlaceOf(pImage, Values.uHash, 2 * sizeof(uint));
	if(!pImage->sStrings || !pImage->uStringBytes || pImage->sStrings[pImage->uStringBytes - 1] != '\0' || !pHash)
	{
		return false;
	}

	//The table for the names starts with how many buckets and symbols there are.
	pImage->uBuckets = pHash[0];
	pImage->uSymbols = pHash[1];
	pImage->pBuckets = pHash + 2;
	pImage->pChains = pImage->pBuckets + pImage->uBuckets;
	pImage->pSymbols = (const ELFSYMBOL *)PlaceOf(pImage, Values.uSymbols, (ui64)pImage->uSymbols * sizeof(ELFSYMBOL));
	pImage->pVersions = (const ushort *)PlaceOf(pImage, Values.uVersions, (ui64)pImage->uSymbols * sizeof(ushort));
	if(!PlaceOf(pImage, Values.uHash, (2 + (ui64)pImage->uBuckets + pImage->uSymbols) * sizeof(uint)) || !pImage->pSymbols
		|| (Values.uVersions && !pImage->pVersions))
	{
		return false;
	}
	pImage->pVersions = Values.uVersions ? pImage->pVersions : NULL; //The address 0 is in a library too.

	for(uint uTable = 0; uTable < 2; uTable++)
	{
		pImage->pRelocations[uTable] = (const ELFRELOCATION *)PlaceOf(pImage, Values.uRelocations[uTable], Values.uRelocationBytes[uTable]);
		pImage->uRelocations[uTable] = (uint)(Values.uRelocationBytes[uTable] / sizeof(ELFRELOCATION));
		if(pImage->uRelocations[uTable] && !pImage->pRelocations[uTable])
		{
			return false;
		}
	}

	for(uint uEntry = 0; uEntry < uEntries && pEntries[uEntry].uType != ELFDYNAMIC_END; uEntry++)
	{
		if(pEntries[uEntry].uType != ELFDYNAMIC_LIBRARY)
		{
			continue;
		}
		const char *sName = StringAt(pImage, pEntries[uEntry].uValue);
		if(!sName || !*sName || strlen(sName) >= LIBRARY_NAME_SIZE || pImage->uLibraries >= BINARY_MAX_LIBRARIES)
		{
			return false;
		}
		pImage->Libraries[pImage->uLibraries++].sName = sName;
	}
	return ReadOwnVersion(pImage, &Values) && ReadNeededVersions(pImage, &Values);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint ReadMemory(const ELFFILE *pFile, ELFIMAGE *pImage, bool bAll)
{
	if(!PlaceSegments(pFile, pImage))
	{
		return PROCESS_INVALID;
	}
	if(pFile->Header.uType == ELFTYPE_APPLICATION)
	{
		const ui64 uEntry = pFile->Header.uEntry - pImage->uBase;
		if(pImage->uBase != PROCESS_IMAGE_ADDRESS || uEntry >= pImage->uSharedBytes)
		{
			return PROCESS_INVALID;
		}
		pImage->uEntry = (uint)uEntry;
	}
	pImage->uPages = WholePages(bAll ? pImage->uMemoryBytes : pImage->uDataBytes);
	pImage->pMemory = (byte *)Mem->AllocPages(pImage->uPages, 0); //Zeroed.
	if(!pImage->pMemory)
	{
		return PROCESS_NO_MEMORY;
	}

	const ELFSEGMENT *pDynamic = NULL;
	for(uint uSegment = 0; uSegment < pFile->Header.uSegments; uSegment++)
	{
		const ELFSEGMENT *pSegment = &pFile->Segments[uSegment];
		if(pSegment->uType == ELFSEGMENT_DYNAMIC)
		{
			pDynamic = pSegment;
		}
		else if(pSegment->uType == ELFSEGMENT_LOAD && pSegment->uFileBytes > 0
			&& !LoadFiles::ReadAt(pFile->uHandle, pSegment->uOffset, pImage->pMemory + (pSegment->uAddress - pImage->uBase), (uint)pSegment->uFileBytes))
		{
			return PROCESS_FILE_ERROR;
		}
	}
	return (!pDynamic || ReadTables(pImage, pDynamic)) ? PROCESS_EXITED : PROCESS_INVALID; //Without one, it uses no libraries.
}

uint ReadElfImage(const ELFFILE *pFile, ELFIMAGE *pImage, bool bAll)
{
	memset(pImage, 0, sizeof(ELFIMAGE));
	const uint uResult = ReadMemory(pFile, pImage, bAll);
	if(uResult != PROCESS_EXITED)
	{
		FreeElfImage(pImage);
	}
	return uResult;
}

void FreeElfImage(ELFIMAGE *pImage)
{
	if(pImage->pMemory)
	{
		for(uint uPage = 0; uPage < pImage->uPages; uPage++)
		{
			Mem->Free(pImage->pMemory + (uPage * MEMORY_PAGE_SIZE));
		}
		pImage->pMemory = NULL;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The number of a name, as in every ELF file.
static uint HashName(const char *sName)
{
	uint uHash = 0;
	for(; *sName; sName++)
	{
		uHash = (uHash << 4) + (byte)*sName;
		const uint uHigh = uHash & 0xF0000000u;
		uHash = (uHash ^ (uHigh >> 24)) & ~uHigh;
	}
	return uHash;
}

//The place of a symbol that is in the file itself.
static bool GetOffset(const ELFIMAGE *pImage, const ELFSYMBOL *pSymbol, uint *pOffset)
{
	const ui64 uOffset = pSymbol->uAddress - pImage->uBase;
	*pOffset = (uint)uOffset;
	return pSymbol->uSection != ELFSECTION_NONE && pSymbol->uSection != ELFSECTION_ABSOLUTE && uOffset <= pImage->uMemoryBytes;
}

static bool FindByHash(const ELFIMAGE *pImage, const char *sName, uint uHash, uint *pOffset)
{
	uint uSymbol = pImage->uBuckets ? pImage->pBuckets[uHash % pImage->uBuckets] : 0;
	for(uint uStep = 0; uSymbol && uSymbol < pImage->uSymbols && uStep < pImage->uSymbols; uStep++) //A damaged table can go in a circle.
	{
		const ELFSYMBOL *pSymbol = &pImage->pSymbols[uSymbol];
		const char *sFound = StringAt(pImage, pSymbol->uName);
		if(sFound && strcmp(sFound, sName) == 0 && GetOffset(pImage, pSymbol, pOffset))
		{
			return true;
		}
		uSymbol = pImage->pChains[uSymbol];
	}
	return false;
}

bool FindElfSymbol(const ELFIMAGE *pImage, const char *sName, uint *pOffset)
{
	return FindByHash(pImage, sName, HashName(sName), pOffset);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The library that has a symbol. uLibraries if the file does not say it.
static uint LibraryOf(const ELFIMAGE *pImage, uint uSymbol)
{
	uint uLibrary = 0;
	while(uLibrary < pImage->uLibraries
		&& (!pImage->pVersions || !pImage->Libraries[uLibrary].sVersion || pImage->Libraries[uLibrary].uIndex != pImage->pVersions[uSymbol]))
	{
		uLibrary++;
	}
	return uLibrary;
}

//The address of a symbol for the process. See BindElfImage().
static bool FindAddress(const ELFIMAGE *pImage, uint uSymbol, uintptr_t uAddress, const ELFIMAGE *const *pLibraries, const uintptr_t *pAddresses,
	bool (*pFindOther)(const char *sName, uintptr_t *pAddress), uintptr_t *pFound, uint *pFailed)
{
	const ELFSYMBOL *pSymbol = &pImage->pSymbols[uSymbol];
	uint uOffset;
	*pFailed = pImage->uLibraries;
	if(pSymbol->uSection != ELFSECTION_NONE)
	{
		const bool bFound = GetOffset(pImage, pSymbol, &uOffset);
		*pFound = uAddress + uOffset;
		return bFound;
	}

	const char *sName = StringAt(pImage, pSymbol->uName);
	if(!sName)
	{
		return false;
	}
	const uint uHash = HashName(sName);
	const uint uOnly = LibraryOf(pImage, uSymbol);
	const bool bKnown = uOnly < pImage->uLibraries;
	for(uint uLibrary = bKnown ? uOnly : 0; uLibrary < (bKnown ? uOnly + 1 : pImage->uLibraries); uLibrary++)
	{
		if(FindByHash(pLibraries[uLibrary], sName, uHash, &uOffset))
		{
			*pFound = pAddresses[uLibrary] + uOffset;
			return true;
		}
	}
	if(pFindOther && pFindOther(sName, pFound))
	{
		return true;
	}
	*pFound = 0;
	*pFailed = uOnly;
	if((pSymbol->uInfo >> 4) == ELFBIND_WEAK)
	{
		return true;
	}
	Serial->Log("Not found: %s", sName);
	return false;
}

bool BindElfImage(ELFIMAGE *pImage, uintptr_t uAddress, const ELFIMAGE *const *pLibraries, const uintptr_t *pAddresses, uint *pFailed,
	bool (*pFindOther)(const char *sName, uintptr_t *pAddress))
{
	*pFailed = pImage->uLibraries;
	uint uLast = 0;				//The linker puts those with the same symbol together, so it is only looked for once.
	uintptr_t uFound = 0;
	for(uint uTable = 0; uTable < 2; uTable++)
	{
		for(uint uRelocation = 0; uRelocation < pImage->uRelocations[uTable]; uRelocation++)
		{
			const ELFRELOCATION *pRelocation = &pImage->pRelocations[uTable][uRelocation];
			ui64 *pPlace = (ui64 *)PlaceOf(pImage, pRelocation->uAddress, sizeof(ui64));
			if(!pPlace || ((const char *)(pPlace + 1) > pImage->sStrings && (const char *)pPlace < pImage->sStrings + pImage->uStringBytes))
			{
				return false; //The strings were checked, so they must stay as they are.
			}
			switch(pRelocation->uType)
			{
				case ELFRELOCATION_OWN:
					*pPlace = uAddress + (pRelocation->uAddend - pImage->uBase);
					break;

				case ELFRELOCATION_SYMBOL:
				case ELFRELOCATION_TABLE:
				case ELFRELOCATION_CALL:
					if(pRelocation->uSymbol != uLast)
					{
						if(pRelocation->uSymbol >= pImage->uSymbols
							|| !FindAddress(pImage, pRelocation->uSymbol, uAddress, pLibraries, pAddresses, pFindOther, &uFound, pFailed))
						{
							return false;
						}
						uLast = pRelocation->uSymbol;
					}
					*pPlace = uFound + pRelocation->uAddend;
					break;

				default:
					Serial->Log("The relocation %u is not possible.", pRelocation->uType);
					return false;
			}
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
