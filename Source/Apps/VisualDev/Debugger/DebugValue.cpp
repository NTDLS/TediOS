////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DEBUGVALUE_CPP_
#define _DEBUGVALUE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Types and values. See DebugValue.h. The expressions are in DebugExpression.cpp.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"

#include "DebugValue.h"
#include "DebugReader.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_TYPE_STEPS		32			//Of typedefs and const, one after another.
#define MAX_CHILDREN		1000
#define MAX_TEXT			200			//Characters of a text that are displayed.
#define MAX_SUMMARY			120			//Characters for the members of a class.
#define MAX_SUMMARY_ITEMS	10
#define MAX_BASES			16

#define ENCODING_BOOL		0x02
#define ENCODING_FLOAT		0x04
#define ENCODING_SIGNED		0x05
#define ENCODING_CHAR		0x06		//Signed
#define ENCODING_UNSIGNED	0x07
#define ENCODING_UCHAR		0x08
#define ENCODING_UTF		0x10

typedef struct _tag_Basic_Type {
	const char *sName;
	TYPEKIND eKind;
	uint uBytes;
} BASICTYPE;

static const BASICTYPE gBasicTypes[] = {
	{ "void", TYPE_VOID, 0 }, { "bool", TYPE_BOOL, 1 }, { "char", TYPE_CHAR, 1 }, { "signed char", TYPE_CHAR, 1 }, { "unsigned char", TYPE_CHAR, 1 },
	{ "short", TYPE_SIGNED, 2 }, { "unsigned short", TYPE_UNSIGNED, 2 }, { "int", TYPE_SIGNED, 4 }, { "unsigned int", TYPE_UNSIGNED, 4 },
	{ "long", TYPE_SIGNED, 8 }, { "unsigned long", TYPE_UNSIGNED, 8 }, { "long long", TYPE_SIGNED, 8 }, { "unsigned long long", TYPE_UNSIGNED, 8 },
	{ "float", TYPE_FLOAT, 4 }, { "double", TYPE_FLOAT, 8 }, { NULL, TYPE_VOID, 0 }
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ValueReader::ValueReader(DebugProcess *pProcess, const STACKFRAME *pFrame)
{
	this->pProcess = pProcess;
	this->pFrame = pFrame;
	this->pFile = pFrame->pFile ? pFrame->pFile : pProcess->FileCount() ? pProcess->FileAtIndex(0) : NULL;
	this->uCodeAddress = pFrame->uAddress - (this->pFile ? this->pFile->Base() : 0) - (pFrame->bCall ? 1 : 0);
	this->sNext = "";
	this->bChange = false;
	this->uNesting = 0;
}

bool ValueReader::Fail(const char *sFormat, ...)
{
	if(this->Error.IsEmpty())
	{
		char sText[300];
		va_list args;
		va_start(args, sFormat);
		vsnprintf(sText, sizeof(sText), sFormat, args);
		va_end(args);
		this->Error = sText;
	}
	return false;
}

static void ClearValue(DEBUGVALUE *pValue)
{
	pValue->Name = "";
	pValue->Expression = "";
	pValue->Error = "";
	memset(&pValue->Type, 0, sizeof(pValue->Type));
	pValue->TypeName = "";
	pValue->bMemory = false;
	pValue->uAddress = 0;
	pValue->uRegister = REGISTERS;
	memset(pValue->Data, 0, sizeof(pValue->Data));
	pValue->uBitOffset = 0;
	pValue->uBits = 0;
	pValue->bHex = false;
	pValue->bStatement = false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Types.

DEBUGTYPE ValueReader::Basic(const char *sName)
{
	DEBUGTYPE Type;
	memset(&Type, 0, sizeof(Type));
	for(uint uBasic = 0; gBasicTypes[uBasic].sName; uBasic++)
	{
		if(strcmp(gBasicTypes[uBasic].sName, sName) == 0)
		{
			Type.uBasic = uBasic;
		}
	}
	return Type;
}

DEBUGTYPE ValueReader::PointerTo(const DEBUGTYPE &Type)
{
	DEBUGTYPE Pointer = Type;
	Pointer.uArray = 0;		//To its first thing, for an array of these.
	Pointer.uPointers++;
	return Pointer;
}

//DW_AT_TYPE of a variable, a member or another type. Without it, it is void.
bool ValueReader::TypeOfDie(const DebugFile *pFile, const DIE &Die, DEBUGTYPE *pOut)
{
	*pOut = Basic("void");
	if(pFile->TypeOf(Die, &pOut->Die))
	{
		pOut->pFile = pFile;
	}
	return true;
}

bool ValueReader::FindType(const char *sName, DEBUGTYPE *pOut)
{
	for(uint uFile = 0; uFile <= this->pProcess->FileCount(); uFile++)
	{
		const DebugFile *pFile = uFile ? this->pProcess->FileAtIndex(uFile - 1) : this->pFile;	//Its own goes first.
		const DEBUGNAME *pName = pFile ? pFile->FindType(sName) : NULL;
		if(pName)
		{
			memset(pOut, 0, sizeof(*pOut));
			pOut->pFile = pFile;
			return pFile->ReadDie(pName->uDie, &pOut->Die);
		}
	}
	return false;
}

bool ValueReader::Resolve(DEBUGTYPE *pType)
{
	if(pType->uArray || pType->uPointers)
	{
		return true;
	}
	for(uint uStep = 0; uStep < MAX_TYPE_STEPS; uStep++)
	{
		if(!pType->pFile)
		{
			return true;
		}
		switch(pType->Die.uTag)
		{
			case DW_TAG_TYPEDEF: case DW_TAG_CONST: case DW_TAG_VOLATILE: case DW_TAG_RESTRICT: case DW_TAG_ATOMIC:
			{
				const DebugFile *pFile = pType->pFile;
				const DIE Die = pType->Die;
				(void)this->TypeOfDie(pFile, Die, pType);
				break;
			}
			case DW_TAG_CLASS: case DW_TAG_STRUCTURE: case DW_TAG_UNION: case DW_TAG_ENUMERATION:
			{
				ui64 uDeclaration;
				if(pType->pFile->GetNumber(pType->Die, DW_AT_DECLARATION, &uDeclaration) && uDeclaration)
				{
					(void)this->FindType(pType->pFile->FullName(pType->Die).Text(), pType);
				}
				return true;
			}
			default:
				return true;
		}
	}
	return false;
}

TYPEKIND ValueReader::KindOf(const DEBUGTYPE &Type)
{
	DEBUGTYPE Real = Type;
	if(!this->Resolve(&Real))
	{
		return TYPE_OTHER;
	}
	if(Real.uArray)
	{
		return TYPE_ARRAY;
	}
	if(Real.uPointers)
	{
		return TYPE_POINTER;
	}
	if(!Real.pFile)
	{
		return gBasicTypes[Real.uBasic].eKind;
	}
	switch(Real.Die.uTag)
	{
		case DW_TAG_POINTER: return TYPE_POINTER;
		case DW_TAG_REFERENCE: case DW_TAG_RVALUEREFERENCE: return TYPE_REFERENCE;
		case DW_TAG_ARRAY: return TYPE_ARRAY;
		case DW_TAG_CLASS: case DW_TAG_STRUCTURE: case DW_TAG_UNION: return TYPE_CLASS;
		case DW_TAG_ENUMERATION: return TYPE_ENUM;
		case DW_TAG_FUNCTIONTYPE: case DW_TAG_FUNCTION: return TYPE_FUNCTION;
		case DW_TAG_BASETYPE:
		{
			ui64 uEncoding = 0;
			(void)Real.pFile->GetNumber(Real.Die, DW_AT_ENCODING, &uEncoding);
			switch(uEncoding)
			{
				case ENCODING_BOOL: return TYPE_BOOL;
				case ENCODING_FLOAT: return TYPE_FLOAT;
				case ENCODING_SIGNED: return TYPE_SIGNED;
				case ENCODING_UNSIGNED: return TYPE_UNSIGNED;
				case ENCODING_CHAR: case ENCODING_UCHAR: return TYPE_CHAR;
				case ENCODING_UTF: return TYPE_UNSIGNED;
			}
			return TYPE_OTHER;
		}
	}
	return TYPE_OTHER;
}

//How many things an array has, of all its dimensions but only the first of them here. 0 if it is not known.
ui64 ValueReader::CountOf(const DEBUGTYPE &Type)
{
	DEBUGTYPE Real = Type;
	(void)this->Resolve(&Real);
	if(Real.uArray)
	{
		return Real.uArray;
	}
	DIE Range;
	if(Real.uPointers || !Real.pFile || Real.Die.uTag != DW_TAG_ARRAY || !Real.pFile->FirstChild(Real.Die, &Range))
	{
		return 0;
	}
	//TargetOf() counts the dimensions that are gone in uBasic.
	for(uint uDimension = 0; uDimension < Real.uBasic; uDimension++)
	{
		if(!Real.pFile->NextSibling(Range, &Range))
		{
			return 0;
		}
	}
	ui64 uValue;
	if(Real.pFile->GetNumber(Range, DW_AT_COUNT, &uValue))
	{
		return uValue;
	}
	return (Real.pFile->GetNumber(Range, DW_AT_UPPERBOUND, &uValue) && uValue < 0x7FFFFFFF) ? uValue + 1 : 0;
}

bool ValueReader::TargetOf(const DEBUGTYPE &Type, DEBUGTYPE *pOut)
{
	*pOut = Type;
	(void)this->Resolve(pOut);
	if(pOut->uArray)
	{
		pOut->uArray = 0;
	}
	else if(pOut->uPointers)
	{
		pOut->uPointers--;
	}
	else if(!pOut->pFile)
	{
		return false;
	}
	else if(pOut->Die.uTag == DW_TAG_ARRAY)
	{
		//"int a[2][3]" is one array with two dimensions here.
		DIE Range;
		bool bMore = pOut->pFile->FirstChild(pOut->Die, &Range);
		for(uint uDimension = 0; bMore && uDimension <= pOut->uBasic; uDimension++)
		{
			bMore = pOut->pFile->NextSibling(Range, &Range);
		}
		if(bMore && Range.uTag == DW_TAG_SUBRANGE)
		{
			pOut->uBasic++;
			return true;
		}
		const DIE Array = pOut->Die;
		(void)this->TypeOfDie(pOut->pFile, Array, pOut);
	}
	else{
		const DIE Pointer = pOut->Die;
		(void)this->TypeOfDie(pOut->pFile, Pointer, pOut);
	}
	return this->KindOf(*pOut) != TYPE_VOID;
}

ui64 ValueReader::SizeOf(const DEBUGTYPE &Type)
{
	DEBUGTYPE Real = Type;
	(void)this->Resolve(&Real);
	DEBUGTYPE Target;
	switch(this->KindOf(Real))
	{
		case TYPE_ARRAY:
			return this->TargetOf(Real, &Target) ? this->CountOf(Real) * this->SizeOf(Target) : 0;
		case TYPE_POINTER: case TYPE_REFERENCE:
			return 8;
		default:
		{
			if(!Real.pFile)
			{
				return gBasicTypes[Real.uBasic].uBytes;
			}
			ui64 uBytes = 0;
			(void)Real.pFile->GetNumber(Real.Die, DW_AT_BYTESIZE, &uBytes);
			return uBytes;
		}
	}
}

String ValueReader::NameOf(const DEBUGTYPE &Type)
{
	if(this->uNesting > MAX_TYPE_STEPS)
	{
		return String("...");
	}
	this->uNesting++;
	String Name;
	DEBUGTYPE Inner = Type;
	if(Type.uArray)
	{
		char sCount[40];
		snprintf(sCount, sizeof(sCount), " [%llu]", Type.uArray);
		Inner.uArray = 0;
		Name = this->NameOf(Inner) + sCount;
	}
	else if(Type.uPointers)
	{
		Inner.uPointers--;
		Name = this->NameOf(Inner);
		Name += (Name.Last() == '*') ? "*" : " *";
	}
	else if(!Type.pFile)
	{
		Name = gBasicTypes[Type.uBasic].sName;
	}
	else{
		const DebugFile *pFile = Type.pFile;
		switch(Type.Die.uTag)
		{
			case DW_TAG_POINTER: case DW_TAG_REFERENCE: case DW_TAG_RVALUEREFERENCE:
			{
				(void)this->TypeOfDie(pFile, Type.Die, &Inner);
				const char *sMark = (Type.Die.uTag == DW_TAG_POINTER) ? "*" : (Type.Die.uTag == DW_TAG_REFERENCE) ? "&" : "&&";
				if(Inner.pFile && Inner.Die.uTag == DW_TAG_FUNCTIONTYPE)
				{
					//"void (int)" becomes "void (*)(int)".
					const String Function = this->NameOf(Inner);
					const int iParameters = IndexOf(Function.Text(), '(');
					Name = (iParameters >= 0) ? Function.Start(iParameters) + "(" + sMark + ")" + Function.From(iParameters) : Function + sMark;
					break;
				}
				Name = this->NameOf(Inner);
				Name += (Name.Last() == '*') ? "" : " ";
				Name += sMark;
				break;
			}
			case DW_TAG_CONST: case DW_TAG_VOLATILE:
			{
				(void)this->TypeOfDie(pFile, Type.Die, &Inner);
				const char *sWord = (Type.Die.uTag == DW_TAG_CONST) ? "const" : "volatile";
				const bool bPointer = this->KindOf(Inner) == TYPE_POINTER && Inner.pFile && Inner.Die.uTag == DW_TAG_POINTER;
				Name = bPointer ? this->NameOf(Inner) + sWord : String(sWord) + " " + this->NameOf(Inner);
				break;
			}
			case DW_TAG_RESTRICT: case DW_TAG_ATOMIC:
				(void)this->TypeOfDie(pFile, Type.Die, &Inner);
				Name = this->NameOf(Inner);
				break;
			case DW_TAG_ARRAY:
			{
				String Dimensions;
				Inner = Type;
				while(Inner.pFile && !Inner.uPointers && Inner.Die.uTag == DW_TAG_ARRAY && Inner.Die.uOffset == Type.Die.uOffset)
				{
					char sCount[40];
					const ui64 uCount = this->CountOf(Inner);
					snprintf(sCount, sizeof(sCount), uCount ? "[%llu]" : "[]", uCount);
					Dimensions += sCount;
					(void)this->TargetOf(Inner, &Inner);
				}
				Name = this->NameOf(Inner) + " " + Dimensions;
				break;
			}
			case DW_TAG_FUNCTIONTYPE:
			{
				(void)this->TypeOfDie(pFile, Type.Die, &Inner);
				Name = this->NameOf(Inner) + " (";
				DIE Parameter;
				bool bFirst = true;
				for(bool bMore = pFile->FirstChild(Type.Die, &Parameter); bMore; bMore = pFile->NextSibling(Parameter, &Parameter))
				{
					if(Parameter.uTag == DW_TAG_PARAMETER)
					{
						(void)this->TypeOfDie(pFile, Parameter, &Inner);
						Name += bFirst ? "" : ", ";
						Name += this->NameOf(Inner);
						bFirst = false;
					}
				}
				Name += ")";
				break;
			}
			default:
				Name = pFile->FullName(Type.Die);
				if(Name.IsEmpty())
				{
					Name = (Type.Die.uTag == DW_TAG_UNION) ? "union {...}" : (Type.Die.uTag == DW_TAG_ENUMERATION) ? "enum {...}" : "struct {...}";
				}
				break;
		}
	}
	this->uNesting--;
	return Name;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Values.

void ValueReader::SetType(DEBUGVALUE *pValue, const DEBUGTYPE &Type)
{
	pValue->Type = Type;
	pValue->TypeName = this->NameOf(Type);
}

//What a reference refers to is its value.
bool ValueReader::FollowReference(DEBUGVALUE *pValue)
{
	if(this->KindOf(pValue->Type) != TYPE_REFERENCE)
	{
		return true;
	}
	ui64 uAddress;
	if(!this->ReadBytes(*pValue, &uAddress, sizeof(uAddress)))
	{
		return false;
	}
	(void)this->TargetOf(pValue->Type, &pValue->Type);
	pValue->bMemory = true;
	pValue->uAddress = uAddress;
	pValue->uRegister = REGISTERS;
	return true;
}

bool ValueReader::AtAddress(const DEBUGTYPE &Type, ui64 uAddress, DEBUGVALUE *pOut)
{
	ClearValue(pOut);
	this->SetType(pOut, Type);
	pOut->bMemory = true;
	pOut->uAddress = uAddress;
	return this->FollowReference(pOut);
}

bool ValueReader::ReadVariable(const DebugFile *pFile, const DIE &Die, bool bLocal, DEBUGVALUE *pOut)
{
	ClearValue(pOut);
	pOut->Name = pFile->NameOf(Die);
	pOut->Expression = pOut->Name;
	DEBUGTYPE Type;
	(void)this->TypeOfDie(pFile, Die, &Type);
	this->SetType(pOut, Type);

	PLACECONTEXT Context;
	memset(&Context, 0, sizeof(Context));
	Context.pMemory = this->pProcess;
	Context.pRegisters = &this->pFrame->Registers;
	Context.uCfa = this->pFrame->uCfa;
	ATTRIBUTE Base;
	if(bLocal && this->pFrame->pFunction && pFile->Get(this->pFrame->pFunction->Die, DW_AT_FRAMEBASE, &Base))
	{
		Context.pFrameBase = Base.pBlock;
		Context.uFrameBaseBytes = Base.uBytes;
	}
	PLACE Place;
	if(!pFile->FindPlace(Die, this->uCodeAddress, &Context, &Place))
	{
		return this->Fail("It has no value here: the compiler has optimized it away.");
	}
	switch(Place.eKind)
	{
		case PLACE_MEMORY:
			pOut->bMemory = true;
			pOut->uAddress = Place.uNumber;
			break;
		case PLACE_REGISTER:
			if(!this->pFrame->Registers.bKnown[Place.uNumber])
			{
				return this->Fail("It was in a register that a called function uses.");
			}
			pOut->uRegister = (uint)Place.uNumber;
			memcpy(pOut->Data, &this->pFrame->Registers.uValue[Place.uNumber], sizeof(ui64));
			break;
		case PLACE_VALUE:
			memcpy(pOut->Data, &Place.uNumber, sizeof(Place.uNumber));
			break;
		case PLACE_BYTES:
			memcpy(pOut->Data, Place.pBytes, (Place.uBytes < sizeof(pOut->Data)) ? Place.uBytes : sizeof(pOut->Data));
			break;
		default:
			return this->Fail("It has no value here.");
	}
	return this->FollowReference(pOut);
}

bool ValueReader::ReadBytes(const DEBUGVALUE &Value, void *pOut, uint uBytes)
{
	if(!Value.Error.IsEmpty())
	{
		return this->Fail("%s", Value.Error.Text());
	}
	if(!Value.bMemory)
	{
		if(uBytes > sizeof(Value.Data))
		{
			return this->Fail("It is not in the memory.");
		}
		memcpy(pOut, Value.Data, uBytes);
		return true;
	}
	return this->pProcess->ReadMemory(Value.uAddress, pOut, uBytes) == uBytes || this->Fail("There is no memory at 0x%llX.", Value.uAddress);
}

bool ValueReader::ToNumber(const DEBUGVALUE &Value, NUMBER *pOut)
{
	memset(pOut, 0, sizeof(*pOut));
	const TYPEKIND eKind = this->KindOf(Value.Type);
	const ui64 uSize = this->SizeOf(Value.Type);
	byte Data[16];
	memset(Data, 0, sizeof(Data));
	switch(eKind)
	{
		case TYPE_ARRAY:
			pOut->uValue = Value.uAddress;
			pOut->bUnsigned = pOut->b64 = true;
			return Value.bMemory || this->Fail("It is not in the memory.");
		case TYPE_CLASS: case TYPE_VOID: case TYPE_FUNCTION: case TYPE_OTHER:
			return this->Fail("A value of type %s is not a number.", Value.TypeName.Text());
		default:
			break;
	}
	if(uSize > 8 || !uSize)
	{
		return this->Fail("A number of %llu bytes is not possible here.", uSize);
	}
	if(!this->ReadBytes(Value, Data, (uint)uSize))
	{
		return false;
	}
	if(eKind == TYPE_FLOAT)
	{
		pOut->bFloat = true;
		if(uSize == 4)
		{
			float fValue;
			memcpy(&fValue, Data, sizeof(fValue));
			pOut->fValue = fValue;
		}
		else{
			memcpy(&pOut->fValue, Data, sizeof(pOut->fValue));
		}
		return true;
	}
	ui64 uValue;
	memcpy(&uValue, Data, sizeof(uValue));
	uint uBits = (uint)uSize * 8;
	if(Value.uBits)
	{
		uValue >>= Value.uBitOffset;
		uBits = Value.uBits;
	}
	bool bSigned = eKind == TYPE_SIGNED || eKind == TYPE_ENUM;
	if(eKind == TYPE_CHAR)
	{
		//Without debug information about it: only "unsigned char" has no sign.
		bSigned = strncmp(this->NameOf(Value.Type).Text(), "unsigned", 8) != 0;
		DEBUGTYPE Real = Value.Type;
		(void)this->Resolve(&Real);
		ui64 uEncoding;
		if(!Real.uPointers && Real.pFile && Real.pFile->GetNumber(Real.Die, DW_AT_ENCODING, &uEncoding))
		{
			bSigned = uEncoding == ENCODING_CHAR;
		}
	}
	if(uBits < 64)
	{
		uValue <<= 64 - uBits;
		uValue = bSigned ? (ui64)((si64)uValue >> (64 - uBits)) : uValue >> (64 - uBits);
	}
	pOut->uValue = uValue;
	pOut->b64 = uSize == 8;
	pOut->bUnsigned = !bSigned && uSize >= 4;	//Smaller ones become an int.
	return true;
}

DEBUGVALUE ValueReader::FromNumber(const NUMBER &Number)
{
	DEBUGVALUE Value;
	ClearValue(&Value);
	if(Number.bFloat)
	{
		this->SetType(&Value, Basic("double"));
		memcpy(Value.Data, &Number.fValue, sizeof(Number.fValue));
		return Value;
	}
	this->SetType(&Value, Basic(Number.b64 ? (Number.bUnsigned ? "unsigned long long" : "long long") : Number.bUnsigned ? "unsigned int" : "int"));
	memcpy(Value.Data, &Number.uValue, sizeof(Number.uValue));
	return Value;
}

bool ValueReader::ToAddress(const DEBUGVALUE &Value, ui64 *pOut)
{
	NUMBER Number;
	if(!this->ToNumber(Value, &Number))
	{
		return false;
	}
	*pOut = Number.uValue;
	return !Number.bFloat || this->Fail("A value of type %s is not an address.", Value.TypeName.Text());
}

bool ValueReader::Assign(DEBUGVALUE *pTarget, const DEBUGVALUE &Source)
{
	const TYPEKIND eKind = this->KindOf(pTarget->Type);
	const uint uSize = (uint)this->SizeOf(pTarget->Type);
	NUMBER Number;
	if(eKind == TYPE_CLASS || eKind == TYPE_ARRAY || eKind == TYPE_OTHER || eKind == TYPE_VOID || !uSize || uSize > 8 || (!pTarget->bMemory && pTarget->uRegister >= REGISTERS))
	{
		return this->Fail("This can not be changed.");
	}
	if(!this->ToNumber(Source, &Number))
	{
		return false;
	}
	byte Data[8];
	ui64 uValue = Number.bFloat ? (ui64)(si64)Number.fValue : Number.uValue;
	if(eKind == TYPE_FLOAT)
	{
		const double fValue = Number.bFloat ? Number.fValue : Number.bUnsigned ? (double)Number.uValue : (double)(si64)Number.uValue;
		const float fSmall = (float)fValue;
		memcpy(Data, (uSize == 4) ? (const void *)&fSmall : (const void *)&fValue, uSize);
	}
	else{
		uValue = (eKind == TYPE_BOOL) ? (Number.bFloat ? Number.fValue != 0 : Number.uValue != 0) : uValue;
		if(pTarget->uBits)
		{
			ui64 uOld = 0;
			if(!this->ReadBytes(*pTarget, &uOld, uSize))
			{
				return false;
			}
			const ui64 uMask = ((pTarget->uBits < 64) ? ((ui64)1 << pTarget->uBits) - 1 : ~(ui64)0) << pTarget->uBitOffset;
			uValue = (uOld & ~uMask) | ((uValue << pTarget->uBitOffset) & uMask);
		}
		memcpy(Data, &uValue, sizeof(uValue));
	}
	if(pTarget->bMemory)
	{
		return this->pProcess->WriteMemory(pTarget->uAddress, Data, uSize) || this->Fail("There is no memory at 0x%llX.", pTarget->uAddress);
	}
	ui64 uRegister;
	memcpy(&uRegister, pTarget->Data, sizeof(uRegister));
	memcpy(&uRegister, Data, uSize);
	if(!this->pProcess->WriteRegister(this->pFrame->uThread, pTarget->uRegister, uRegister))
	{
		return this->Fail("This register can not be changed.");
	}
	memcpy(pTarget->Data, &uRegister, sizeof(uRegister));
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Members.

//A member of an object of which the part that has the member starts at uOffset. *pMember is where the member is from there.
bool ValueReader::PlaceMember(const DEBUGVALUE &Object, const DebugFile *pFile, const DIE &Member, ui64 uOffset, DEBUGVALUE *pOut, ui64 *pMember)
{
	ClearValue(pOut);
	pOut->Name = pFile->NameOf(Member);
	DEBUGTYPE Type;
	(void)this->TypeOfDie(pFile, Member, &Type);
	this->SetType(pOut, Type);

	ATTRIBUTE Location;
	ui64 uPlace = 0;
	if(pFile->Get(Member, DW_AT_MEMBERLOCATION, &Location))
	{
		if(Location.pBlock)
		{
			PLACECONTEXT Context;
			memset(&Context, 0, sizeof(Context));
			const ui64 uObject = Object.uAddress + uOffset;
			Context.pMemory = this->pProcess;
			Context.pRegisters = &this->pFrame->Registers;
			Context.pFirst = &uObject;
			PLACE Place;
			if(!Object.bMemory || !pFile->Evaluate(Location.pBlock, Location.uBytes, &Context, &Place) || Place.eKind != PLACE_MEMORY)
			{
				return this->Fail("It is not known where this member is.");
			}
			uPlace = Place.uNumber - uObject;
		}
		else{
			uPlace = Location.uNumber;
		}
	}
	ui64 uBits;
	if(pFile->GetNumber(Member, DW_AT_BITSIZE, &uBits) && uBits)
	{
		const ui64 uSize = this->SizeOf(Type);
		ui64 uBitOffset;
		pOut->uBits = (uint)uBits;
		if(pFile->GetNumber(Member, DW_AT_DATABITOFFSET, &uBitOffset))
		{
			uPlace = uSize ? uBitOffset / (uSize * 8) * uSize : 0;
			pOut->uBitOffset = (uint)(uBitOffset - uPlace * 8);
		}
		else if(pFile->GetNumber(Member, DW_AT_BITOFFSET, &uBitOffset))
		{
			pOut->uBitOffset = (uint)(uSize * 8 - uBitOffset - uBits); //Counted from the other side.
		}
	}
	*pMember = uOffset + uPlace;
	if(Object.bMemory)
	{
		pOut->bMemory = true;
		pOut->uAddress = Object.uAddress + *pMember;
	}
	else{
		const ui64 uSize = this->SizeOf(Type);
		if(*pMember + uSize > sizeof(pOut->Data))
		{
			return this->Fail("It is not in the memory.");
		}
		memcpy(pOut->Data, Object.Data + *pMember, (uint)uSize);
	}
	return this->FollowReference(pOut);
}

static bool IsMember(const DebugFile *pFile, const DIE &Die)
{
	ui64 uDeclaration;
	return Die.uTag == DW_TAG_MEMBER && !pFile->GetNumber(Die, DW_AT_DECLARATION, &uDeclaration); //A static one is only declared.
}

//Also in the base classes, and in unions without a name.
bool ValueReader::FindMember(const DEBUGVALUE &Object, const DEBUGTYPE &Class, ui64 uOffset, const char *sName, DEBUGVALUE *pOut, uint uDepth)
{
	DEBUGTYPE Real = Class;
	(void)this->Resolve(&Real);
	if(!Real.pFile || Real.uPointers || Real.uArray || uDepth > MAX_BASES)
	{
		return false;
	}
	DIE Member;
	ui64 uMember;
	for(bool bMore = Real.pFile->FirstChild(Real.Die, &Member); bMore; bMore = Real.pFile->NextSibling(Member, &Member))
	{
		if(IsMember(Real.pFile, Member) && strcmp(Real.pFile->NameOf(Member), sName) == 0)
		{
			return this->PlaceMember(Object, Real.pFile, Member, uOffset, pOut, &uMember);
		}
		if((Member.uTag == DW_TAG_VARIABLE || Member.uTag == DW_TAG_MEMBER) && strcmp(Real.pFile->NameOf(Member), sName) == 0)
		{
			const String Full = Real.pFile->FullName(Member);
			const DEBUGNAME *pGlobal = Real.pFile->FindGlobal(Full.Text(), Member.uUnit);
			DIE Variable;
			return pGlobal && Real.pFile->ReadDie(pGlobal->uDie, &Variable) && this->ReadVariable(Real.pFile, Variable, false, pOut);
		}
	}
	for(bool bMore = Real.pFile->FirstChild(Real.Die, &Member); bMore; bMore = Real.pFile->NextSibling(Member, &Member))
	{
		if(Member.uTag == DW_TAG_BASECLASS || (IsMember(Real.pFile, Member) && !*Real.pFile->NameOf(Member)))
		{
			DEBUGVALUE Part;
			DEBUGTYPE PartType;
			(void)this->TypeOfDie(Real.pFile, Member, &PartType);
			if(this->KindOf(PartType) == TYPE_CLASS && this->PlaceMember(Object, Real.pFile, Member, uOffset, &Part, &uMember)
				&& this->FindMember(Object, PartType, uMember, sName, pOut, uDepth + 1))
			{
				return true;
			}
		}
	}
	return false;
}

void ValueReader::AddMembers(const DEBUGVALUE &Object, const DEBUGTYPE &Class, List<DEBUGVALUE> *pOut)
{
	DEBUGTYPE Real = Class;
	(void)this->Resolve(&Real);
	if(!Real.pFile || Real.uPointers || Real.uArray)
	{
		return;
	}
	DIE Member;
	for(bool bMore = Real.pFile->FirstChild(Real.Die, &Member); bMore && pOut->Count() < MAX_CHILDREN; bMore = Real.pFile->NextSibling(Member, &Member))
	{
		const bool bBase = Member.uTag == DW_TAG_BASECLASS;
		if(!bBase && !IsMember(Real.pFile, Member))
		{
			continue;
		}
		if(strncmp(Real.pFile->NameOf(Member), "_vptr.", 6) == 0)	//For virtual functions.
		{
			continue;
		}
		DEBUGVALUE Part;
		ui64 uMember;
		this->Error = "";
		if(!this->PlaceMember(Object, Real.pFile, Member, 0, &Part, &uMember))
		{
			Part.Error = this->Error;
		}
		this->Error = "";
		Part.bStatement = bBase;
		Part.bHex = Object.bHex;
		if(bBase)
		{
			Part.Name = Part.TypeName;
			Part.Expression = Object.Expression;
		}
		else if(Part.Name.IsEmpty())
		{
			Part.Name = Part.TypeName;
			Part.Expression = Object.Expression;
		}
		else if(!Object.Expression.IsEmpty())
		{
			Part.Expression = Object.Expression + (Object.Expression.Last() == '>' ? "" : ".") + Part.Name;
		}
		pOut->Add(Part);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//"a + b" needs () before something can follow it.
static String AsOperand(const String &Expression)
{
	for(const char *sText = Expression.Text(); *sText; sText++)
	{
		if(!isalnum(*sText) && *sText != '_' && *sText != ':' && *sText != '$' && *sText != '.' && *sText != '[' && *sText != ']' && !(*sText == '-' && sText[1] == '>')
			&& !(*sText == '>' && sText != Expression.Text() && sText[-1] == '-'))
		{
			return String("(") + Expression + ")";
		}
	}
	return Expression;
}

//A pointer to char, or an array of them: a text.
bool ValueReader::IsText(const DEBUGTYPE &Type)
{
	DEBUGTYPE Target;
	const TYPEKIND eKind = this->KindOf(Type);
	if((eKind != TYPE_POINTER && eKind != TYPE_ARRAY) || !this->TargetOf(Type, &Target) || this->KindOf(Target) != TYPE_CHAR)
	{
		return false;
	}
	(void)this->Resolve(&Target);
	const String Name = this->NameOf(Target);
	return Name.Is("char");	//The others are numbers more often.
}

static bool IsStandard(const String &Name, const char *sClass)
{
	return strncmp(Name.Text(), "std::", 5) == 0 && InStr(sClass, Name.Text()) >= 0;
}

//The memory of a std::vector.
bool ValueReader::ElementsOfVector(const DEBUGVALUE &Value, DEBUGTYPE *pElement, ui64 *pFirst, ui64 *pCount)
{
	DEBUGTYPE Real = Value.Type;
	(void)this->Resolve(&Real);
	const String Name = this->NameOf(Real);
	if(!IsStandard(Name, "vector<") || InStr("vector<bool", Name.Text()) >= 0 || InStr("::_", Name.Text() + 5) >= 0)
	{
		return false;
	}
	DEBUGVALUE Implementation, First, Last;
	ui64 uLast;
	const String Before = this->Error;
	const bool bOK = this->FindMember(Value, Value.Type, 0, "_M_impl", &Implementation, 0) && this->FindMember(Implementation, Implementation.Type, 0, "_M_start", &First, 0)
		&& this->FindMember(Implementation, Implementation.Type, 0, "_M_finish", &Last, 0) && this->ToAddress(First, pFirst) && this->ToAddress(Last, &uLast)
		&& this->TargetOf(First.Type, pElement);
	this->Error = Before;
	const ui64 uSize = bOK ? this->SizeOf(*pElement) : 0;
	if(!uSize || uLast < *pFirst)
	{
		return false;
	}
	*pCount = (uLast - *pFirst) / uSize;
	return true;
}

bool ValueReader::HasChildren(const DEBUGVALUE &Value)
{
	if(!Value.Error.IsEmpty())
	{
		return false;
	}
	DEBUGTYPE Target, Element;
	ui64 uFirst, uCount;
	switch(this->KindOf(Value.Type))
	{
		case TYPE_CLASS: return !this->ElementsOfVector(Value, &Element, &uFirst, &uCount) || uCount > 0;
		case TYPE_ARRAY: return this->CountOf(Value.Type) > 0;
		case TYPE_POINTER:
		{
			ui64 uAddress = 0;
			(void)this->ReadBytes(Value, &uAddress, sizeof(uAddress));
			this->Error = "";
			return uAddress && this->TargetOf(Value.Type, &Target) && this->KindOf(Target) != TYPE_FUNCTION;
		}
		default: return false;
	}
}

List<DEBUGVALUE> ValueReader::Children(const DEBUGVALUE &Value)
{
	List<DEBUGVALUE> Parts;
	DEBUGTYPE Target;
	DEBUGVALUE Part;
	ui64 uAddress = Value.uAddress;
	ui64 uCount = 0;
	const TYPEKIND eKind = this->KindOf(Value.Type);
	this->Error = "";
	const String Operand = Value.Expression.IsEmpty() ? String() : AsOperand(Value.Expression);
	String Elements = Operand;
	if(eKind == TYPE_CLASS && this->ElementsOfVector(Value, &Target, &uAddress, &uCount))
	{
		Elements = Operand.IsEmpty() ? Operand : Operand + "._M_impl._M_start";
	}
	else if(eKind == TYPE_CLASS)
	{
		DEBUGVALUE Object = Value;
		Object.Expression = Operand;
		this->AddMembers(Object, Value.Type, &Parts);
		return Parts;
	}
	else if(eKind == TYPE_POINTER)
	{
		if(!this->ToAddress(Value, &uAddress) || !this->TargetOf(Value.Type, &Target))
		{
			return Parts;
		}
		(void)this->AtAddress(Target, uAddress, &Part);
		Part.bHex = Value.bHex;
		if(this->KindOf(Target) == TYPE_CLASS)
		{
			Part.Expression = Operand.IsEmpty() ? Operand : Operand + "->";
			this->AddMembers(Part, Target, &Parts);
			return Parts;
		}
		Part.Name = String("*") + Value.Name;
		Part.Expression = Operand.IsEmpty() ? Operand : String("*") + Operand;
		Parts.Add(Part);
		return Parts;
	}
	else if(eKind == TYPE_ARRAY && this->TargetOf(Value.Type, &Target))
	{
		uCount = this->CountOf(Value.Type);
	}
	const ui64 uSize = uCount ? this->SizeOf(Target) : 0;
	for(ui64 uItem = 0; uItem < uCount && uItem < MAX_CHILDREN; uItem++)
	{
		if(Value.bMemory)
		{
			(void)this->AtAddress(Target, uAddress + uItem * uSize, &Part);
		}
		else{
			ClearValue(&Part);
			this->SetType(&Part, Target);
			if((uItem + 1) * uSize <= sizeof(Value.Data))
			{
				memcpy(Part.Data, Value.Data + uItem * uSize, (uint)uSize);
			}
			else{
				Part.Error = "It is not in the memory.";
			}
		}
		char sIndex[40];
		snprintf(sIndex, sizeof(sIndex), "[%llu]", uItem);
		Part.Name = sIndex;
		Part.Expression = Elements.IsEmpty() ? Elements : Elements + sIndex;
		Part.bHex = Value.bHex;
		Parts.Add(Part);
	}
	return Parts;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//As text.

static void AddCharacter(String *pOut, char cChar, char cQuote)
{
	char sCode[8];
	switch(cChar)
	{
		case '\n': *pOut += "\\n"; return;
		case '\r': *pOut += "\\r"; return;
		case '\t': *pOut += "\\t"; return;
		case '\0': *pOut += "\\0"; return;
	}
	if(cChar == cQuote || cChar == '\\')
	{
		*pOut += '\\';
	}
	if((byte)cChar < 0x20 || (byte)cChar == 0x7F)
	{
		snprintf(sCode, sizeof(sCode), "\\x%02X", (uint)(byte)cChar);
		*pOut += sCode;
		return;
	}
	*pOut += cChar;
}

//A text of the process with quotes. bExact: it has uMaxLength characters, and not less.
String ValueReader::TextAt(ui64 uAddress, ui64 uMaxLength, bool bExact)
{
	char sText[MAX_TEXT];
	const uint uWanted = (uMaxLength < MAX_TEXT) ? (uint)uMaxLength : MAX_TEXT;
	const uint uRead = this->pProcess->ReadMemory(uAddress, sText, uWanted);
	if(!uRead && uWanted)
	{
		return String("(no memory there)");
	}
	String Text("\"");
	uint uChar = 0;
	while(uChar < uRead && (sText[uChar] || bExact))
	{
		AddCharacter(&Text, sText[uChar++], '"');
	}
	Text += '"';
	return (uChar == MAX_TEXT && uMaxLength > MAX_TEXT) ? Text + "..." : Text;
}

//Without zeros at the end. TediOS has no %g.
static String FormatFloat(double fValue, bool bShort)
{
	ui64 uBits;
	memcpy(&uBits, &fValue, sizeof(uBits));
	if(((uBits >> 52) & 0x7FF) == 0x7FF)
	{
		return String((uBits << 12) ? "nan" : (uBits >> 63) ? "-inf" : "inf");
	}
	const double fSize = (fValue < 0) ? -fValue : fValue;
	int iExponent = 0;
	double fShown = fValue;
	if(fSize != 0 && (fSize >= 1e9 || fSize < 1e-4))
	{
		for(; fShown >= 10 || fShown <= -10; iExponent++)
		{
			fShown /= 10;
		}
		for(; fShown < 1 && fShown > -1; iExponent--)
		{
			fShown *= 10;
		}
	}
	char sText[80];
	if(bShort)
	{
		snprintf(sText, sizeof(sText), "%.6f", fShown);
	}
	else{
		snprintf(sText, sizeof(sText), "%.12f", fShown);
	}
	uint uLength = strlen(sText);
	if(IndexOf(sText, '.') >= 0)
	{
		while(uLength > 2 && sText[uLength - 1] == '0' && sText[uLength - 2] != '.')
		{
			sText[--uLength] = '\0';
		}
	}
	if(iExponent)
	{
		snprintf(sText + uLength, sizeof(sText) - uLength, "e%s%d", (iExponent > 0) ? "+" : "", iExponent);
	}
	return String(sText);
}

String ValueReader::FormatEnum(const DEBUGTYPE &Type, ui64 uValue)
{
	DEBUGTYPE Real = Type;
	(void)this->Resolve(&Real);
	char sNumber[40];
	snprintf(sNumber, sizeof(sNumber), "%lld", uValue);
	const ui64 uSize = this->SizeOf(Real);
	const ui64 uMask = (uSize && uSize < 8) ? ((ui64)1 << (uSize * 8)) - 1 : ~(ui64)0;
	DIE Name;
	for(bool bMore = Real.pFile && Real.pFile->FirstChild(Real.Die, &Name); bMore; bMore = Real.pFile->NextSibling(Name, &Name))
	{
		ui64 uNumber;
		if(Name.uTag == DW_TAG_ENUMERATOR && Real.pFile->GetNumber(Name, DW_AT_CONSTVALUE, &uNumber) && ((uNumber ^ uValue) & uMask) == 0)
		{
			return String(Real.pFile->NameOf(Name)) + " (" + sNumber + ")";
		}
	}
	return String(sNumber);
}

String ValueReader::FormatNumber(const DEBUGVALUE &Value, TYPEKIND eKind, ui64 uSize)
{
	NUMBER Number;
	if(!this->ToNumber(Value, &Number))
	{
		const String Why = this->Error;
		this->Error = "";
		return Why;
	}
	char sText[80];
	if(eKind == TYPE_FLOAT)
	{
		return FormatFloat(Number.fValue, uSize == 4);
	}
	if(eKind == TYPE_BOOL && Number.uValue <= 1)
	{
		return String(Number.uValue ? "true" : "false");
	}
	if(Value.bHex)
	{
		const ui64 uMask = (uSize < 8) ? ((ui64)1 << (uSize * 8)) - 1 : ~(ui64)0;
		snprintf(sText, sizeof(sText), "0x%llX", Number.uValue & uMask);
	}
	else if(eKind == TYPE_ENUM)
	{
		return this->FormatEnum(Value.Type, Number.uValue);
	}
	else{
		snprintf(sText, sizeof(sText), (eKind == TYPE_UNSIGNED) ? "%llu" : "%lld", Number.uValue);
	}
	String Text(sText);
	if(eKind == TYPE_CHAR)
	{
		Text += " '";
		AddCharacter(&Text, (char)Number.uValue, '\'');
		Text += '\'';
	}
	return Text;
}

String ValueReader::Format(const DEBUGVALUE &Value, uint uDepth)
{
	if(!Value.Error.IsEmpty())
	{
		return Value.Error;
	}
	this->Error = "";
	const TYPEKIND eKind = this->KindOf(Value.Type);
	const ui64 uSize = this->SizeOf(Value.Type);
	char sAddress[40];
	switch(eKind)
	{
		case TYPE_BOOL: case TYPE_CHAR: case TYPE_SIGNED: case TYPE_UNSIGNED: case TYPE_FLOAT: case TYPE_ENUM:
			return this->FormatNumber(Value, eKind, uSize);
		case TYPE_POINTER:
		{
			ui64 uAddress;
			if(!this->ToAddress(Value, &uAddress))
			{
				break;
			}
			if(!uAddress)
			{
				return String("NULL");
			}
			snprintf(sAddress, sizeof(sAddress), "0x%llX", uAddress);
			if(this->IsText(Value.Type))
			{
				return String(sAddress) + " " + this->TextAt(uAddress, ~(ui64)0, false);
			}
			DEBUGTYPE Target;
			const bool bTarget = this->TargetOf(Value.Type, &Target);
			if(bTarget && this->KindOf(Target) == TYPE_FUNCTION)
			{
				const DebugFile *pFile = this->pProcess->FileAt(uAddress);
				uint uOffset;
				const String Name = pFile ? pFile->FunctionName(uAddress - pFile->Base(), &uOffset) : String();
				return Name.IsEmpty() ? String(sAddress) : String(sAddress) + " " + Name;
			}
			if(!bTarget || uDepth)
			{
				return String(sAddress);
			}
			//And what is there.
			DEBUGVALUE At;
			(void)this->AtAddress(Target, uAddress, &At);
			At.bHex = Value.bHex;
			return String(sAddress) + " " + this->Format(At, uDepth + 1);
		}
		case TYPE_ARRAY:
			if(this->IsText(Value.Type) && Value.bMemory)
			{
				return this->TextAt(Value.uAddress, this->CountOf(Value.Type), false);
			}
			break;
		case TYPE_CLASS:
			break;
		case TYPE_FUNCTION:
			snprintf(sAddress, sizeof(sAddress), "0x%llX", Value.uAddress);
			return String(sAddress);
		case TYPE_VOID:
			return String("(void)");
		default:
			return String("(unknown type)");
	}
	if(!this->Error.IsEmpty())
	{
		const String Why = this->Error;
		this->Error = "";
		return Why;
	}

	DEBUGTYPE Element;
	ui64 uFirst, uCount;
	String Text;
	if(eKind == TYPE_CLASS)
	{
		DEBUGTYPE Real = Value.Type;
		(void)this->Resolve(&Real);
		const String Name = this->NameOf(Real);
		DEBUGVALUE Data, Pointer, Length;
		if(IsStandard(Name, "basic_string<char,") && this->FindMember(Value, Value.Type, 0, "_M_dataplus", &Data, 0) && this->FindMember(Data, Data.Type, 0, "_M_p", &Pointer, 0)
			&& this->ToAddress(Pointer, &uFirst))
		{
			const bool bLength = this->FindMember(Value, Value.Type, 0, "_M_string_length", &Length, 0) && this->ToAddress(Length, &uCount);
			this->Error = "";
			return this->TextAt(uFirst, bLength ? uCount : ~(ui64)0, bLength);
		}
		if(this->ElementsOfVector(Value, &Element, &uFirst, &uCount))
		{
			char sCount[40];
			snprintf(sCount, sizeof(sCount), "%llu item%s ", uCount, (uCount == 1) ? "" : "s");
			Text = sCount;
		}
	}
	this->Error = "";
	byte First;
	if(Value.bMemory && uSize && this->pProcess->ReadMemory(Value.uAddress, &First, 1) != 1)
	{
		snprintf(sAddress, sizeof(sAddress), "0x%llX", Value.uAddress);
		return String("There is no memory at ") + sAddress + ".";
	}
	if(uDepth >= 2)
	{
		return Text + "{...}";
	}
	Text += "{";
	const uint uStart = Text.Length();
	DEBUGVALUE Short = Value;
	if(eKind == TYPE_ARRAY && this->CountOf(Value.Type) > MAX_SUMMARY_ITEMS)
	{
		//Children() would make all of them.
		if(this->TargetOf(Value.Type, &Element) && Value.bMemory)
		{
			Short.Type = Element;
			Short.Type.uArray = Element.uArray ? 0 : MAX_SUMMARY_ITEMS + 1;
			if(this->KindOf(Element) == TYPE_ARRAY)
			{
				return Text + "...}";
			}
		}
	}
	const List<DEBUGVALUE> Parts = this->Children(Short);
	for(uint uPart = 0; uPart < Parts.Count(); uPart++)
	{
		Text += (Text.Length() > uStart) ? ", " : "";
		if(uPart == MAX_SUMMARY_ITEMS || Text.Length() > MAX_SUMMARY)
		{
			Text += "...";
			break;
		}
		if(eKind == TYPE_CLASS && Parts[uPart].Name.Text()[0] != '[' && !Parts[uPart].bStatement)
		{
			Text += Parts[uPart].Name + "=";
		}
		Text += this->Format(Parts[uPart], uDepth + 1);
	}
	return Text + "}";
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The variables of the function.

//A block, or a function that was put into this one, that has the address. Not a function of the SDK: DebugFile::FindOwnLine() goes to its call.
bool ValueReader::IsOpen(const DIE &Block)
{
	return (Block.uTag == DW_TAG_BLOCK || (Block.uTag == DW_TAG_INLINED && !this->pFile->IsFromSystem(Block))) && this->pFile->IsIn(Block, this->uCodeAddress);
}

//In this block, the innermost one goes first.
bool ValueReader::FindLocal(const DIE &Block, const char *sName, DIE *pOut)
{
	DIE Die;
	for(bool bMore = this->pFile->FirstChild(Block, &Die); bMore; bMore = this->pFile->NextSibling(Die, &Die))
	{
		if(this->IsOpen(Die) && this->FindLocal(Die, sName, pOut))
		{
			return true;
		}
	}
	bool bFound = false;
	for(bool bMore = this->pFile->FirstChild(Block, &Die); bMore; bMore = this->pFile->NextSibling(Die, &Die))
	{
		if((Die.uTag == DW_TAG_VARIABLE || Die.uTag == DW_TAG_PARAMETER) && strcmp(this->pFile->NameOf(Die), sName) == 0)
		{
			*pOut = Die;
			bFound = true;
		}
	}
	return bFound;
}

void ValueReader::AddLocals(const DIE &Block, List<DEBUGVALUE> *pOut)
{
	DIE Die;
	for(bool bMore = this->pFile->FirstChild(Block, &Die); bMore; bMore = this->pFile->NextSibling(Die, &Die))
	{
		if((Die.uTag == DW_TAG_VARIABLE || Die.uTag == DW_TAG_PARAMETER) && *this->pFile->NameOf(Die) && strncmp(this->pFile->NameOf(Die), "__", 2) != 0)
		{
			DEBUGVALUE Value;
			this->Error = "";
			if(!this->ReadVariable(this->pFile, Die, true, &Value))
			{
				Value.Error = this->Error;
			}
			this->Error = "";
			pOut->Add(Value);
		}
		else if(this->IsOpen(Die))
		{
			this->AddLocals(Die, pOut);
		}
	}
}

List<DEBUGVALUE> ValueReader::Locals(void)
{
	List<DEBUGVALUE> Values;
	if(this->pFile && this->pFrame->pFunction)
	{
		this->AddLocals(this->pFrame->pFunction->Die, &Values);
	}
	return Values;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
