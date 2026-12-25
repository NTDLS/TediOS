////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _ELFFILE_CPP_
#define _ELFFILE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See ElfFile.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"

#include "ElfFile.h"
#include "Files.h"

#define SECTION_SYMBOLS	2

typedef struct _tag_Elf_Header {
	byte Magic[16];
	ushort uType;
	ushort uMachine;
	uint uVersion;
	ui64 uEntry;
	ui64 uSegments;
	ui64 uSections;			//Where the first one is.
	uint uFlags;
	ushort uHeaderSize;
	ushort uSegmentSize;
	ushort uSegmentCount;
	ushort uSectionSize;
	ushort uSectionCount;
	ushort uNameSection;	//The one with the names of all.
} ELFHEADER;

typedef struct _tag_Elf_Section {
	uint uName;
	uint uType;
	ui64 uFlags;
	ui64 uAddress;
	ui64 uOffset;
	ui64 uSize;
	uint uLink;				//Of the symbols: the section with their names.
	uint uInfo;
	ui64 uAlignment;
	ui64 uItemSize;
} ELFSECTION;

typedef struct _tag_Elf_Symbol {
	uint uName;
	byte uInfo;				//The upper 4 bits are 0 for one that only this file uses.
	byte uOther;
	ushort uSection;		//0 when it is in another file.
	ui64 uValue;
	ui64 uSize;
} ELFSYMBOL;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ElfFile::ElfFile(const String &Path)
	: Path(Path)
{
	this->pData = Files::ReadAll(Path, &this->uBytes);
	if(this->uBytes < sizeof(ELFHEADER) || strncmp((const char *)this->pData, "\177ELF\002", 5) != 0)
	{
		FailBuild("This is not a 64-bit ELF file: %s", Path.Text());
	}
	this->uSections = ((const ELFHEADER *)this->pData)->uSectionCount;
}

ElfFile::~ElfFile(void)
{
	free(this->pData);
}

const byte *ElfFile::At(ui64 uOffset, ui64 uBytes)
{
	if(uOffset > this->uBytes || uBytes > this->uBytes - uOffset)
	{
		FailBuild("This file is damaged: %s", this->Path.Text());
	}
	return this->pData + uOffset;
}

//There is a null after the file, see Files::ReadAll().
const char *ElfFile::TextAt(ui64 uOffset)
{
	return (const char *)this->At(uOffset, 0);
}

const ELFSECTION *ElfFile::Section(uint uIndex)
{
	return (const ELFSECTION *)this->At(((const ELFHEADER *)this->pData)->uSections + (ui64)uIndex * sizeof(ELFSECTION), sizeof(ELFSECTION));
}

bool ElfFile::HasSection(const char *sName)
{
	const ELFSECTION *pNames = this->Section(((const ELFHEADER *)this->pData)->uNameSection);
	for(uint uSection = 0; uSection < this->uSections; uSection++)
	{
		const ELFSECTION *pSection = this->Section(uSection);
		if(pSection->uSize && strcmp(this->TextAt(pNames->uOffset + pSection->uName), sName) == 0)
		{
			return true;
		}
	}
	return false;
}

void ElfFile::GetSymbols(bool bDefined, StringSet *pNames)
{
	for(uint uSection = 0; uSection < this->uSections; uSection++)
	{
		const ELFSECTION *pSection = this->Section(uSection);
		if(pSection->uType != SECTION_SYMBOLS)
		{
			continue;
		}
		const ui64 uTexts = this->Section(pSection->uLink)->uOffset;
		const ELFSYMBOL *pSymbols = (const ELFSYMBOL *)this->At(pSection->uOffset, pSection->uSize);
		const uint uCount = (uint)(pSection->uSize / sizeof(ELFSYMBOL));
		for(uint uSymbol = 0; uSymbol < uCount; uSymbol++)
		{
			if((pSymbols[uSymbol].uInfo >> 4) != 0 && (pSymbols[uSymbol].uSection != 0) == bDefined)
			{
				pNames->Add(this->TextAt(uTexts + pSymbols[uSymbol].uName));
			}
		}
		return;
	}
	FailBuild("There are no symbols in %s", this->Path.Text());
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
