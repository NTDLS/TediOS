////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _ELF_H_
#define _ELF_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The files of applications (.bxe), libraries (.BXL) and drivers (.bxd) are ordinary 64-bit ELF files for x86-64. This has the parts of that format that TediOS
        uses. The linker makes the files, with Source/Common/Application/link.ld, and Core/ElfImage.cpp of the kernel loads them.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Types.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Elf_Header {
	byte Magic[4];				//ELF_MAGIC
	byte uClass;				//ELF_CLASS_64
	byte uOrder;				//ELF_ORDER_LITTLE
	byte Ignored[10];
	ushort uType;				//ELFTYPE_*
	ushort uMachine;			//ELF_MACHINE_X64
	uint uVersion;
	ui64 uEntry;				//Of an application: void Entry(void). Must end with SYS_EXIT.
	ui64 uSegmentOffset;		//Where the array of ELFSEGMENT is in the file.
	ui64 uSectionOffset;		//Sections are only for the linker and for tools.
	uint uFlags;
	ushort uHeaderBytes;
	ushort uSegmentBytes;		//Of one ELFSEGMENT.
	ushort uSegments;
	ushort uSectionBytes;
	ushort uSections;
	ushort uSectionNames;
} ELFHEADER;

#define ELF_MAGIC			"\177ELF"
#define ELF_CLASS_64		2
#define ELF_ORDER_LITTLE	1
#define ELF_MACHINE_X64		62
#define ELFTYPE_APPLICATION	2		//At the address that the file has.
#define ELFTYPE_LIBRARY		3		//At any address.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Elf_Segment {
	uint uType;					//ELFSEGMENT_*
	uint uFlags;				//ELFFLAG_*
	ui64 uOffset;				//In the file.
	ui64 uAddress;
	ui64 uPhysicalAddress;
	ui64 uFileBytes;			//The rest of uMemoryBytes starts as zeros.
	ui64 uMemoryBytes;
	ui64 uAlignment;
} ELFSEGMENT;

#define ELFSEGMENT_LOAD		1		//A part of the memory.
#define ELFSEGMENT_DYNAMIC	2		//Where the array of ELFDYNAMIC is.
#define ELFSEGMENT_NOTE		4		//ELFNOTEs.
#define ELFFLAG_WRITE		2

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//After it come the name and the data, each filled up to a multiple of 4 bytes.
typedef struct _tag_Elf_Note {
	uint uNameBytes;			//Including the terminating null.
	uint uDataBytes;
	uint uType;
} ELFNOTE;

#define ELFNOTE_TEDIOS		"TediOS"
#define ELFNOTE_VERSION		1		//Of ELFNOTE_TEDIOS: SYSCALL_VERSION as a uint, see Application/Note.cpp.
#define ELFNOTE_DRIVER		2		//Of ELFNOTE_TEDIOS, only in drivers: which devices it is for, see DRIVERNOTE in Core/Driver.h of the kernel.
#define ELFNOTE_GNU			"GNU"
#define ELFNOTE_BUILD_ID	3		//Of ELFNOTE_GNU: files with the same number are the same.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Where to find what is needed to load the file. An address is as in ELFSEGMENT.
typedef struct _tag_Elf_Dynamic {
	ui64 uType;					//ELFDYNAMIC_*
	ui64 uValue;
} ELFDYNAMIC;

#define ELFDYNAMIC_END				0
#define ELFDYNAMIC_LIBRARY			1	//Uses this library: a place in the strings. One for each.
#define ELFDYNAMIC_CALL_BYTES		2
#define ELFDYNAMIC_HASH				4	//Address: finds symbols by their name.
#define ELFDYNAMIC_STRINGS			5	//Address.
#define ELFDYNAMIC_SYMBOLS			6	//Address of an array of ELFSYMBOL.
#define ELFDYNAMIC_RELOCATIONS		7	//Address of an array of ELFRELOCATION.
#define ELFDYNAMIC_RELOCATION_BYTES	8
#define ELFDYNAMIC_STRING_BYTES		10
#define ELFDYNAMIC_CALLS			23	//Address of more ELFRELOCATIONs.
#define ELFDYNAMIC_SYMBOL_VERSIONS	0x6FFFFFF0	//Address: a ushort for each symbol, ELFVERSIONNAME::uIndex.
#define ELFDYNAMIC_DEFINED			0x6FFFFFFC	//Address of the first ELFDEFINEDVERSION.
#define ELFDYNAMIC_DEFINED_COUNT	0x6FFFFFFD
#define ELFDYNAMIC_NEEDED			0x6FFFFFFE	//Address of the first ELFNEEDEDVERSIONS.
#define ELFDYNAMIC_NEEDED_COUNT		0x6FFFFFFF

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Elf_Symbol {
	uint uName;					//In the strings.
	byte uInfo;					//The upper 4 bits are ELFBIND_*.
	byte uOther;
	ushort uSection;			//ELFSECTION_NONE: it is in a library that the file uses.
	ui64 uAddress;
	ui64 uBytes;
} ELFSYMBOL;

#define ELFBIND_WEAK			2	//May be missing, its address is 0 then.
#define ELFSECTION_NONE			0
#define ELFSECTION_ABSOLUTE		0xFFF1	//Not an address, like the name of a version.

typedef struct _tag_Elf_Relocation {
	ui64 uAddress;				//The place that gets an address, 8 bytes.
	uint uType;					//ELFRELOCATION_*
	uint uSymbol;
	ui64 uAddend;				//Added to the address.
} ELFRELOCATION;

//Others are not possible in code that was compiled and linked for TediOS.
#define ELFRELOCATION_SYMBOL	1	//The address of the symbol, in data.
#define ELFRELOCATION_TABLE		6	//The same, in the table that code uses.
#define ELFRELOCATION_CALL		7	//The same, in the table for calls.
#define ELFRELOCATION_OWN		8	//An address in the file itself.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    A library has a version, like "FORMS_0123456789ABCDEF", which is another one after each change in its headers. A file that uses the library has the
        version that it was linked with. ApplicationBuilder gives the version to the linker, which does the rest. "readelf -V" displays them.
    All places are from the start of the structure itself.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Elf_Defined_Version {
	ushort uRevision;
	ushort uFlags;				//ELFVERSION_FILE: the name of the file, not a version.
	ushort uIndex;
	ushort uNames;
	uint uHash;
	uint uFirstName;			//The place of a uint, which is the name in the strings.
	uint uNext;					//The place of the next one.
} ELFDEFINEDVERSION;

#define ELFVERSION_FILE		1

//The versions that are used of one library.
typedef struct _tag_Elf_Needed_Versions {
	ushort uRevision;
	ushort uNames;
	uint uLibrary;				//In the strings, the same name as that of ELFDYNAMIC_LIBRARY.
	uint uFirstName;			//The place of the first ELFVERSIONNAME.
	uint uNext;					//The place of the next one.
} ELFNEEDEDVERSIONS;

typedef struct _tag_Elf_Version_Name {
	uint uHash;
	ushort uFlags;
	ushort uIndex;				//The symbols of this library have it, see ELFDYNAMIC_SYMBOL_VERSIONS.
	uint uName;					//In the strings.
	uint uNext;
} ELFVERSIONNAME;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
