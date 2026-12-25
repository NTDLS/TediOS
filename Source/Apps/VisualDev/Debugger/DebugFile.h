////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DEBUGFILE_H_
#define _DEBUGFILE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What an application or a library says about its own source: the DWARF information that GCC writes with -g, versions 2 to 5, and the symbols and the
        .eh_frame that are also there without it. The format is described at https://dwarfstd.org.

    The information is a tree of entries ("DIE"), each with a tag (a function, a variable, a type ...) and attributes. Load() goes over it once, to find the
        functions, the types and the global variables. Everything else, like the variables of a function, is read when it is asked for.

    Addresses here are those of the file. A library is at another place in the memory: Base() is the difference, which the callers add and subtract.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../ApplicationBuilder/Source/Strings.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define DW_TAG_ARRAY			0x01
#define DW_TAG_CLASS			0x02
#define DW_TAG_ENUMERATION		0x04
#define DW_TAG_PARAMETER		0x05
#define DW_TAG_BLOCK			0x0B
#define DW_TAG_MEMBER			0x0D
#define DW_TAG_POINTER			0x0F
#define DW_TAG_REFERENCE		0x10
#define DW_TAG_UNIT				0x11
#define DW_TAG_STRUCTURE		0x13
#define DW_TAG_FUNCTIONTYPE		0x15
#define DW_TAG_TYPEDEF			0x16
#define DW_TAG_UNION			0x17
#define DW_TAG_BASECLASS		0x1C
#define DW_TAG_INLINED			0x1D
#define DW_TAG_MEMBERPOINTER	0x1F
#define DW_TAG_SUBRANGE			0x21
#define DW_TAG_BASETYPE			0x24
#define DW_TAG_CONST			0x26
#define DW_TAG_ENUMERATOR		0x28
#define DW_TAG_FUNCTION			0x2E
#define DW_TAG_VARIABLE			0x34
#define DW_TAG_VOLATILE			0x35
#define DW_TAG_RESTRICT			0x37
#define DW_TAG_NAMESPACE		0x39
#define DW_TAG_IMPORTEDMODULE	0x3A
#define DW_TAG_RVALUEREFERENCE	0x42
#define DW_TAG_ATOMIC			0x47

#define DW_AT_SIBLING			0x01
#define DW_AT_LOCATION			0x02
#define DW_AT_NAME				0x03
#define DW_AT_BYTESIZE			0x0B
#define DW_AT_LINEPROGRAM		0x10
#define DW_AT_LOWPC				0x11
#define DW_AT_HIGHPC			0x12
#define DW_AT_DIRECTORY			0x1B
#define DW_AT_CONSTVALUE		0x1C
#define DW_AT_UPPERBOUND		0x2F
#define DW_AT_ABSTRACTORIGIN	0x31
#define DW_AT_ARTIFICIAL		0x34
#define DW_AT_COUNT				0x37
#define DW_AT_MEMBERLOCATION	0x38
#define DW_AT_DECLARATIONFILE	0x3A
#define DW_AT_DECLARATION		0x3C
#define DW_AT_ENCODING			0x3E
#define DW_AT_FRAMEBASE			0x40
#define DW_AT_SPECIFICATION		0x47
#define DW_AT_TYPE				0x49
#define DW_AT_RANGES			0x55
#define DW_AT_CALLFILE			0x58
#define DW_AT_CALLLINE			0x59
#define DW_AT_BITSIZE			0x0D
#define DW_AT_BITOFFSET			0x0C
#define DW_AT_DATABITOFFSET		0x6B
#define DW_AT_STROFFSETSBASE	0x72
#define DW_AT_ADDRBASE			0x73
#define DW_AT_RNGLISTSBASE		0x74
#define DW_AT_LOCLISTSBASE		0x8C

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define REGISTER_RBP			6
#define REGISTER_RSP			7
#define REGISTER_ADDRESS		16		//rip
#define REGISTERS				33		//Those of DWARF: 16 general ones, rip, and the lower 64 bits of xmm0 to xmm15.

typedef struct _tag_Register_Set {
	ui64 uValue[REGISTERS];
	bool bKnown[REGISTERS];				//One of a caller can be lost.
} REGISTERSET;

//Whoever has the memory of the process.
class DebugMemory {
public:
	virtual ~DebugMemory(void) { }
	virtual uint ReadMemory(ui64 /*uAddress*/, void * /*pOut*/, uint /*uBytes*/) { return 0; }	//Returns how many bytes are there.
	bool ReadAddress(ui64 uAddress, ui64 *pOut) { return this->ReadMemory(uAddress, pOut, sizeof(*pOut)) == sizeof(*pOut); }
};

typedef struct _tag_Debug_Die {
	uint uOffset;						//Of the entry, in all of the information. 0 for none.
	uint uUnit;							//The source that it belongs to.
	uint uTag;							//DW_TAG_*
	bool bChildren;
	uint uShape;						//Which attributes it has.
	uint uData;							//Where they are,
	uint uNext;							//	and what comes after them: the first child, if it has any.
} DIE;

typedef struct _tag_Debug_Attribute {
	uint uForm;
	ui64 uNumber;						//Also an address, or the offset of another DIE.
	const byte *pBlock;					//An expression, or any bytes.
	uint uBytes;
	const char *sText;					//Never NULL.
} ATTRIBUTE;

//Where something is.
enum PLACEKIND {
	PLACE_NONE,							//Optimized away, or in a way that is not known here.
	PLACE_MEMORY,						//uNumber is the address.
	PLACE_REGISTER,						//uNumber is which one.
	PLACE_VALUE,						//It is uNumber,
	PLACE_BYTES							//	or these bytes.
};

typedef struct _tag_Debug_Place {
	PLACEKIND eKind;
	ui64 uNumber;
	const byte *pBytes;
	uint uBytes;
} PLACE;

//For the expressions that say where something is.
typedef struct _tag_Place_Context {
	DebugMemory *pMemory;
	const REGISTERSET *pRegisters;
	ui64 uCfa;							//The value of rsp before the call of the function, 0 if it is not known.
	const byte *pFrameBase;				//DW_AT_FRAMEBASE of the function.
	uint uFrameBaseBytes;
	const ui64 *pFirst;					//On the stack at the start, or NULL.
} PLACECONTEXT;

typedef struct _tag_Line_Info {
	uint uFile;							//See FilePath().
	uint uLine;							//0: this code belongs to no line.
	ui64 uStart;						//The code around the address that belongs to the same line.
	ui64 uEnd;
	bool bStart;						//A statement starts at the address.
	bool bSystem;						//In a header of the SDK, like one of the C++ library.
} LINEINFO;

typedef struct _tag_Debug_Function {
	ui64 uStart;
	ui64 uEnd;
	DIE Die;
} DEBUGFUNCTION;

//A type, a namespace, a global variable or the name of an enumeration.
typedef struct _tag_Debug_Name {
	String Name;						//"Shapes::Circle"
	uint uDie;
	uint uTag;
	uint uUnit;
} DEBUGNAME;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class DebugFile {
public:
	DebugFile(void);
	~DebugFile(void);

	bool Load(const char *sPath, ui64 uBase);	//False if it is no ELF file. It can be true without HasSource().
	bool HasSource(void) const { return this->Rows.Count() > 0; }
	ui64 Base(void) const { return this->uBase; }

	//Lines.
	uint FileCount(void) const { return this->Paths.Count(); }
	const char *FilePath(uint uFile) const { return this->Paths[uFile].Text(); }
	bool FindLine(ui64 uAddress, LINEINFO *pOut) const;
	//The same, but when the code of a function of the SDK was put into another function, the line is that of its call.
	bool FindOwnLine(ui64 uAddress, LINEINFO *pOut) const;
	bool IsSystemFile(uint uFile) const;		//A header of the SDK.
	bool IsFromSystem(const DIE &Function) const;	//It is declared in one.
	//Where a breakpoint on a line goes: more than one place for a template or an inline function. When the line has no code, *pLine becomes the next one that has.
	List<ui64> AddressesOf(const char *sPath, uint *pLine) const;
	ui64 SkipPrologue(ui64 uFunction) const;	//From the start of a function to its first statement, where the parameters are in their places.

	//Functions.
	const DEBUGFUNCTION *FindFunction(ui64 uAddress) const;		//NULL if there is no information about it.
	const DEBUGFUNCTION *FindFunction(const char *sName) const;
	String FunctionName(ui64 uAddress, uint *pOffset) const;	//Also from the symbols. Empty if there is none.
	bool IsLinkage(ui64 uAddress) const;		//A stub that jumps to a function of a library.

	//The tree.
	bool ReadDie(uint uOffset, DIE *pOut) const;
	bool FirstChild(const DIE &Parent, DIE *pOut) const;
	bool NextSibling(const DIE &Die, DIE *pOut) const;
	bool Get(const DIE &Die, uint uAttribute, ATTRIBUTE *pOut) const;
	bool Follow(const DIE &Die, uint uAttribute, DIE *pOut) const;	//To the one that the attribute refers to.
	bool GetNumber(const DIE &Die, uint uAttribute, ui64 *pOut) const;
	const char *NameOf(const DIE &Die) const;	//Empty if it has none. Also from the declaration that it belongs to.
	String FullName(const DIE &Die) const;		//With its namespace and class.
	String ScopeOf(uint uDie) const;			//"Shapes::" for what is in it, empty for what is in none.
	bool TypeOf(const DIE &Die, DIE *pOut) const;	//False for void.
	bool IsIn(const DIE &Die, ui64 uAddress) const;	//The address is in the code of this function or block.

	//Names, NULL if there is none. A type that is only declared in one source is defined in another one.
	const DEBUGNAME *FindType(const char *sName) const;
	const DEBUGNAME *FindGlobal(const char *sName, uint uUnit) const;	//One of this source goes first.

	bool FindPlace(const DIE &Variable, ui64 uAddress, const PLACECONTEXT *pContext, PLACE *pOut) const;	//At this address in the code.
	bool Evaluate(const byte *pCode, uint uBytes, const PLACECONTEXT *pContext, PLACE *pOut) const;

	//The registers of the caller of the function that is at pRegisters. bCall: the address is where a call returns to. *pCfa is the value of rsp before the call.
	bool Unwind(REGISTERSET *pRegisters, bool bCall, DebugMemory *pMemory, ui64 *pCfa) const;
	bool FindFrame(const REGISTERSET *pRegisters, bool bCall, DebugMemory *pMemory, ui64 *pCfa) const;	//Only *pCfa.

private:
	DebugFile(const DebugFile &);
	DebugFile &operator=(const DebugFile &);

	typedef struct _tag_Section_Data {
		byte *pData;		//NULL if there is none.
		uint uBytes;
		ui64 uAddress;
	} SECTIONDATA;

	enum SECTIONNAME { SECTION_INFO, SECTION_ABBREV, SECTION_LINE, SECTION_STR, SECTION_LINESTR, SECTION_STROFFSETS, SECTION_ADDR, SECTION_LOC, SECTION_LOCLISTS,
		SECTION_RANGES, SECTION_RNGLISTS, SECTION_FRAME, SECTION_SYMBOLS, SECTION_STRINGS, SECTION_COUNT };

	typedef struct _tag_Debug_Unit {
		uint uStart;
		uint uFirst;		//Its first DIE.
		uint uEnd;
		uint uVersion;
		uint uShapes;		//The first of its shapes.
		uint uShapeCount;
		ui64 uLow;
		uint uStrOffsets;
		uint uAddresses;
		uint uLocLists;
		uint uRngLists;
		uint uFiles;		//The first of its files in UnitFiles.
		uint uFileCount;
		bool b64;
	} DEBUGUNIT;

	typedef struct _tag_Debug_Shape { uint uCode; uint uTag; bool bChildren; uint uFirst; uint uCount; } DEBUGSHAPE;
	typedef struct _tag_Shape_Attribute { uint uName; uint uForm; si64 iValue; } SHAPEATTRIBUTE;
	typedef struct _tag_Shape_Table { uint uOffset; uint uFirst; uint uCount; } SHAPETABLE;
	typedef struct _tag_Line_Row { ui64 uAddress; uint uFile; uint uLine; bool bEnd; } LINEROW;
	typedef struct _tag_Debug_Scope { uint uStart; uint uEnd; int iParent; } DEBUGSCOPE;
	typedef struct _tag_Debug_Symbol { ui64 uAddress; ui64 uBytes; const char *sName; } DEBUGSYMBOL;
	typedef struct _tag_Debug_Frame { ui64 uStart; ui64 uEnd; uint uCode; uint uCodeEnd; uint uCommon; } DEBUGFRAME;
	typedef struct _tag_Address_Range { ui64 uStart; ui64 uEnd; } ADDRESSRANGE;
	typedef struct _tag_Frame_Rules FRAMERULES;

	bool ReadSections(const char *sPath);
	void ReadUnits(void);
	void ReadShapes(DEBUGUNIT *pUnit, uint uOffset);
	void ReadNames(uint uUnit);
	void ReadLines(uint uUnit, uint uOffset, const char *sDirectory);
	bool FindInlined(const DIE &Block, ui64 uAddress, DIE *pOut) const;
	bool FileOf(const DIE &Die, uint uAttribute, uint *pFile) const;
	void ReadSymbols(void);
	void ReadFrames(void);
	uint AddPath(const String &Directory, const char *sPath);
	void AddFunction(const DIE &Die);
	void ReadForm(class DebugReader *pReader, const DEBUGUNIT &Unit, uint uForm, si64 iValue, ATTRIBUTE *pOut) const;
	const char *TextAt(SECTIONNAME eSection, ui64 uOffset) const;
	ui64 AddressAt(const DEBUGUNIT &Unit, ui64 uIndex) const;
	List<ADDRESSRANGE> RangesOf(const DIE &Die) const;
	bool FindList(const DIE &Die, const ATTRIBUTE &List, ui64 uAddress, const byte **ppCode, uint *pBytes) const;
	uint UnitOf(uint uOffset) const;
	int ScopeAt(uint uOffset) const;
	int FindRow(ui64 uAddress) const;
	bool RunFrameCode(uint uCode, uint uEnd, ui64 uLocation, ui64 uAddress, const struct _tag_Frame_Common *pCommon, FRAMERULES *pRules, const FRAMERULES *pFirst) const;
	bool ReadCommon(uint uOffset, struct _tag_Frame_Common *pOut) const;
	bool UnwindWithFrames(REGISTERSET *pRegisters, ui64 uAddress, DebugMemory *pMemory, ui64 *pCfa) const;
	bool UnwindWithRbp(REGISTERSET *pRegisters, ui64 uAddress, bool bCall, DebugMemory *pMemory, ui64 *pCfa) const;

	ui64 uBase;
	SECTIONDATA Sections[SECTION_COUNT];
	ui64 uLinkageStart;
	ui64 uLinkageEnd;
	List<DEBUGUNIT> Units;
	List<DEBUGSHAPE> Shapes;
	List<SHAPEATTRIBUTE> ShapeAttributes;
	List<SHAPETABLE> ShapeTables;
	List<String> Paths;
	StringSet PathNumbers;
	List<uint> UnitFiles;			//Numbers of Paths, as each unit counts its files.
	List<LINEROW> Rows;				//By address.
	List<DEBUGFUNCTION> Functions;	//By address.
	List<DEBUGSCOPE> Scopes;		//By offset.
	List<DEBUGNAME> Types;
	List<DEBUGNAME> Globals;
	StringSet TypeNumbers;			//Only those that are complete.
	List<DEBUGSYMBOL> Symbols;		//By address.
	List<DEBUGFRAME> Frames;		//By address.
};

//"_ZN4Form7OnPaintEP7Painter" is "Form::OnPaint". The name itself if it is too difficult.
String ReadableName(const char *sSymbol);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
