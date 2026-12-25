////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DEBUGFRAMES_CPP_
#define _DEBUGFRAMES_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Where the variables of a function are, and from which function it was called. See DebugFile.h.

    .eh_frame says for each instruction how to find the registers of the caller. The libraries of TediOS are compiled without it, but there each function starts
        with "push rbp; mov rbp, rsp": then rbp shows the way.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"

#include "DebugFile.h"
#include "DebugReader.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define FRAME_REGISTERS		17		//The ones that .eh_frame is used for: up to rip.
#define MAX_STACK			64		//Of an expression.
#define MAX_REMEMBERED		8
#define MAX_OPERATIONS		10000

enum RULEKIND {
	RULE_SAME = 0,
	RULE_UNKNOWN,
	RULE_AT,			//At the CFA + iOffset.
	RULE_IS,			//It is the CFA + iOffset.
	RULE_REGISTER,		//In another register.
	RULE_AT_CODE,		//At the address that an expression gives.
	RULE_IS_CODE
};

typedef struct _tag_Frame_Rule {
	RULEKIND eKind;
	si64 iOffset;		//Or which register, or the length of the expression.
	const byte *pCode;
} FRAMERULE;

struct _tag_Frame_Rules {
	uint uCfaRegister;
	si64 iCfaOffset;
	const byte *pCfaCode;	//Instead of the two before it.
	uint uCfaBytes;
	FRAMERULE Registers[FRAME_REGISTERS];
};

typedef struct _tag_Frame_Common {
	ui64 uCodeFactor;
	si64 iDataFactor;
	uint uReturnRegister;
	uint uEncoding;			//Of the addresses.
	bool bAugmented;
	uint uCode;
	uint uCodeEnd;
} FRAMECOMMON;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Expressions: a small machine with a stack.

bool DebugFile::Evaluate(const byte *pCode, uint uBytes, const PLACECONTEXT *pContext, PLACE *pOut) const
{
	ui64 uStack[MAX_STACK];
	uint uCount = 0;
	memset(uStack, 0, sizeof(uStack));
	memset(pOut, 0, sizeof(*pOut));
	if(pContext->pFirst)
	{
		uStack[uCount++] = *pContext->pFirst;
	}
	DebugReader Reader(pCode, uBytes);
	for(uint uOperations = 0; !Reader.AtEnd() && uOperations < MAX_OPERATIONS; uOperations++)
	{
		const uint uCode = (uint)Reader.Number(1);
		ui64 uPush = 0;
		bool bPush = true;
		uint uNeeded = 0;		//How many values it takes from the stack.
		if(uCode == 0x06 || uCode == 0x94 || uCode == 0x12 || uCode == 0x13 || uCode == 0x19 || uCode == 0x1F || uCode == 0x20 || uCode == 0x23 || uCode == 0x28
			|| uCode == 0x9F)
		{
			uNeeded = 1;
		}
		else if((uCode >= 0x1A && uCode <= 0x2E) || uCode == 0x14 || uCode == 0x16)
		{
			uNeeded = 2;
		}
		if(uCount < uNeeded || uCount + 1 >= MAX_STACK)
		{
			return false;
		}
		ui64 *pTop = &uStack[uCount ? uCount - 1 : 0];
		if(uCode >= 0x30 && uCode <= 0x4F)			//lit0 to lit31
		{
			uPush = uCode - 0x30;
		}
		else if((uCode >= 0x50 && uCode <= 0x6F) || uCode == 0x90)	//reg0 to reg31, regx
		{
			pOut->eKind = PLACE_REGISTER;
			pOut->uNumber = (uCode == 0x90) ? Reader.Unsigned() : uCode - 0x50;
			return Reader.AtEnd() && pOut->uNumber < REGISTERS;	//Something in more than one place is not possible here.
		}
		else if((uCode >= 0x70 && uCode <= 0x8F) || uCode == 0x92)	//breg0 to breg31, bregx
		{
			const ui64 uRegister = (uCode == 0x92) ? Reader.Unsigned() : uCode - 0x70;
			const si64 iOffset = Reader.SignedAny();
			if(uRegister >= REGISTERS || !pContext->pRegisters->bKnown[uRegister])
			{
				return false;
			}
			uPush = pContext->pRegisters->uValue[uRegister] + iOffset;
		}
		else{
			switch(uCode)
			{
				case 0x03: uPush = Reader.Number(8) + this->uBase; break;	//addr
				case 0x08: uPush = Reader.Number(1); break;
				case 0x09: uPush = (ui64)Reader.Signed(1); break;
				case 0x0A: uPush = Reader.Number(2); break;
				case 0x0B: uPush = (ui64)Reader.Signed(2); break;
				case 0x0C: uPush = Reader.Number(4); break;
				case 0x0D: uPush = (ui64)Reader.Signed(4); break;
				case 0x0E: case 0x0F: uPush = Reader.Number(8); break;
				case 0x10: uPush = Reader.Unsigned(); break;
				case 0x11: uPush = (ui64)Reader.SignedAny(); break;
				case 0x12: uPush = *pTop; break;							//dup
				case 0x13: uCount--; bPush = false; break;					//drop
				case 0x14: uPush = pTop[-1]; break;							//over
				case 0x15:													//pick
				{
					const uint uIndex = (uint)Reader.Number(1);
					if(uIndex >= uCount)
					{
						return false;
					}
					uPush = uStack[uCount - 1 - uIndex];
					break;
				}
				case 0x16: uPush = pTop[-1]; pTop[-1] = *pTop; uCount--; break;	//swap
				case 0x19: uPush = ((si64)*pTop < 0) ? -*pTop : *pTop; uCount--; break;
				case 0x1F: uPush = -*pTop; uCount--; break;
				case 0x20: uPush = ~*pTop; uCount--; break;
				case 0x23: uPush = *pTop + Reader.Unsigned(); uCount--; break;	//plus_uconst
				case 0x06: case 0x94:											//deref, deref_size
				{
					const uint uSize = (uCode == 0x06) ? 8 : (uint)Reader.Number(1);
					if(uSize > 8 || pContext->pMemory->ReadMemory(*pTop, &uPush, uSize) != uSize)
					{
						return false;
					}
					uCount--;
					break;
				}
				case 0x1A: uPush = pTop[-1] & *pTop; uCount -= 2; break;
				case 0x1B:
				case 0x1D:
					if(!*pTop)
					{
						return false;
					}
					uPush = (uCode == 0x1D) ? pTop[-1] % *pTop : (*pTop == ~(ui64)0) ? -pTop[-1] : (ui64)((si64)pTop[-1] / (si64)*pTop);
					uCount -= 2;
					break;
				case 0x1C: uPush = pTop[-1] - *pTop; uCount -= 2; break;
				case 0x1E: uPush = pTop[-1] * *pTop; uCount -= 2; break;
				case 0x21: uPush = pTop[-1] | *pTop; uCount -= 2; break;
				case 0x22: uPush = pTop[-1] + *pTop; uCount -= 2; break;
				case 0x24: uPush = (*pTop < 64) ? pTop[-1] << *pTop : 0; uCount -= 2; break;
				case 0x25: uPush = (*pTop < 64) ? pTop[-1] >> *pTop : 0; uCount -= 2; break;
				case 0x26: uPush = (ui64)((si64)pTop[-1] >> ((*pTop < 64) ? *pTop : 63)); uCount -= 2; break;
				case 0x27: uPush = pTop[-1] ^ *pTop; uCount -= 2; break;
				case 0x29: uPush = pTop[-1] == *pTop; uCount -= 2; break;
				case 0x2A: uPush = (si64)pTop[-1] >= (si64)*pTop; uCount -= 2; break;
				case 0x2B: uPush = (si64)pTop[-1] > (si64)*pTop; uCount -= 2; break;
				case 0x2C: uPush = (si64)pTop[-1] <= (si64)*pTop; uCount -= 2; break;
				case 0x2D: uPush = (si64)pTop[-1] < (si64)*pTop; uCount -= 2; break;
				case 0x2E: uPush = pTop[-1] != *pTop; uCount -= 2; break;
				case 0x28:														//bra
				case 0x2F:														//skip
				{
					const si64 iJump = Reader.Signed(2);
					const bool bJump = uCode == 0x2F || *pTop != 0;
					uCount -= (uCode == 0x28) ? 1 : 0;
					if(bJump)
					{
						Reader = DebugReader(pCode, uBytes, (uint)(Reader.Place() + iJump));
					}
					bPush = false;
					break;
				}
				case 0x91:														//fbreg
				{
					const si64 iOffset = Reader.SignedAny();
					PLACECONTEXT Frame = *pContext;
					Frame.pFrameBase = NULL;
					Frame.pFirst = NULL;
					PLACE Base;
					if(!pContext->pFrameBase || !this->Evaluate(pContext->pFrameBase, pContext->uFrameBaseBytes, &Frame, &Base))
					{
						return false;
					}
					if(Base.eKind == PLACE_REGISTER)
					{
						if(!pContext->pRegisters->bKnown[Base.uNumber])
						{
							return false;
						}
						Base.uNumber = pContext->pRegisters->uValue[Base.uNumber];
					}
					uPush = Base.uNumber + iOffset;
					break;
				}
				case 0x96: bPush = false; break;								//nop
				case 0x9C:														//call_frame_cfa
					if(!pContext->uCfa)
					{
						return false;
					}
					uPush = pContext->uCfa;
					break;
				case 0x9E:														//implicit_value
				{
					const ui64 uLength = Reader.Unsigned();
					pOut->eKind = PLACE_BYTES;
					pOut->pBytes = Reader.Here();
					pOut->uBytes = (uint)uLength;
					Reader.Skip(uLength);
					return Reader.IsOK() && Reader.AtEnd();
				}
				case 0x9F:														//stack_value
					pOut->eKind = PLACE_VALUE;
					pOut->uNumber = *pTop;
					return Reader.AtEnd();
				default:														//Like the value that a register had when the function was called.
					return false;
			}
		}
		if(bPush)
		{
			uStack[uCount++] = uPush;
		}
	}
	if(!uCount || !Reader.IsOK())
	{
		return false;
	}
	pOut->eKind = PLACE_MEMORY;
	pOut->uNumber = uStack[uCount - 1];
	return true;
}

//The expression for this address, from a list that has one for each part of the function.
bool DebugFile::FindList(const DIE &Die, const ATTRIBUTE &Place, ui64 uAddress, const byte **ppCode, uint *pBytes) const
{
	const DEBUGUNIT &Unit = this->Units[Die.uUnit];
	ui64 uFrom = Unit.uLow;
	if(Unit.uVersion < 5)
	{
		const SECTIONDATA &Data = this->Sections[SECTION_LOC];
		DebugReader Reader(Data.pData, Data.uBytes, (uint)Place.uNumber);
		while(Reader.IsOK())
		{
			const ui64 uStart = Reader.Number(8);
			const ui64 uEnd = Reader.Number(8);
			if(!uStart && !uEnd)
			{
				break;
			}
			if(uStart == ~(ui64)0)
			{
				uFrom = uEnd;
				continue;
			}
			*pBytes = (uint)Reader.Number(2);
			*ppCode = Reader.Here();
			Reader.Skip(*pBytes);
			if(Reader.IsOK() && uAddress >= uFrom + uStart && uAddress < uFrom + uEnd)
			{
				return true;
			}
		}
		return false;
	}
	const SECTIONDATA &Data = this->Sections[SECTION_LOCLISTS];
	uint uPlace = (uint)Place.uNumber;
	if(Place.uForm == 0x22)
	{
		const uint uSize = Unit.b64 ? 8 : 4;
		DebugReader Offsets(Data.pData, Data.uBytes, Unit.uLocLists + uPlace * uSize);
		uPlace = Unit.uLocLists + (uint)Offsets.Number(uSize);
	}
	DebugReader Reader(Data.pData, Data.uBytes, uPlace);
	const byte *pDefault = NULL;
	uint uDefaultBytes = 0;
	for(;;)
	{
		ui64 uStart = 0, uEnd = 0;
		const uint uKind = (uint)Reader.Number(1);
		if(!uKind || uKind > 9 || !Reader.IsOK())
		{
			*ppCode = pDefault;
			*pBytes = uDefaultBytes;
			return pDefault != NULL;
		}
		switch(uKind)
		{
			case 1: uFrom = this->AddressAt(Unit, Reader.Unsigned()); continue;
			case 2: uStart = this->AddressAt(Unit, Reader.Unsigned()); uEnd = this->AddressAt(Unit, Reader.Unsigned()); break;
			case 3: uStart = this->AddressAt(Unit, Reader.Unsigned()); uEnd = uStart + Reader.Unsigned(); break;
			case 4: uStart = uFrom + Reader.Unsigned(); uEnd = uFrom + Reader.Unsigned(); break;
			case 5: break;
			case 6: uFrom = Reader.Number(8); continue;
			case 7: uStart = Reader.Number(8); uEnd = Reader.Number(8); break;
			case 8: uStart = Reader.Number(8); uEnd = uStart + Reader.Unsigned(); break;
			default: (void)Reader.Unsigned(); (void)Reader.Unsigned(); continue;	//GCC: which definition it is.
		}
		*pBytes = (uint)Reader.Unsigned();
		*ppCode = Reader.Here();
		Reader.Skip(*pBytes);
		if(uKind == 5)
		{
			pDefault = *ppCode;
			uDefaultBytes = *pBytes;
		}
		else if(Reader.IsOK() && uAddress >= uStart && uAddress < uEnd)
		{
			return true;
		}
	}
}

bool DebugFile::FindPlace(const DIE &Variable, ui64 uAddress, const PLACECONTEXT *pContext, PLACE *pOut) const
{
	memset(pOut, 0, sizeof(*pOut));
	ATTRIBUTE Location;
	if(this->Get(Variable, DW_AT_CONSTVALUE, &Location))
	{
		pOut->eKind = Location.pBlock ? PLACE_BYTES : PLACE_VALUE;
		pOut->uNumber = Location.uNumber;
		pOut->pBytes = Location.pBlock;
		pOut->uBytes = Location.uBytes;
		return true;
	}
	if(!this->Get(Variable, DW_AT_LOCATION, &Location))
	{
		DIE Origin;
		return this->Follow(Variable, DW_AT_ABSTRACTORIGIN, &Origin) && this->FindPlace(Origin, uAddress, pContext, pOut);
	}
	const byte *pCode = Location.pBlock;
	uint uBytes = Location.uBytes;
	if(!pCode && !this->FindList(Variable, Location, uAddress, &pCode, &uBytes))
	{
		return false;
	}
	return uBytes && this->Evaluate(pCode, uBytes, pContext, pOut);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//.eh_frame

//An address in the way that the encoding says. uPlace is where it is in the section.
static ui64 ReadEncoded(DebugReader *pReader, uint uEncoding, ui64 uSection)
{
	const ui64 uHere = uSection + pReader->Place();
	ui64 uValue;
	switch(uEncoding & 0x0F)
	{
		case 0x01: uValue = pReader->Unsigned(); break;
		case 0x02: uValue = pReader->Number(2); break;
		case 0x03: uValue = pReader->Number(4); break;
		case 0x09: uValue = (ui64)pReader->SignedAny(); break;
		case 0x0A: uValue = (ui64)pReader->Signed(2); break;
		case 0x0B: uValue = (ui64)pReader->Signed(4); break;
		default: uValue = pReader->Number(8); break;
	}
	return ((uEncoding & 0x70) == 0x10) ? uValue + uHere : uValue;
}

bool DebugFile::ReadCommon(uint uOffset, FRAMECOMMON *pOut) const
{
	const SECTIONDATA &Data = this->Sections[SECTION_FRAME];
	DebugReader Reader(Data.pData, Data.uBytes, uOffset);
	bool b64;
	const ui64 uLength = Reader.Length(&b64);
	if(!Reader.IsOK() || uLength > Data.uBytes - Reader.Place())
	{
		return false;
	}
	memset(pOut, 0, sizeof(*pOut));
	pOut->uCodeEnd = Reader.Place() + (uint)uLength;
	Reader.Skip(4);
	const uint uVersion = (uint)Reader.Number(1);
	const char *sAugmentation = Reader.Text();
	pOut->uCodeFactor = Reader.Unsigned();
	pOut->iDataFactor = Reader.SignedAny();
	pOut->uReturnRegister = (uint)((uVersion == 1) ? Reader.Number(1) : Reader.Unsigned());
	if(*sAugmentation == 'z')
	{
		pOut->bAugmented = true;
		const ui64 uBytes = Reader.Unsigned();
		const uint uEnd = Reader.Place() + (uint)uBytes;
		for(sAugmentation++; *sAugmentation; sAugmentation++)
		{
			switch(*sAugmentation)
			{
				case 'R': pOut->uEncoding = (uint)Reader.Number(1); break;
				case 'L': Reader.Skip(1); break;
				case 'P':
				{
					const uint uEncoding = (uint)Reader.Number(1);
					(void)ReadEncoded(&Reader, uEncoding, Data.uAddress);
					break;
				}
			}
		}
		pOut->uCode = uEnd;
	}
	else{
		pOut->uCode = Reader.Place();
	}
	return Reader.IsOK() && pOut->uCode <= pOut->uCodeEnd;
}

void DebugFile::ReadFrames(void)
{
	const SECTIONDATA &Data = this->Sections[SECTION_FRAME];
	DebugReader Reader(Data.pData, Data.uBytes);
	FRAMECOMMON Common;
	uint uCommon = ~0u;
	struct Compare {
		static int Starts(const DEBUGFRAME &First, const DEBUGFRAME &Second)
		{
			return (First.uStart < Second.uStart) ? -1 : (First.uStart > Second.uStart) ? 1 : 0;
		}
	};
	while(!Reader.AtEnd())
	{
		bool b64;
		const ui64 uLength = Reader.Length(&b64);
		if(!uLength || !Reader.IsOK() || uLength > Data.uBytes - Reader.Place())
		{
			break;
		}
		const uint uHere = Reader.Place();
		const uint uEnd = uHere + (uint)uLength;
		const uint uId = (uint)Reader.Number(4);
		if(uId && uId <= uHere)
		{
			if(uCommon != uHere - uId)
			{
				uCommon = uHere - uId;
				if(!this->ReadCommon(uCommon, &Common))
				{
					break;
				}
			}
			DEBUGFRAME Frame;
			Frame.uCommon = uCommon;
			Frame.uStart = ReadEncoded(&Reader, Common.uEncoding, Data.uAddress);
			Frame.uEnd = Frame.uStart + ReadEncoded(&Reader, Common.uEncoding & 0x0F, 0);
			if(Common.bAugmented)
			{
				Reader.Skip(Reader.Unsigned());
			}
			Frame.uCode = Reader.Place();
			Frame.uCodeEnd = uEnd;
			if(Reader.IsOK() && Frame.uCode <= uEnd)
			{
				this->Frames.Add(Frame);
			}
		}
		Reader = DebugReader(Data.pData, Data.uBytes, uEnd);
	}
	this->Frames.Sort(Compare::Starts);
}

//Executes the instructions that change the rules, up to the one for uAddress.
bool DebugFile::RunFrameCode(uint uCode, uint uEnd, ui64 uLocation, ui64 uAddress, const FRAMECOMMON *pCommon, FRAMERULES *pRules, const FRAMERULES *pFirst) const
{
	FRAMERULES Remembered[MAX_REMEMBERED];
	uint uRemembered = 0;
	const SECTIONDATA &Data = this->Sections[SECTION_FRAME];
	DebugReader Reader(Data.pData, uEnd, uCode);
	while(!Reader.AtEnd() && Reader.IsOK())
	{
		const uint uByte = (uint)Reader.Number(1);
		const uint uSmall = uByte & 0x3F;
		uint uRegister = FRAME_REGISTERS;
		FRAMERULE Rule;
		memset(&Rule, 0, sizeof(Rule));
		switch(uByte & 0xC0)
		{
			case 0x40:																		//advance_loc
				uLocation += uSmall * pCommon->uCodeFactor;
				break;
			case 0x80:																		//offset
				uRegister = uSmall;
				Rule.eKind = RULE_AT;
				Rule.iOffset = (si64)Reader.Unsigned() * pCommon->iDataFactor;
				break;
			case 0xC0:																		//restore
				uRegister = uSmall;
				if(pFirst && uRegister < FRAME_REGISTERS)
				{
					Rule = pFirst->Registers[uRegister];
				}
				break;
			default:
				switch(uByte)
				{
					case 0x00: break;
					case 0x01: uLocation = ReadEncoded(&Reader, pCommon->uEncoding, Data.uAddress); break;
					case 0x02: uLocation += Reader.Number(1) * pCommon->uCodeFactor; break;
					case 0x03: uLocation += Reader.Number(2) * pCommon->uCodeFactor; break;
					case 0x04: uLocation += Reader.Number(4) * pCommon->uCodeFactor; break;
					case 0x05: uRegister = (uint)Reader.Unsigned(); Rule.eKind = RULE_AT; Rule.iOffset = (si64)Reader.Unsigned() * pCommon->iDataFactor; break;
					case 0x06:
						uRegister = (uint)Reader.Unsigned();
						if(pFirst && uRegister < FRAME_REGISTERS)
						{
							Rule = pFirst->Registers[uRegister];
						}
						break;
					case 0x07: uRegister = (uint)Reader.Unsigned(); Rule.eKind = RULE_UNKNOWN; break;
					case 0x08: uRegister = (uint)Reader.Unsigned(); break;
					case 0x09: uRegister = (uint)Reader.Unsigned(); Rule.eKind = RULE_REGISTER; Rule.iOffset = (si64)Reader.Unsigned(); break;
					case 0x0A:
						if(uRemembered == MAX_REMEMBERED)
						{
							return false;
						}
						Remembered[uRemembered++] = *pRules;
						break;
					case 0x0B:
						if(!uRemembered)
						{
							return false;
						}
						*pRules = Remembered[--uRemembered];
						break;
					case 0x0C: pRules->uCfaRegister = (uint)Reader.Unsigned(); pRules->iCfaOffset = (si64)Reader.Unsigned(); pRules->pCfaCode = NULL; break;
					case 0x0D: pRules->uCfaRegister = (uint)Reader.Unsigned(); pRules->pCfaCode = NULL; break;
					case 0x0E: pRules->iCfaOffset = (si64)Reader.Unsigned(); break;
					case 0x0F:
						pRules->uCfaBytes = (uint)Reader.Unsigned();
						pRules->pCfaCode = Reader.Here();
						Reader.Skip(pRules->uCfaBytes);
						break;
					case 0x10: case 0x16:
						uRegister = (uint)Reader.Unsigned();
						Rule.eKind = (uByte == 0x10) ? RULE_AT_CODE : RULE_IS_CODE;
						Rule.iOffset = (si64)Reader.Unsigned();
						Rule.pCode = Reader.Here();
						Reader.Skip((ui64)Rule.iOffset);
						break;
					case 0x11: uRegister = (uint)Reader.Unsigned(); Rule.eKind = RULE_AT; Rule.iOffset = Reader.SignedAny() * pCommon->iDataFactor; break;
					case 0x12: pRules->uCfaRegister = (uint)Reader.Unsigned(); pRules->iCfaOffset = Reader.SignedAny() * pCommon->iDataFactor; pRules->pCfaCode = NULL; break;
					case 0x13: pRules->iCfaOffset = Reader.SignedAny() * pCommon->iDataFactor; break;
					case 0x14: uRegister = (uint)Reader.Unsigned(); Rule.eKind = RULE_IS; Rule.iOffset = (si64)Reader.Unsigned() * pCommon->iDataFactor; break;
					case 0x15: uRegister = (uint)Reader.Unsigned(); Rule.eKind = RULE_IS; Rule.iOffset = Reader.SignedAny() * pCommon->iDataFactor; break;
					case 0x2E: (void)Reader.Unsigned(); break;								//GNU_args_size
					default: return false;
				}
				break;
		}
		if(uLocation > uAddress)
		{
			break;
		}
		if(uRegister < FRAME_REGISTERS)
		{
			pRules->Registers[uRegister] = Rule;
		}
	}
	return Reader.IsOK();
}

bool DebugFile::UnwindWithFrames(REGISTERSET *pRegisters, ui64 uAddress, DebugMemory *pMemory, ui64 *pCfa) const
{
	int iLow = -1, iHigh = (int)this->Frames.Count();
	while(iLow + 1 < iHigh)
	{
		const int iMiddle = (iLow + iHigh) / 2;
		if(this->Frames[iMiddle].uStart <= uAddress)
		{
			iLow = iMiddle;
		}
		else{
			iHigh = iMiddle;
		}
	}
	if(iLow < 0 || uAddress >= this->Frames[iLow].uEnd)
	{
		return false;
	}
	const DEBUGFRAME &Frame = this->Frames[iLow];
	FRAMECOMMON Common;
	FRAMERULES Rules, First;
	memset(&Rules, 0, sizeof(Rules));
	if(!this->ReadCommon(Frame.uCommon, &Common) || !this->RunFrameCode(Common.uCode, Common.uCodeEnd, 0, ~(ui64)0, &Common, &Rules, NULL))
	{
		return false;
	}
	First = Rules;
	if(!this->RunFrameCode(Frame.uCode, Frame.uCodeEnd, Frame.uStart, uAddress, &Common, &Rules, &First))
	{
		return false;
	}

	PLACECONTEXT Context;
	memset(&Context, 0, sizeof(Context));
	Context.pMemory = pMemory;
	Context.pRegisters = pRegisters;
	PLACE Place;
	ui64 uCfa;
	if(Rules.pCfaCode)
	{
		if(!this->Evaluate(Rules.pCfaCode, Rules.uCfaBytes, &Context, &Place) || Place.eKind != PLACE_MEMORY)
		{
			return false;
		}
		uCfa = Place.uNumber;
	}
	else{
		if(Rules.uCfaRegister >= FRAME_REGISTERS || !pRegisters->bKnown[Rules.uCfaRegister])
		{
			return false;
		}
		uCfa = pRegisters->uValue[Rules.uCfaRegister] + Rules.iCfaOffset;
	}

	REGISTERSET Caller = *pRegisters;
	for(uint uRegister = 0; uRegister < FRAME_REGISTERS; uRegister++)
	{
		const FRAMERULE &Rule = Rules.Registers[uRegister];
		ui64 *pValue = &Caller.uValue[uRegister];
		bool bKnown = pRegisters->bKnown[uRegister];
		switch(Rule.eKind)
		{
			case RULE_SAME: break;
			case RULE_UNKNOWN: bKnown = false; break;
			case RULE_AT: bKnown = pMemory->ReadAddress(uCfa + Rule.iOffset, pValue); break;
			case RULE_IS: *pValue = uCfa + Rule.iOffset; bKnown = true; break;
			case RULE_REGISTER:
				bKnown = Rule.iOffset >= 0 && Rule.iOffset < FRAME_REGISTERS && pRegisters->bKnown[Rule.iOffset];
				*pValue = bKnown ? pRegisters->uValue[Rule.iOffset] : 0;
				break;
			case RULE_AT_CODE:
			case RULE_IS_CODE:
				Context.pFirst = &uCfa;
				bKnown = this->Evaluate(Rule.pCode, (uint)Rule.iOffset, &Context, &Place) && Place.eKind == PLACE_MEMORY;
				*pValue = Place.uNumber;
				if(bKnown && Rule.eKind == RULE_AT_CODE)
				{
					bKnown = pMemory->ReadAddress(Place.uNumber, pValue);
				}
				break;
		}
		Caller.bKnown[uRegister] = bKnown;
	}
	if(Rules.Registers[REGISTER_RSP].eKind == RULE_SAME)
	{
		Caller.uValue[REGISTER_RSP] = uCfa;
		Caller.bKnown[REGISTER_RSP] = true;
	}
	*pRegisters = Caller;
	*pCfa = uCfa;
	return Caller.bKnown[REGISTER_ADDRESS] && Rules.Registers[REGISTER_ADDRESS].eKind != RULE_SAME;
}

bool DebugFile::UnwindWithRbp(REGISTERSET *pRegisters, ui64 uAddress, bool bCall, DebugMemory *pMemory, ui64 *pCfa) const
{
	const ui64 uRsp = pRegisters->uValue[REGISTER_RSP];
	const ui64 uRbp = pRegisters->uValue[REGISTER_RBP];
	ui64 uReturnAt = uRbp + 8;
	bool bFrame = true;
	if(!bCall)
	{
		//In the first two instructions, and at the last one, rbp is that of the caller.
		uint uOffset = ~0u;
		if(this->FunctionName(uAddress, &uOffset).IsEmpty())
		{
			uOffset = ~0u;
		}
		byte Code[5] = { 0 };	//push rbp; mov rbp, rsp
		byte Here = 0;
		(void)pMemory->ReadMemory(uAddress + this->uBase - ((uOffset <= 1) ? uOffset : 0), Code, sizeof(Code));
		(void)pMemory->ReadMemory(uAddress + this->uBase, &Here, 1);
		const bool bLinkage = this->IsLinkage(uAddress);
		if(uOffset == 0 || Here == 0xC3 || bLinkage)
		{
			uReturnAt = uRsp;
			bFrame = false;
		}
		else if(uOffset == 1 && Code[0] == 0x55)
		{
			uReturnAt = uRsp + 8;
			bFrame = false;
		}
	}
	ui64 uReturn, uOldRbp = uRbp;
	if(!pRegisters->bKnown[REGISTER_RSP] || (bFrame && (!pRegisters->bKnown[REGISTER_RBP] || uRbp < uRsp || !pMemory->ReadAddress(uRbp, &uOldRbp)))
		|| !pMemory->ReadAddress(uReturnAt, &uReturn) || !uReturn)
	{
		return false;
	}
	for(uint uRegister = REGISTER_ADDRESS + 1; uRegister < REGISTERS; uRegister++)
	{
		pRegisters->bKnown[uRegister] = false;
	}
	pRegisters->uValue[REGISTER_ADDRESS] = uReturn;
	pRegisters->uValue[REGISTER_RBP] = uOldRbp;
	pRegisters->uValue[REGISTER_RSP] = uReturnAt + 8;
	*pCfa = uReturnAt + 8;
	return true;
}

bool DebugFile::Unwind(REGISTERSET *pRegisters, bool bCall, DebugMemory *pMemory, ui64 *pCfa) const
{
	//A call can be the last instruction of a function, so its return address is already in the next one.
	const ui64 uAddress = pRegisters->uValue[REGISTER_ADDRESS] - this->uBase - (bCall ? 1 : 0);
	return this->UnwindWithFrames(pRegisters, uAddress, pMemory, pCfa) || this->UnwindWithRbp(pRegisters, uAddress, bCall, pMemory, pCfa);
}

bool DebugFile::FindFrame(const REGISTERSET *pRegisters, bool bCall, DebugMemory *pMemory, ui64 *pCfa) const
{
	REGISTERSET Caller = *pRegisters;
	return this->Unwind(&Caller, bCall, pMemory, pCfa);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
