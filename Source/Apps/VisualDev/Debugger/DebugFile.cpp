////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DEBUGFILE_CPP_
#define _DEBUGFILE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See DebugFile.h. The frames (.eh_frame) are in DebugFrames.cpp.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/ELF.h"
#include "../../ApplicationBuilder/Source/Files.h"

#include "DebugFile.h"
#include "DebugReader.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define DEVELOPMENT_INCLUDES	"Development\\Includes"	//The headers of the SDK.
#define MAX_SECTION_BYTES	0x20000000	//512 MB
#define MAX_DEPTH			256			//Of the tree.
#define MAX_REFERENCES		8			//From one DIE to the next, for a name.
#define SYMBOL_FUNCTION		2			//The lower 4 bits of ELFSYMBOL::uInfo.
#define SYMBOL_NOTYPE		0
#define SECTIONTYPE_NOBITS	8

typedef struct _tag_Elf_Section {
	uint uName;
	uint uType;
	ui64 uFlags;
	ui64 uAddress;
	ui64 uOffset;
	ui64 uBytes;
	uint uLink;
	uint uInfo;
	ui64 uAlignment;
	ui64 uEntryBytes;
} ELFSECTION;

//In the order of SECTIONNAME.
static const char * const gSectionNames[] = { ".debug_info", ".debug_abbrev", ".debug_line", ".debug_str", ".debug_line_str", ".debug_str_offsets", ".debug_addr",
	".debug_loc", ".debug_loclists", ".debug_ranges", ".debug_rnglists", ".eh_frame", ".symtab", ".strtab" };

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

DebugFile::DebugFile(void) : PathNumbers(true)
{
	this->uBase = 0;
	this->uLinkageStart = 0;
	this->uLinkageEnd = 0;
	memset(this->Sections, 0, sizeof(this->Sections));
}

DebugFile::~DebugFile(void)
{
	for(uint uSection = 0; uSection < SECTION_COUNT; uSection++)
	{
		if(this->Sections[uSection].pData) free(this->Sections[uSection].pData);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool ReadPart(File *pFile, ui64 uOffset, void *pOut, uint uBytes)
{
	return pFile->Seek(uOffset) && pFile->Read(pOut, uBytes) == uBytes;
}

bool DebugFile::ReadSections(const char *sPath)
{
	File Input;
	ELFHEADER Header;
	if(!Input.Open(sPath, FILE_READ) || !ReadPart(&Input, 0, &Header, sizeof(Header)) || memcmp(Header.Magic, (void *)ELF_MAGIC, sizeof(Header.Magic)) != 0
		|| Header.uClass != ELF_CLASS_64 || Header.uSectionBytes != sizeof(ELFSECTION) || Header.uSectionNames >= Header.uSections)
	{
		return false;
	}
	ELFSECTION *pSections = (ELFSECTION *)malloc(Header.uSections * sizeof(ELFSECTION));
	char *sNames = NULL;
	uint uNameBytes = 0;
	bool bOK = pSections && ReadPart(&Input, Header.uSectionOffset, pSections, Header.uSections * sizeof(ELFSECTION));
	if(bOK && pSections[Header.uSectionNames].uBytes < MAX_SECTION_BYTES)
	{
		uNameBytes = (uint)pSections[Header.uSectionNames].uBytes;
		sNames = (char *)calloc(1, uNameBytes + 1);
		bOK = sNames && ReadPart(&Input, pSections[Header.uSectionNames].uOffset, sNames, uNameBytes);
	}
	for(uint uIndex = 0; bOK && uIndex < Header.uSections; uIndex++)
	{
		const ELFSECTION *pSection = &pSections[uIndex];
		const char *sName = (pSection->uName < uNameBytes) ? sNames + pSection->uName : "";
		if(strncmp(sName, ".plt", 4) == 0) //Also .plt.got, which is next to it.
		{
			this->uLinkageStart = (this->uLinkageStart && this->uLinkageStart < pSection->uAddress) ? this->uLinkageStart : pSection->uAddress;
			const ui64 uEnd = pSection->uAddress + pSection->uBytes;
			this->uLinkageEnd = (this->uLinkageEnd > uEnd) ? this->uLinkageEnd : uEnd;
		}
		for(uint uSection = 0; uSection < SECTION_COUNT; uSection++)
		{
			SECTIONDATA *pData = &this->Sections[uSection];
			if(pData->pData || strcmp(sName, gSectionNames[uSection]) != 0 || pSection->uType == SECTIONTYPE_NOBITS || !pSection->uBytes
				|| pSection->uBytes > MAX_SECTION_BYTES)
			{
				continue;
			}
			pData->pData = (byte *)malloc((uint)pSection->uBytes);
			if(!pData->pData || !ReadPart(&Input, pSection->uOffset, pData->pData, (uint)pSection->uBytes))
			{
				bOK = false;
				break;
			}
			pData->uBytes = (uint)pSection->uBytes;
			pData->uAddress = pSection->uAddress;
		}
	}
	if(sNames) free(sNames);
	if(pSections) free(pSections);
	return bOK;
}

static int CompareRanges(ui64 uFirst, ui64 uSecond)
{
	return (uFirst < uSecond) ? -1 : (uFirst > uSecond) ? 1 : 0;
}

static int CompareFunctions(const DEBUGFUNCTION &First, const DEBUGFUNCTION &Second)
{
	return CompareRanges(First.uStart, Second.uStart);
}

bool DebugFile::Load(const char *sPath, ui64 uBase)
{
	this->uBase = uBase;
	if(!this->ReadSections(sPath))
	{
		return false;
	}
	this->ReadSymbols();
	this->ReadFrames();
	this->ReadUnits();
	this->Functions.Sort(CompareFunctions);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Symbols.

void DebugFile::ReadSymbols(void)
{
	const SECTIONDATA &Table = this->Sections[SECTION_SYMBOLS];
	struct Compare {
		static int Addresses(const DEBUGSYMBOL &First, const DEBUGSYMBOL &Second)
		{
			const int iAddress = CompareRanges(First.uAddress, Second.uAddress);
			return iAddress ? iAddress : CompareRanges(First.uBytes, Second.uBytes);
		}
	};
	for(uint uSymbol = 0; (uSymbol + 1) * sizeof(ELFSYMBOL) <= Table.uBytes; uSymbol++)
	{
		const ELFSYMBOL *pSymbol = (const ELFSYMBOL *)Table.pData + uSymbol;
		const uint uType = pSymbol->uInfo & 0x0F;
		const char *sName = this->TextAt(SECTION_STRINGS, pSymbol->uName);
		if((uType != SYMBOL_FUNCTION && uType != SYMBOL_NOTYPE) || pSymbol->uSection == ELFSECTION_NONE || pSymbol->uSection == ELFSECTION_ABSOLUTE || !*sName)
		{
			continue;
		}
		DEBUGSYMBOL Symbol;
		Symbol.uAddress = pSymbol->uAddress;
		Symbol.uBytes = pSymbol->uBytes;
		Symbol.sName = sName;
		this->Symbols.Add(Symbol);
	}
	this->Symbols.Sort(Compare::Addresses);
}

const char *DebugFile::TextAt(SECTIONNAME eSection, ui64 uOffset) const
{
	const SECTIONDATA &Texts = this->Sections[eSection];
	return (uOffset < Texts.uBytes && Texts.pData[Texts.uBytes - 1] == '\0') ? (const char *)Texts.pData + uOffset : "";
}

//One part of a name, like "4Form" or "I1AE" after it. Adds it to pOut. False if it is something else.
static bool AddNamePart(const char **psSymbol, String *pLast, String *pOut)
{
	const char *sText = *psSymbol;
	uint uLength = 0;
	while(isdigit(*sText))
	{
		uLength = uLength * 10 + (*sText++ - '0');
	}
	if(uLength)
	{
		if(strlen(sText) < uLength)
		{
			return false;
		}
		*pLast = String(sText, uLength);
		sText += uLength;
	}
	else if((sText[0] == 'C' || sText[0] == 'D') && isdigit(sText[1]) && !pLast->IsEmpty()) //Constructor and destructor.
	{
		if(sText[0] == 'D')
		{
			*pLast = String("~") + *pLast;
		}
		sText += 2;
	}
	else{
		static const char * const gOperators[] = { "nw", "new", "dl", "delete", "pl", "+", "mi", "-", "aS", "=", "pL", "+=", "eq", "==", "ne", "!=", "lt", "<",
			"gt", ">", "ix", "[]", "cl", "()", "ls", "<<", "rs", ">>", "pp", "++", "mm", "--", "pt", "->", NULL };
		uint uOperator = 0;
		while(gOperators[uOperator] && strncmp(sText, gOperators[uOperator], 2) != 0)
		{
			uOperator += 2;
		}
		if(!gOperators[uOperator])
		{
			return false;
		}
		*pLast = String("operator ") + gOperators[uOperator + 1];
		sText += 2;
	}
	if(!pOut->IsEmpty())
	{
		*pOut += "::";
	}
	*pOut += *pLast;
	*psSymbol = sText;
	return true;
}

String ReadableName(const char *sSymbol)
{
	const char *sText = sSymbol;
	if(strncmp(sText, "_Z", 2) != 0)
	{
		return String(sSymbol);
	}
	sText += (sText[2] == 'L') ? 3 : 2;
	String Name, Last;
	if(*sText != 'N')
	{
		return AddNamePart(&sText, &Last, &Name) ? Name : String(sSymbol);
	}
	sText++;
	while(*sText == 'K' || *sText == 'V')
	{
		sText++;
	}
	if(strncmp(sText, "St", 2) == 0)
	{
		Name = "std";
		sText += 2;
	}
	while(*sText && *sText != 'E')
	{
		if(*sText == 'L')
		{
			sText++;
		}
		if(!AddNamePart(&sText, &Last, &Name))
		{
			return String(sSymbol);
		}
	}
	return Name;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Units and the shapes of their DIEs.

void DebugFile::ReadShapes(DEBUGUNIT *pUnit, uint uOffset)
{
	for(uint uTable = 0; uTable < this->ShapeTables.Count(); uTable++)
	{
		if(this->ShapeTables[uTable].uOffset == uOffset)
		{
			pUnit->uShapes = this->ShapeTables[uTable].uFirst;
			pUnit->uShapeCount = this->ShapeTables[uTable].uCount;
			return;
		}
	}
	SHAPETABLE Table;
	Table.uOffset = uOffset;
	Table.uFirst = this->Shapes.Count();
	const SECTIONDATA &Data = this->Sections[SECTION_ABBREV];
	DebugReader Reader(Data.pData, Data.uBytes, uOffset);
	for(;;)
	{
		DEBUGSHAPE Shape;
		Shape.uCode = (uint)Reader.Unsigned();
		if(!Shape.uCode || !Reader.IsOK())
		{
			break;
		}
		Shape.uTag = (uint)Reader.Unsigned();
		Shape.bChildren = Reader.Number(1) != 0;
		Shape.uFirst = this->ShapeAttributes.Count();
		for(;;)
		{
			SHAPEATTRIBUTE Attribute;
			Attribute.uName = (uint)Reader.Unsigned();
			Attribute.uForm = (uint)Reader.Unsigned();
			Attribute.iValue = (Attribute.uForm == 0x21) ? Reader.SignedAny() : 0;
			if((!Attribute.uName && !Attribute.uForm) || !Reader.IsOK())
			{
				break;
			}
			this->ShapeAttributes.Add(Attribute);
		}
		Shape.uCount = this->ShapeAttributes.Count() - Shape.uFirst;
		this->Shapes.Add(Shape);
	}
	Table.uCount = this->Shapes.Count() - Table.uFirst;
	this->ShapeTables.Add(Table);
	pUnit->uShapes = Table.uFirst;
	pUnit->uShapeCount = Table.uCount;
}

void DebugFile::ReadUnits(void)
{
	const SECTIONDATA &Info = this->Sections[SECTION_INFO];
	DebugReader Reader(Info.pData, Info.uBytes);
	while(!Reader.AtEnd())
	{
		DEBUGUNIT Unit;
		memset(&Unit, 0, sizeof(Unit));
		Unit.uStart = Reader.Place();
		const ui64 uLength = Reader.Length(&Unit.b64);
		if(!Reader.IsOK() || uLength > Info.uBytes - Reader.Place())
		{
			break;
		}
		Unit.uEnd = Reader.Place() + (uint)uLength;
		Unit.uVersion = (uint)Reader.Number(2);
		uint uShapeOffset, uKind = 1;
		if(Unit.uVersion >= 5)
		{
			uKind = (uint)Reader.Number(1);
			Reader.Skip(1);
			uShapeOffset = (uint)Reader.Number(Unit.b64 ? 8 : 4);
		}
		else{
			uShapeOffset = (uint)Reader.Number(Unit.b64 ? 8 : 4);
			Reader.Skip(1);
		}
		Unit.uFirst = Reader.Place();
		Reader.Skip(Unit.uEnd - Unit.uFirst);
		if(Unit.uVersion < 2 || Unit.uVersion > 5 || uKind != 1)	//1 is an ordinary one.
		{
			continue;
		}
		this->ReadShapes(&Unit, uShapeOffset);
		const uint uUnit = this->Units.Count();
		this->Units.Add(Unit);

		DIE Top;
		if(!this->ReadDie(Unit.uFirst, &Top))
		{
			continue;
		}
		ui64 uValue;
		DEBUGUNIT *pUnit = &this->Units[uUnit];
		pUnit->uStrOffsets = this->GetNumber(Top, DW_AT_STROFFSETSBASE, &uValue) ? (uint)uValue : 8;
		pUnit->uAddresses = this->GetNumber(Top, DW_AT_ADDRBASE, &uValue) ? (uint)uValue : 8;
		pUnit->uLocLists = this->GetNumber(Top, DW_AT_LOCLISTSBASE, &uValue) ? (uint)uValue : 12;
		pUnit->uRngLists = this->GetNumber(Top, DW_AT_RNGLISTSBASE, &uValue) ? (uint)uValue : 12;
		pUnit->uLow = this->GetNumber(Top, DW_AT_LOWPC, &uValue) ? uValue : 0;
		this->ReadNames(uUnit);

		ATTRIBUTE Directory;
		const char *sDirectory = this->Get(Top, DW_AT_DIRECTORY, &Directory) ? Directory.sText : "";
		if(this->GetNumber(Top, DW_AT_LINEPROGRAM, &uValue))
		{
			this->ReadLines(uUnit, (uint)uValue, sDirectory);
		}
	}

	struct Compare {
		static int Rows(const LINEROW &First, const LINEROW &Second)
		{
			const int iAddress = CompareRanges(First.uAddress, Second.uAddress);
			return iAddress ? iAddress : (int)Second.bEnd - (int)First.bEnd; //The end of one function can be where the next one starts.
		}
	};
	this->Rows.Sort(Compare::Rows);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The tree.

ui64 DebugFile::AddressAt(const DEBUGUNIT &Unit, ui64 uIndex) const
{
	const SECTIONDATA &Data = this->Sections[SECTION_ADDR];
	DebugReader Reader(Data.pData, Data.uBytes, Unit.uAddresses + (uint)uIndex * 8);
	return Reader.Number(8);
}

//The value of an attribute. References to other DIEs become offsets in all of the information.
void DebugFile::ReadForm(DebugReader *pReader, const DEBUGUNIT &Unit, uint uForm, si64 iValue, ATTRIBUTE *pOut) const
{
	const uint uOffsetSize = Unit.b64 ? 8 : 4;
	pOut->uForm = uForm;
	pOut->uNumber = 0;
	pOut->pBlock = NULL;
	pOut->uBytes = 0;
	pOut->sText = "";
	ui64 uBlock = 0;
	bool bBlock = false;
	switch(uForm)
	{
		case 0x01: pOut->uNumber = pReader->Number(8); break;									//addr
		case 0x03: uBlock = pReader->Number(2); bBlock = true; break;							//block2
		case 0x04: uBlock = pReader->Number(4); bBlock = true; break;							//block4
		case 0x09: case 0x18: uBlock = pReader->Unsigned(); bBlock = true; break;				//block, exprloc
		case 0x0A: uBlock = pReader->Number(1); bBlock = true; break;							//block1
		case 0x1E: uBlock = 16; bBlock = true; break;											//data16
		case 0x0B: case 0x0C: pOut->uNumber = pReader->Number(1); break;						//data1, flag
		case 0x05: pOut->uNumber = pReader->Number(2); break;									//data2
		case 0x06: pOut->uNumber = pReader->Number(4); break;									//data4
		case 0x07: pOut->uNumber = pReader->Number(8); break;									//data8
		case 0x08: pOut->sText = pReader->Text(); break;										//string
		case 0x0D: pOut->uNumber = (ui64)pReader->SignedAny(); break;							//sdata
		case 0x0F: pOut->uNumber = pReader->Unsigned(); break;									//udata
		case 0x0E: pOut->sText = this->TextAt(SECTION_STR, pReader->Number(uOffsetSize)); break;		//strp
		case 0x1F: pOut->sText = this->TextAt(SECTION_LINESTR, pReader->Number(uOffsetSize)); break;	//line_strp
		case 0x10: pOut->uNumber = pReader->Number((Unit.uVersion == 2) ? 8 : uOffsetSize); break;		//ref_addr
		case 0x11: pOut->uNumber = Unit.uStart + pReader->Number(1); break;						//ref1
		case 0x12: pOut->uNumber = Unit.uStart + pReader->Number(2); break;						//ref2
		case 0x13: pOut->uNumber = Unit.uStart + pReader->Number(4); break;						//ref4
		case 0x14: pOut->uNumber = Unit.uStart + pReader->Number(8); break;						//ref8
		case 0x15: pOut->uNumber = Unit.uStart + pReader->Unsigned(); break;					//ref_udata
		case 0x20: pReader->Skip(8); break;														//ref_sig8
		case 0x17: pOut->uNumber = pReader->Number(uOffsetSize); break;							//sec_offset
		case 0x1C: case 0x1D: pReader->Skip(uOffsetSize); break;								//Of another file.
		case 0x19: pOut->uNumber = 1; break;													//flag_present
		case 0x21: pOut->uNumber = (ui64)iValue; break;											//implicit_const
		case 0x1B: pOut->uNumber = this->AddressAt(Unit, pReader->Unsigned()); break;			//addrx
		case 0x22: case 0x23: pOut->uNumber = pReader->Unsigned(); break;						//loclistx, rnglistx
		case 0x1A: case 0x25: case 0x26: case 0x27: case 0x28:									//strx, strx1 to strx4
		{
			const uint uIndex = (uint)((uForm == 0x1A) ? pReader->Unsigned() : pReader->Number(uForm - 0x24));
			const SECTIONDATA &Data = this->Sections[SECTION_STROFFSETS];
			DebugReader Offsets(Data.pData, Data.uBytes, Unit.uStrOffsets + uIndex * uOffsetSize);
			pOut->sText = this->TextAt(SECTION_STR, Offsets.Number(uOffsetSize));
			break;
		}
		case 0x29: case 0x2A: case 0x2B: case 0x2C:												//addrx1 to addrx4
			pOut->uNumber = this->AddressAt(Unit, pReader->Number(uForm - 0x28));
			break;
		case 0x16:																				//indirect
		{
			const uint uReal = (uint)pReader->Unsigned();
			this->ReadForm(pReader, Unit, (uReal == 0x16) ? 0 : uReal, 0, pOut);
			break;
		}
		default:
			pReader->Skip((ui64)-1); //Nothing after it makes sense.
			break;
	}
	if(bBlock)
	{
		pOut->pBlock = pReader->Here();
		pReader->Skip(uBlock);
		pOut->uBytes = pReader->IsOK() ? (uint)uBlock : 0;
	}
}

uint DebugFile::UnitOf(uint uOffset) const
{
	uint uLow = 0, uHigh = this->Units.Count();
	while(uLow + 1 < uHigh)
	{
		const uint uMiddle = (uLow + uHigh) / 2;
		if(this->Units[uMiddle].uStart <= uOffset)
		{
			uLow = uMiddle;
		}
		else{
			uHigh = uMiddle;
		}
	}
	return uLow;
}

//False at the end of the children, where *pOut has uTag 0 and uNext, and if there is none.
bool DebugFile::ReadDie(uint uOffset, DIE *pOut) const
{
	memset(pOut, 0, sizeof(*pOut));
	const uint uUnit = this->UnitOf(uOffset);
	if(uUnit >= this->Units.Count() || uOffset < this->Units[uUnit].uFirst || uOffset >= this->Units[uUnit].uEnd)
	{
		return false;
	}
	const DEBUGUNIT &Unit = this->Units[uUnit];
	DebugReader Reader(this->Sections[SECTION_INFO].pData, Unit.uEnd, uOffset);
	const uint uCode = (uint)Reader.Unsigned();
	pOut->uOffset = uOffset;
	pOut->uUnit = uUnit;
	pOut->uNext = Reader.Place();
	if(!uCode)
	{
		return false;
	}
	//The codes are 1, 2, 3 ... from GCC.
	uint uShape = Unit.uShapes + uCode - 1;
	if(uCode > Unit.uShapeCount || this->Shapes[uShape].uCode != uCode)
	{
		for(uShape = Unit.uShapes; uShape < Unit.uShapes + Unit.uShapeCount && this->Shapes[uShape].uCode != uCode; uShape++);
		if(uShape == Unit.uShapes + Unit.uShapeCount)
		{
			pOut->uNext = Unit.uEnd;
			return false;
		}
	}
	const DEBUGSHAPE &Shape = this->Shapes[uShape];
	pOut->uTag = Shape.uTag;
	pOut->bChildren = Shape.bChildren;
	pOut->uShape = uShape;
	pOut->uData = Reader.Place();
	ATTRIBUTE Ignored;
	for(uint uAttribute = 0; uAttribute < Shape.uCount; uAttribute++)
	{
		const SHAPEATTRIBUTE &Attribute = this->ShapeAttributes[Shape.uFirst + uAttribute];
		this->ReadForm(&Reader, Unit, Attribute.uForm, Attribute.iValue, &Ignored);
	}
	pOut->uNext = Reader.IsOK() ? Reader.Place() : Unit.uEnd;
	return Reader.IsOK();
}

bool DebugFile::Get(const DIE &Die, uint uAttribute, ATTRIBUTE *pOut) const
{
	if(!Die.uTag)
	{
		return false;
	}
	const DEBUGUNIT &Unit = this->Units[Die.uUnit];
	const DEBUGSHAPE &Shape = this->Shapes[Die.uShape];
	DebugReader Reader(this->Sections[SECTION_INFO].pData, Unit.uEnd, Die.uData);
	for(uint uIndex = 0; uIndex < Shape.uCount; uIndex++)
	{
		const SHAPEATTRIBUTE &Attribute = this->ShapeAttributes[Shape.uFirst + uIndex];
		this->ReadForm(&Reader, Unit, Attribute.uForm, Attribute.iValue, pOut);
		if(Attribute.uName == uAttribute)
		{
			return Reader.IsOK();
		}
	}
	return false;
}

bool DebugFile::GetNumber(const DIE &Die, uint uAttribute, ui64 *pOut) const
{
	ATTRIBUTE Attribute;
	if(!this->Get(Die, uAttribute, &Attribute) || Attribute.pBlock)
	{
		return false;
	}
	*pOut = Attribute.uNumber;
	return true;
}

bool DebugFile::Follow(const DIE &Die, uint uAttribute, DIE *pOut) const
{
	ui64 uOffset;
	return this->GetNumber(Die, uAttribute, &uOffset) && uOffset && uOffset <= 0xFFFFFFFFu && this->ReadDie((uint)uOffset, pOut);
}

bool DebugFile::FirstChild(const DIE &Parent, DIE *pOut) const
{
	return Parent.bChildren && this->ReadDie(Parent.uNext, pOut);
}

bool DebugFile::NextSibling(const DIE &Die, DIE *pOut) const
{
	if(!Die.bChildren)
	{
		return this->ReadDie(Die.uNext, pOut);
	}
	ui64 uSibling;
	if(this->GetNumber(Die, DW_AT_SIBLING, &uSibling) && uSibling > Die.uOffset)
	{
		return this->ReadDie((uint)uSibling, pOut);
	}
	//Over all that is in it.
	uint uDepth = 1;
	uint uOffset = Die.uNext;
	const uint uEnd = this->Units[Die.uUnit].uEnd;
	while(uDepth && uOffset < uEnd)
	{
		DIE Inside;
		const bool bEntry = this->ReadDie(uOffset, &Inside);
		uDepth += bEntry ? (Inside.bChildren ? 1 : 0) : -1;
		uOffset = Inside.uNext;
	}
	return this->ReadDie(uOffset, pOut);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Names.

const char *DebugFile::NameOf(const DIE &Die) const
{
	DIE Current = Die;
	for(uint uReference = 0; uReference < MAX_REFERENCES; uReference++)
	{
		ATTRIBUTE Name;
		if(this->Get(Current, DW_AT_NAME, &Name))
		{
			return Name.sText;
		}
		DIE Next;
		if(!this->Follow(Current, DW_AT_SPECIFICATION, &Next) && !this->Follow(Current, DW_AT_ABSTRACTORIGIN, &Next))
		{
			break;
		}
		Current = Next;
	}
	return "";
}

//The innermost scope that has this DIE in it, -1 if there is none.
int DebugFile::ScopeAt(uint uOffset) const
{
	int iLow = -1, iHigh = (int)this->Scopes.Count();
	while(iLow + 1 < iHigh)
	{
		const int iMiddle = (iLow + iHigh) / 2;
		if(this->Scopes[iMiddle].uStart < uOffset)
		{
			iLow = iMiddle;
		}
		else{
			iHigh = iMiddle;
		}
	}
	while(iLow >= 0 && this->Scopes[iLow].uEnd <= uOffset)
	{
		iLow = this->Scopes[iLow].iParent;
	}
	return iLow;
}

String DebugFile::ScopeOf(uint uDie) const
{
	const int iScope = this->ScopeAt(uDie);
	if(iScope < 0)
	{
		return String();
	}
	DIE Scope;
	(void)this->ReadDie(this->Scopes[iScope].uStart, &Scope);
	const char *sName = this->NameOf(Scope);
	const String Outer = this->ScopeOf(Scope.uOffset);
	return *sName ? Outer + sName + "::" : Outer;	//What is in a namespace without a name is used without one.
}

String DebugFile::FullName(const DIE &Die) const
{
	DIE Current = Die;
	DIE Next;
	for(uint uReference = 0; uReference < MAX_REFERENCES; uReference++)
	{
		if(!this->Follow(Current, DW_AT_SPECIFICATION, &Next) && !this->Follow(Current, DW_AT_ABSTRACTORIGIN, &Next))
		{
			break;
		}
		Current = Next;
	}
	const char *sName = this->NameOf(Current);
	return *sName ? this->ScopeOf(Current.uOffset) + sName : String();
}

bool DebugFile::TypeOf(const DIE &Die, DIE *pOut) const
{
	if(this->Follow(Die, DW_AT_TYPE, pOut))
	{
		return true;
	}
	DIE Next;
	return (this->Follow(Die, DW_AT_SPECIFICATION, &Next) || this->Follow(Die, DW_AT_ABSTRACTORIGIN, &Next)) && this->TypeOf(Next, pOut);
}

void DebugFile::AddFunction(const DIE &Die)
{
	const List<ADDRESSRANGE> Ranges = this->RangesOf(Die);
	for(uint uRange = 0; uRange < Ranges.Count(); uRange++)
	{
		if(Ranges[uRange].uStart || this->uBase) //The linker has left it out if it is at 0.
		{
			DEBUGFUNCTION Function;
			Function.uStart = Ranges[uRange].uStart;
			Function.uEnd = Ranges[uRange].uEnd;
			Function.Die = Die;
			this->Functions.Add(Function);
		}
	}
}

//Collects the functions, types and global variables of a unit.
void DebugFile::ReadNames(uint uUnit)
{
	const uint uEnd = this->Units[uUnit].uEnd;
	int iScopes[MAX_DEPTH];		//The scope that the DIEs of each level are in.
	bool bNewScope[MAX_DEPTH];	//It ends with the level.
	uint uDepth = 0;
	iScopes[0] = -1;
	bNewScope[0] = false;
	uint uOffset = this->Units[uUnit].uFirst;
	while(uOffset < uEnd)
	{
		DIE Die;
		if(!this->ReadDie(uOffset, &Die))
		{
			if(!uDepth || Die.uNext <= uOffset)
			{
				return;
			}
			if(bNewScope[uDepth])
			{
				this->Scopes[iScopes[uDepth]].uEnd = Die.uNext;
			}
			uDepth--;
			uOffset = Die.uNext;
			continue;
		}
		uOffset = Die.uNext;

		bool bEnter = Die.uTag == DW_TAG_UNIT;
		bool bScope = false;
		bool bKeepType = false;
		bool bKeepGlobal = false;
		switch(Die.uTag)
		{
			case DW_TAG_CLASS: case DW_TAG_STRUCTURE: case DW_TAG_UNION: case DW_TAG_NAMESPACE:
				bEnter = bScope = true;
				bKeepType = Die.uTag != DW_TAG_NAMESPACE;
				break;
			case DW_TAG_ENUMERATION:
				bEnter = bKeepType = true;
				break;
			case DW_TAG_TYPEDEF: case DW_TAG_BASETYPE:
				bKeepType = true;
				break;
			case DW_TAG_ENUMERATOR:
				bKeepGlobal = true;
				break;
			case DW_TAG_VARIABLE:
			{
				ATTRIBUTE Ignored;
				bKeepGlobal = this->Get(Die, DW_AT_LOCATION, &Ignored) || this->Get(Die, DW_AT_CONSTVALUE, &Ignored);
				break;
			}
			case DW_TAG_FUNCTION:
				this->AddFunction(Die);
				break;
		}
		if(bKeepType || bKeepGlobal)
		{
			DEBUGNAME Name;
			Name.Name = this->NameOf(Die);
			if(!Name.Name.IsEmpty())
			{
				//The scopes that are not complete yet have no end, but this DIE is in all of those of its level.
				DIE Declaration;
				if(Die.uTag == DW_TAG_VARIABLE && this->Follow(Die, DW_AT_SPECIFICATION, &Declaration))
				{
					Name.Name = this->FullName(Die);
				}
				else{
					for(int iScope = iScopes[uDepth]; iScope >= 0; iScope = this->Scopes[iScope].iParent)
					{
						DIE Scope;
						(void)this->ReadDie(this->Scopes[iScope].uStart, &Scope);
						const char *sScope = this->NameOf(Scope);
						Name.Name = *sScope ? String(sScope) + "::" + Name.Name : Name.Name;
					}
				}
				Name.uDie = Die.uOffset;
				Name.uTag = Die.uTag;
				Name.uUnit = uUnit;
				if(bKeepGlobal)
				{
					this->Globals.Add(Name);
				}
				else{
					ui64 uDeclaration;
					if(!this->GetNumber(Die, DW_AT_DECLARATION, &uDeclaration) && this->TypeNumbers.Add(Name.Name.Text(), this->Types.Count()))
					{
						this->Types.Add(Name);
					}
				}
			}
		}
		if(!Die.bChildren)
		{
			continue;
		}
		if(!bEnter || uDepth + 1 >= MAX_DEPTH)
		{
			DIE Next;
			(void)this->NextSibling(Die, &Next);
			uOffset = Next.uOffset ? Next.uOffset : uEnd;
			continue;
		}
		uDepth++;
		iScopes[uDepth] = iScopes[uDepth - 1];
		bNewScope[uDepth] = bScope;
		if(bScope)
		{
			DEBUGSCOPE Scope;
			Scope.uStart = Die.uOffset;
			Scope.uEnd = uEnd;
			Scope.iParent = iScopes[uDepth - 1];
			iScopes[uDepth] = (int)this->Scopes.Count();
			this->Scopes.Add(Scope);
		}
	}
}

const DEBUGNAME *DebugFile::FindType(const char *sName) const
{
	const uint *pNumber = this->TypeNumbers.Find(sName);
	return pNumber ? &this->Types[*pNumber] : NULL;
}

const DEBUGNAME *DebugFile::FindGlobal(const char *sName, uint uUnit) const
{
	const DEBUGNAME *pFound = NULL;
	for(uint uGlobal = 0; uGlobal < this->Globals.Count(); uGlobal++)
	{
		const DEBUGNAME *pGlobal = &this->Globals[uGlobal];
		if((!pFound || pGlobal->uUnit == uUnit) && pGlobal->Name.Is(sName))
		{
			pFound = pGlobal;
			if(pGlobal->uUnit == uUnit)
			{
				break;
			}
		}
	}
	return pFound;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Functions.

List<DebugFile::ADDRESSRANGE> DebugFile::RangesOf(const DIE &Die) const
{
	List<ADDRESSRANGE> Ranges;
	ADDRESSRANGE Range;
	ATTRIBUTE Low, High, Place;
	if(this->Get(Die, DW_AT_LOWPC, &Low) && this->Get(Die, DW_AT_HIGHPC, &High))
	{
		Range.uStart = Low.uNumber;
		Range.uEnd = (High.uForm == 0x01) ? High.uNumber : Low.uNumber + High.uNumber;	//An address, or how many bytes.
		if(Range.uEnd > Range.uStart)
		{
			Ranges.Add(Range);
		}
		return Ranges;
	}
	if(!this->Get(Die, DW_AT_RANGES, &Place))
	{
		return Ranges;
	}
	const DEBUGUNIT &Unit = this->Units[Die.uUnit];
	ui64 uFrom = Unit.uLow;
	if(Unit.uVersion < 5)
	{
		const SECTIONDATA &Data = this->Sections[SECTION_RANGES];
		DebugReader Reader(Data.pData, Data.uBytes, (uint)Place.uNumber);
		while(Reader.IsOK())
		{
			Range.uStart = Reader.Number(8);
			Range.uEnd = Reader.Number(8);
			if(!Range.uStart && !Range.uEnd)
			{
				break;
			}
			if(Range.uStart == ~(ui64)0)
			{
				uFrom = Range.uEnd;
				continue;
			}
			Range.uStart += uFrom;
			Range.uEnd += uFrom;
			Ranges.Add(Range);
		}
		return Ranges;
	}
	const SECTIONDATA &Data = this->Sections[SECTION_RNGLISTS];
	uint uStart = (uint)Place.uNumber;
	if(Place.uForm == 0x23)
	{
		const uint uSize = Unit.b64 ? 8 : 4;
		DebugReader Offsets(Data.pData, Data.uBytes, Unit.uRngLists + (uint)Place.uNumber * uSize);
		uStart = Unit.uRngLists + (uint)Offsets.Number(uSize);
	}
	DebugReader Reader(Data.pData, Data.uBytes, uStart);
	for(;;)
	{
		const uint uKind = (uint)Reader.Number(1);
		if(!uKind || uKind > 7 || !Reader.IsOK())
		{
			return Ranges;
		}
		bool bRange = true;
		switch(uKind)
		{
			case 1: uFrom = this->AddressAt(Unit, Reader.Unsigned()); bRange = false; break;
			case 2: Range.uStart = this->AddressAt(Unit, Reader.Unsigned()); Range.uEnd = this->AddressAt(Unit, Reader.Unsigned()); break;
			case 3: Range.uStart = this->AddressAt(Unit, Reader.Unsigned()); Range.uEnd = Range.uStart + Reader.Unsigned(); break;
			case 4: Range.uStart = uFrom + Reader.Unsigned(); Range.uEnd = uFrom + Reader.Unsigned(); break;
			case 5: uFrom = Reader.Number(8); bRange = false; break;
			case 6: Range.uStart = Reader.Number(8); Range.uEnd = Reader.Number(8); break;
			default: Range.uStart = Reader.Number(8); Range.uEnd = Range.uStart + Reader.Unsigned(); break;
		}
		if(bRange && Range.uEnd > Range.uStart)
		{
			Ranges.Add(Range);
		}
	}
}

bool DebugFile::IsIn(const DIE &Die, ui64 uAddress) const
{
	const List<ADDRESSRANGE> Ranges = this->RangesOf(Die);
	for(uint uRange = 0; uRange < Ranges.Count(); uRange++)
	{
		if(uAddress >= Ranges[uRange].uStart && uAddress < Ranges[uRange].uEnd)
		{
			return true;
		}
	}
	return false;
}

//The last one of a sorted list that starts at or before the address, -1 if there is none.
template <class T> static int FindLast(const List<T> &Items, ui64 uAddress, ui64 T::*pStart)
{
	int iLow = -1, iHigh = (int)Items.Count();
	while(iLow + 1 < iHigh)
	{
		const int iMiddle = (iLow + iHigh) / 2;
		if(Items[iMiddle].*pStart <= uAddress)
		{
			iLow = iMiddle;
		}
		else{
			iHigh = iMiddle;
		}
	}
	return iLow;
}

const DEBUGFUNCTION *DebugFile::FindFunction(ui64 uAddress) const
{
	const int iFunction = FindLast(this->Functions, uAddress, &DEBUGFUNCTION::uStart);
	return (iFunction >= 0 && uAddress < this->Functions[iFunction].uEnd) ? &this->Functions[iFunction] : NULL;
}

const DEBUGFUNCTION *DebugFile::FindFunction(const char *sName) const
{
	for(uint uFunction = 0; uFunction < this->Functions.Count(); uFunction++)
	{
		if(strcmp(this->NameOf(this->Functions[uFunction].Die), sName) == 0 && this->FullName(this->Functions[uFunction].Die).Is(sName))
		{
			return &this->Functions[uFunction];
		}
	}
	return NULL;
}

String DebugFile::FunctionName(ui64 uAddress, uint *pOffset) const
{
	const DEBUGFUNCTION *pFunction = this->FindFunction(uAddress);
	if(pFunction)
	{
		const String Name = this->FullName(pFunction->Die);
		if(!Name.IsEmpty())
		{
			*pOffset = (uint)(uAddress - pFunction->uStart);
			return Name;
		}
	}
	const int iSymbol = FindLast(this->Symbols, uAddress, &DEBUGSYMBOL::uAddress);
	if(iSymbol < 0)
	{
		return String();
	}
	const DEBUGSYMBOL &Symbol = this->Symbols[iSymbol];
	if(Symbol.uBytes && uAddress >= Symbol.uAddress + Symbol.uBytes)
	{
		return String();
	}
	*pOffset = (uint)(uAddress - Symbol.uAddress);
	return ReadableName(Symbol.sName);
}

bool DebugFile::IsLinkage(ui64 uAddress) const
{
	return uAddress >= this->uLinkageStart && uAddress < this->uLinkageEnd;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Lines.

uint DebugFile::AddPath(const String &Directory, const char *sPath)
{
	String Path;
	if(Directory.Length() + strlen(sPath) + 2 < APPLICATION_MAX_PATH)
	{
		char sText[APPLICATION_MAX_PATH];
		const bool bComplete = (sPath[0] && sPath[1] == ':') || Directory.IsEmpty();
		snprintf(sText, sizeof(sText), "%s%s%s", bComplete ? "" : Directory.Text(), bComplete ? "" : "\\", sPath);
		for(char *pChar = sText; *pChar; pChar++)
		{
			*pChar = (*pChar == '/') ? '\\' : *pChar;
		}
		char sFull[APPLICATION_MAX_PATH];
		Path = (sText[0] && sText[1] == ':' && ::FullPath(sText, sFull)) ? sFull : sText;
	}
	const uint *pNumber = this->PathNumbers.Find(Path.Text());
	if(pNumber)
	{
		return *pNumber;
	}
	this->PathNumbers.Add(Path.Text(), this->Paths.Count());
	this->Paths.Add(Path);
	return this->Paths.Count() - 1;
}

//Executes the line program of a unit: each row that it makes says where the code of a line starts.
void DebugFile::ReadLines(uint uUnit, uint uOffset, const char *sDirectory)
{
	const SECTIONDATA &Data = this->Sections[SECTION_LINE];
	DEBUGUNIT Unit;	//For ReadForm().
	memset(&Unit, 0, sizeof(Unit));
	DebugReader Header(Data.pData, Data.uBytes, uOffset);
	const ui64 uLength = Header.Length(&Unit.b64);
	if(!Header.IsOK() || uLength > Data.uBytes - Header.Place())
	{
		return;
	}
	const uint uEnd = Header.Place() + (uint)uLength;
	DebugReader Reader(Data.pData, uEnd, Header.Place());
	Unit.uVersion = (uint)Reader.Number(2);
	if(Unit.uVersion < 2 || Unit.uVersion > 5)
	{
		return;
	}
	if(Unit.uVersion >= 5)
	{
		Reader.Skip(2);
	}
	const ui64 uHeader = Reader.Number(Unit.b64 ? 8 : 4);
	const uint uProgram = Reader.Place() + (uint)uHeader;
	const uint uInstruction = (uint)Reader.Number(1);
	Reader.Skip((Unit.uVersion >= 4) ? 1 : 0);
	const bool bDefault = Reader.Number(1) != 0;
	const int iLineBase = (int)Reader.Signed(1);
	const uint uLineRange = (uint)Reader.Number(1);
	const uint uFirstSpecial = (uint)Reader.Number(1);
	byte uOperands[256];
	memset(uOperands, 0, sizeof(uOperands));
	for(uint uCode = 1; uCode < uFirstSpecial; uCode++)
	{
		uOperands[uCode] = (byte)Reader.Number(1);
	}
	if(!uLineRange)
	{
		return;
	}

	List<String> Directories;
	List<uint> Files;
	if(Unit.uVersion >= 5)
	{
		//The names of the directories and of the files are tables, and each says what is in its columns.
		for(uint uTable = 0; uTable < 2; uTable++)
		{
			uint uKinds[16], uForms[16];
			const uint uColumns = (uint)Reader.Number(1);
			if(uColumns > 16)
			{
				return;
			}
			for(uint uColumn = 0; uColumn < uColumns; uColumn++)
			{
				uKinds[uColumn] = (uint)Reader.Unsigned();
				uForms[uColumn] = (uint)Reader.Unsigned();
			}
			const ui64 uCount = Reader.Unsigned();
			for(ui64 uEntry = 0; uEntry < uCount && Reader.IsOK(); uEntry++)
			{
				const char *sPath = "";
				uint uDirectory = 0;
				for(uint uColumn = 0; uColumn < uColumns; uColumn++)
				{
					ATTRIBUTE Value;
					this->ReadForm(&Reader, Unit, uForms[uColumn], 0, &Value);
					sPath = (uKinds[uColumn] == 1) ? Value.sText : sPath;
					uDirectory = (uKinds[uColumn] == 2) ? (uint)Value.uNumber : uDirectory;
				}
				if(uTable == 0)
				{
					Directories.Add((!Directories.Count() || sPath[1] == ':') ? String(sPath) : Directories[0] + "\\" + sPath);
				}
				else{
					Files.Add(this->AddPath((uDirectory < Directories.Count()) ? Directories[uDirectory] : String(sDirectory), sPath));
				}
			}
		}
	}
	else{
		Directories.Add(String(sDirectory));
		Files.Add(this->AddPath(String(), ""));	//They are counted from 1.
		for(const char *sPath = Reader.Text(); *sPath; sPath = Reader.Text())
		{
			Directories.Add((sPath[1] == ':') ? String(sPath) : Directories[0] + "\\" + sPath);
		}
		for(const char *sPath = Reader.Text(); *sPath; sPath = Reader.Text())
		{
			const uint uDirectory = (uint)Reader.Unsigned();
			(void)Reader.Unsigned();
			(void)Reader.Unsigned();
			Files.Add(this->AddPath((uDirectory < Directories.Count()) ? Directories[uDirectory] : Directories[0], sPath));
		}
	}

	this->Units[uUnit].uFiles = this->UnitFiles.Count();
	this->Units[uUnit].uFileCount = Files.Count();
	this->UnitFiles.Add(Files);

	DebugReader Program(Data.pData, uEnd, uProgram);
	LINEROW Row;
	uint uFile = 1;
	uint uLine = 1;
	ui64 uAddress = 0;
	bool bStatement = bDefault;
	uint uFirstRow = this->Rows.Count();	//Of this part of the code.
	bool bLeftOut = false;					//By the linker: it is at 0.
	bool bFirst = true;
	while(!Program.AtEnd() && Program.IsOK())
	{
		const uint uCode = (uint)Program.Number(1);
		bool bAdd = false;
		bool bEnd = false;
		if(uCode >= uFirstSpecial)
		{
			uAddress += (ui64)((uCode - uFirstSpecial) / uLineRange) * uInstruction;
			uLine += iLineBase + (int)((uCode - uFirstSpecial) % uLineRange);
			bAdd = true;
		}
		else if(uCode == 0)
		{
			const ui64 uBytes = Program.Unsigned();
			const uint uNext = Program.Place() + (uint)uBytes;
			switch(uBytes ? (uint)Program.Number(1) : 0)
			{
				case 1: bAdd = bEnd = true; break;
				case 2: uAddress = Program.Number(8); break;
			}
			if(uNext > Program.Place())
			{
				Program.Skip(uNext - Program.Place());
			}
		}
		else{
			switch(uCode)
			{
				case 1: bAdd = true; break;
				case 2: uAddress += Program.Unsigned() * uInstruction; break;
				case 3: uLine += (int)Program.SignedAny(); break;
				case 4: uFile = (uint)Program.Unsigned(); break;
				case 6: bStatement = !bStatement; break;
				case 8: uAddress += (ui64)((255 - uFirstSpecial) / uLineRange) * uInstruction; break;
				case 9: uAddress += Program.Number(2); break;
				default:
					for(uint uOperand = 0; uOperand < uOperands[uCode]; uOperand++)
					{
						(void)Program.Unsigned();
					}
					break;
			}
		}
		if(!bAdd)
		{
			continue;
		}
		bLeftOut = bFirst ? (uAddress == 0 && !this->uBase) : bLeftOut;
		bFirst = false;
		if(!bLeftOut && (bEnd || bStatement))	//The others are in the middle of what comes before them.
		{
			Row.uAddress = uAddress;
			Row.uFile = (uFile < Files.Count()) ? Files[uFile] : this->AddPath(String(), "");
			Row.uLine = uLine;
			Row.bEnd = bEnd;
			if(this->Rows.Count() > uFirstRow && !bEnd && this->Rows[this->Rows.Count() - 1].uAddress == uAddress)
			{
				this->Rows[this->Rows.Count() - 1] = Row;
			}
			else{
				this->Rows.Add(Row);
			}
		}
		if(bEnd)
		{
			uFile = 1;
			uLine = 1;
			uAddress = 0;
			bStatement = bDefault;
			bFirst = true;
			uFirstRow = this->Rows.Count();
		}
	}
}

//The row that an address belongs to, -1 if there is none.
int DebugFile::FindRow(ui64 uAddress) const
{
	const int iRow = FindLast(this->Rows, uAddress, &LINEROW::uAddress);
	return (iRow >= 0 && !this->Rows[iRow].bEnd) ? iRow : -1;
}

bool DebugFile::FindLine(ui64 uAddress, LINEINFO *pOut) const
{
	const int iRow = this->FindRow(uAddress);
	if(iRow < 0)
	{
		return false;
	}
	const LINEROW &Row = this->Rows[iRow];
	pOut->uFile = Row.uFile;
	pOut->uLine = Row.uLine;
	pOut->bStart = Row.uAddress == uAddress;
	pOut->bSystem = this->IsSystemFile(Row.uFile);
	int iFirst = iRow;
	while(iFirst > 0 && !this->Rows[iFirst - 1].bEnd && this->Rows[iFirst - 1].uLine == Row.uLine && this->Rows[iFirst - 1].uFile == Row.uFile)
	{
		iFirst--;
	}
	uint uLast = iRow + 1;
	while(uLast < this->Rows.Count() && !this->Rows[uLast].bEnd && this->Rows[uLast].uLine == Row.uLine && this->Rows[uLast].uFile == Row.uFile)
	{
		uLast++;
	}
	pOut->uStart = this->Rows[iFirst].uAddress;
	pOut->uEnd = (uLast < this->Rows.Count()) ? this->Rows[uLast].uAddress : Row.uAddress + 1;
	//Two functions on one line are not one piece of code.
	const DEBUGFUNCTION *pFunction = this->FindFunction(uAddress);
	if(pFunction)
	{
		pOut->uStart = (pOut->uStart < pFunction->uStart) ? pFunction->uStart : pOut->uStart;
		pOut->uEnd = (pOut->uEnd > pFunction->uEnd) ? pFunction->uEnd : pOut->uEnd;
	}
	return true;
}

bool DebugFile::IsSystemFile(uint uFile) const
{
	return InStrI("\\" DEVELOPMENT_INCLUDES "\\", this->Paths[uFile].Text()) >= 0;
}

//The file of an attribute that has the number of one.
bool DebugFile::FileOf(const DIE &Die, uint uAttribute, uint *pFile) const
{
	ui64 uNumber;
	const DEBUGUNIT &Unit = this->Units[Die.uUnit];
	if(!this->GetNumber(Die, uAttribute, &uNumber) || uNumber >= Unit.uFileCount)
	{
		return false;
	}
	*pFile = this->UnitFiles[Unit.uFiles + (uint)uNumber];
	return true;
}

bool DebugFile::IsFromSystem(const DIE &Function) const
{
	DIE Current = Function;
	for(uint uReference = 0; uReference < MAX_REFERENCES; uReference++)
	{
		uint uFile;
		if(this->FileOf(Current, DW_AT_DECLARATIONFILE, &uFile))
		{
			return this->IsSystemFile(uFile);
		}
		DIE Next;
		if(!this->Follow(Current, DW_AT_SPECIFICATION, &Next) && !this->Follow(Current, DW_AT_ABSTRACTORIGIN, &Next))
		{
			break;
		}
		Current = Next;
	}
	return false;
}

//The outermost function that was put into this one, and that has the address.
bool DebugFile::FindInlined(const DIE &Block, ui64 uAddress, DIE *pOut) const
{
	DIE Die;
	for(bool bMore = this->FirstChild(Block, &Die); bMore; bMore = this->NextSibling(Die, &Die))
	{
		if(Die.uTag == DW_TAG_INLINED && this->IsIn(Die, uAddress))
		{
			*pOut = Die;
			return true;
		}
		if(Die.uTag == DW_TAG_BLOCK && this->FindInlined(Die, uAddress, pOut))
		{
			return true;
		}
	}
	return false;
}

bool DebugFile::FindOwnLine(ui64 uAddress, LINEINFO *pOut) const
{
	if(!this->FindLine(uAddress, pOut))
	{
		return false;
	}
	if(!pOut->bSystem)
	{
		return true;
	}
	const DEBUGFUNCTION *pFunction = this->FindFunction(uAddress);
	DIE Inside;
	for(bool bMore = pFunction && this->FindInlined(pFunction->Die, uAddress, &Inside); bMore; bMore = this->FindInlined(Inside, uAddress, &Inside))
	{
		uint uFile;
		ui64 uLine;
		//The innermost call that is not in the SDK.
		if(this->FileOf(Inside, DW_AT_CALLFILE, &uFile) && this->GetNumber(Inside, DW_AT_CALLLINE, &uLine) && !this->IsSystemFile(uFile))
		{
			pOut->uFile = uFile;
			pOut->uLine = (uint)uLine;
			pOut->bStart = false;
			pOut->bSystem = false;
		}
	}
	return true;
}

ui64 DebugFile::SkipPrologue(ui64 uFunction) const
{
	const int iRow = this->FindRow(uFunction);
	const DEBUGFUNCTION *pFunction = this->FindFunction(uFunction);
	if(iRow < 0 || !pFunction)
	{
		return uFunction;
	}
	for(uint uNext = iRow + 1; uNext < this->Rows.Count() && !this->Rows[uNext].bEnd && this->Rows[uNext].uAddress < pFunction->uEnd; uNext++)
	{
		if(this->Rows[uNext].uAddress > uFunction)
		{
			return this->Rows[uNext].uAddress;
		}
	}
	return uFunction;
}

List<ui64> DebugFile::AddressesOf(const char *sPath, uint *pLine) const
{
	List<ui64> Addresses;
	const uint *pFile = this->PathNumbers.Find(sPath);
	if(!pFile)
	{
		return Addresses;
	}
	uint uBest = 0;
	for(uint uRow = 0; uRow < this->Rows.Count(); uRow++)
	{
		const LINEROW &Row = this->Rows[uRow];
		if(Row.uFile == *pFile && !Row.bEnd && Row.uLine >= *pLine && (!uBest || Row.uLine < uBest))
		{
			uBest = Row.uLine;
		}
	}
	if(!uBest)
	{
		return Addresses;
	}
	*pLine = uBest;
	//The first code of the line in each function. The rows are sorted by address, so the functions come one after another.
	ui64 uFunctionEnd = 0;
	for(uint uRow = 0; uRow < this->Rows.Count(); uRow++)
	{
		const LINEROW &Row = this->Rows[uRow];
		if(Row.uFile != *pFile || Row.bEnd || Row.uLine != uBest || Row.uAddress < uFunctionEnd)
		{
			continue;
		}
		const DEBUGFUNCTION *pFunction = this->FindFunction(Row.uAddress);
		const ui64 uAddress = (pFunction && pFunction->uStart == Row.uAddress) ? this->SkipPrologue(Row.uAddress) : Row.uAddress;
		uFunctionEnd = pFunction ? pFunction->uEnd : Row.uAddress + 1;
		Addresses.Add(uAddress);
		if(!pFunction)
		{
			break; //Assembly: only the first one.
		}
	}
	return Addresses;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
