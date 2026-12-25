////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DEBUGEXPRESSION_CPP_
#define _DEBUGEXPRESSION_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Reads an expression of C++ and calculates its value. See DebugValue.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"

#include "DebugValue.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_NESTING			100			//Parentheses in parentheses.
#define MAX_ELEMENTS		1000		//For "pointer,1000".

//The names of the registers in the order of DWARF.
static const char * const gRegisterNames[] = { "rax", "rdx", "rcx", "rbx", "rsi", "rdi", "rbp", "rsp", "r8", "r9", "r10", "r11", "r12", "r13", "r14", "r15", "rip" };

//The operators that have two operands, by how strong they are. In a level, longer ones go first.
static const char * const gOperators[][5] = {
	{ "||" }, { "&&" }, { "|" }, { "^" }, { "&" }, { "==", "!=" }, { "<=", ">=", "<", ">" }, { "<<", ">>" }, { "+", "-" }, { "*", "/", "%" }
};
#define OPERATOR_LEVELS		(sizeof(gOperators) / sizeof(gOperators[0]))

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ValueReader::SkipSpaces(void)
{
	while(*this->sNext == ' ' || *this->sNext == '\t')
	{
		this->sNext++;
	}
}

static bool IsNameCharacter(char cChar)
{
	return isalnum(cChar) || cChar == '_';
}

bool ValueReader::Take(const char *sText)
{
	this->SkipSpaces();
	const uint uLength = strlen(sText);
	if(strncmp(this->sNext, sText, uLength) != 0 || (IsNameCharacter(sText[0]) && IsNameCharacter(this->sNext[uLength])))
	{
		return false;
	}
	this->sNext += uLength;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool ValueReader::Evaluate(const char *sExpression, bool bChange, DEBUGVALUE *pOut)
{
	this->sNext = sExpression;
	this->bChange = bChange;
	this->Error = "";
	this->uNesting = 0;
	memset(&pOut->Type, 0, sizeof(pOut->Type));
	bool bOK = this->ParseAssignment(pOut);
	this->SkipSpaces();
	bool bHex = false;
	if(bOK && *this->sNext == ',')
	{
		this->sNext++;
		if(this->Take("x"))
		{
			bHex = true;
		}
		else{
			DEBUGVALUE Count;
			ui64 uCount = 0;
			DEBUGTYPE Target;
			ui64 uAddress;
			bOK = this->ParseNumber(&Count) && this->ToAddress(Count, &uCount);
			if(bOK && (!uCount || uCount > MAX_ELEMENTS))
			{
				bOK = this->Fail("The number after \",\" can be 1 to %d.", MAX_ELEMENTS);
			}
			const TYPEKIND eKind = this->KindOf(pOut->Type);
			if(bOK && ((eKind != TYPE_POINTER && eKind != TYPE_ARRAY) || !this->TargetOf(pOut->Type, &Target)))
			{
				bOK = this->Fail("Only a pointer or an array can have a number after \",\".");
			}
			if(bOK && this->ToAddress(*pOut, &uAddress))
			{
				if(Target.uArray)
				{
					bOK = this->Fail("Only one number is possible.");
				}
				else{
					Target.uArray = uCount;
					(void)this->AtAddress(Target, uAddress, pOut);
				}
			}
		}
	}
	this->SkipSpaces();
	if(bOK && *this->sNext)
	{
		bOK = this->Fail("\"%s\" is not possible here.", this->sNext);
	}
	bOK = bOK && this->Error.IsEmpty();
	pOut->Name = sExpression;
	pOut->Expression = sExpression;
	pOut->bHex = bHex;
	pOut->Error = bOK ? String() : this->Error.IsEmpty() ? String("This is not an expression.") : this->Error;
	if(!bOK)
	{
		pOut->TypeName = "";
	}
	this->Error = "";
	return bOK;
}

bool ValueReader::ParseAssignment(DEBUGVALUE *pOut)
{
	if(!this->ParseBinary(0, pOut))
	{
		return false;
	}
	this->SkipSpaces();
	if(this->sNext[0] != '=' || this->sNext[1] == '=')
	{
		return true;
	}
	if(!this->bChange)
	{
		return this->Fail("This would change it: that is only possible in Quick Watch.");
	}
	this->sNext++;
	DEBUGVALUE Source;
	return this->ParseAssignment(&Source) && this->Assign(pOut, Source);
}

bool ValueReader::ParseBinary(uint uLevel, DEBUGVALUE *pOut)
{
	if(uLevel == OPERATOR_LEVELS)
	{
		return this->ParseUnary(pOut);
	}
	if(!this->ParseBinary(uLevel + 1, pOut))
	{
		return false;
	}
	for(;;)
	{
		this->SkipSpaces();
		const char *sOperator = NULL;
		for(uint uOperator = 0; uOperator < 5 && gOperators[uLevel][uOperator] && !sOperator; uOperator++)
		{
			const char *sText = gOperators[uLevel][uOperator];
			const uint uLength = strlen(sText);
			//"&&" is not "&", "<<" is not "<", and "a += 1" is nothing.
			if(strncmp(this->sNext, sText, uLength) == 0 && !(uLength == 1 && (this->sNext[1] == sText[0] || this->sNext[1] == '=')))
			{
				sOperator = sText;
			}
		}
		if(!sOperator)
		{
			return true;
		}
		this->sNext += strlen(sOperator);
		const DEBUGVALUE Left = *pOut;
		DEBUGVALUE Right;
		if(!this->ParseBinary(uLevel + 1, &Right) || !this->Calculate(sOperator, Left, Right, pOut))
		{
			return false;
		}
	}
}

bool ValueReader::Calculate(const char *sOperator, const DEBUGVALUE &Left, const DEBUGVALUE &Right, DEBUGVALUE *pOut)
{
	const char cFirst = sOperator[0];
	const bool bDouble = sOperator[1] == cFirst;		//"&&", "||", "<<", ">>" and "=="
	const bool bEqual = sOperator[1] == '=';
	NUMBER A, B;
	if(!this->ToNumber(Left, &A) || !this->ToNumber(Right, &B))
	{
		return false;
	}

	//Pointers go on by the size of what they point to.
	const TYPEKIND eLeft = this->KindOf(Left.Type);
	const TYPEKIND eRight = this->KindOf(Right.Type);
	const bool bLeft = eLeft == TYPE_POINTER || eLeft == TYPE_ARRAY;
	const bool bRight = eRight == TYPE_POINTER || eRight == TYPE_ARRAY;
	if((bLeft || bRight) && (cFirst == '+' || cFirst == '-'))
	{
		const DEBUGVALUE &Pointer = bLeft ? Left : Right;
		DEBUGTYPE Target;
		const ui64 uSize = this->TargetOf(Pointer.Type, &Target) ? this->SizeOf(Target) : 1;
		if(!uSize || (bLeft && bRight && cFirst == '+') || (!bLeft && cFirst == '-') || A.bFloat || B.bFloat)
		{
			return this->Fail("This is not possible with a pointer.");
		}
		if(bLeft && bRight)
		{
			A.uValue = (ui64)((si64)(A.uValue - B.uValue) / (si64)uSize);
			A.bUnsigned = false;
			*pOut = this->FromNumber(A);
			return true;
		}
		const ui64 uAddress = bLeft ? A.uValue + ((cFirst == '+') ? B.uValue : -B.uValue) * uSize : B.uValue + A.uValue * uSize;
		DEBUGTYPE Type = Pointer.Type;
		if((bLeft ? eLeft : eRight) == TYPE_ARRAY)
		{
			if(Target.uArray || (Target.pFile && !Target.uPointers && Target.Die.uTag == DW_TAG_ARRAY && Target.uBasic))
			{
				return this->Fail("Use [] for an array of arrays.");
			}
			Type = PointerTo(Target);
		}
		NUMBER Address = A;
		Address.uValue = uAddress;
		*pOut = this->FromNumber(Address);
		this->SetType(pOut, Type);
		return true;
	}

	NUMBER Result;
	memset(&Result, 0, sizeof(Result));
	if((cFirst == '&' || cFirst == '|') && bDouble)
	{
		const bool bA = A.bFloat ? A.fValue != 0 : A.uValue != 0;
		const bool bB = B.bFloat ? B.fValue != 0 : B.uValue != 0;
		Result.uValue = (cFirst == '&') ? bA && bB : bA || bB;
		*pOut = this->FromNumber(Result);
		this->SetType(pOut, Basic("bool"));
		return true;
	}
	const bool bCompare = bEqual || ((cFirst == '<' || cFirst == '>') && !bDouble);
	if(A.bFloat || B.bFloat)
	{
		const double fA = A.bFloat ? A.fValue : A.bUnsigned ? (double)A.uValue : (double)(si64)A.uValue;
		const double fB = B.bFloat ? B.fValue : B.bUnsigned ? (double)B.uValue : (double)(si64)B.uValue;
		if(bCompare)
		{
			Result.uValue = (cFirst == '=') ? fA == fB : (cFirst == '!') ? fA != fB : (cFirst == '<') ? (bEqual ? fA <= fB : fA < fB) : bEqual ? fA >= fB : fA > fB;
			*pOut = this->FromNumber(Result);
			this->SetType(pOut, Basic("bool"));
			return true;
		}
		Result.bFloat = true;
		switch(cFirst)
		{
			case '+': Result.fValue = fA + fB; break;
			case '-': Result.fValue = fA - fB; break;
			case '*': Result.fValue = fA * fB; break;
			case '/': Result.fValue = fA / fB; break;
			default: return this->Fail("\"%s\" is not possible with a floating point number.", sOperator);
		}
		*pOut = this->FromNumber(Result);
		return true;
	}

	Result.b64 = A.b64 || B.b64;
	Result.bUnsigned = (A.bUnsigned && (A.b64 || !Result.b64)) || (B.bUnsigned && (B.b64 || !Result.b64));
	if(Result.bUnsigned && !Result.b64)
	{
		A.uValue = (uint)A.uValue;
		B.uValue = (uint)B.uValue;
	}
	const si64 iA = (si64)A.uValue, iB = (si64)B.uValue;
	if(bCompare)
	{
		const bool bLess = Result.bUnsigned ? A.uValue < B.uValue : iA < iB;
		const bool bSame = A.uValue == B.uValue;
		Result.uValue = (cFirst == '=') ? bSame : (cFirst == '!') ? !bSame : (cFirst == '<') ? bLess || (bEqual && bSame) : (!bLess && !bSame) || (bEqual && bSame);
		Result.b64 = Result.bUnsigned = false;
		*pOut = this->FromNumber(Result);
		this->SetType(pOut, Basic("bool"));
		return true;
	}
	if((cFirst == '/' || cFirst == '%') && !B.uValue)
	{
		return this->Fail("It divides by zero.");
	}
	switch(cFirst)
	{
		case '+': Result.uValue = A.uValue + B.uValue; break;
		case '-': Result.uValue = A.uValue - B.uValue; break;
		case '*': Result.uValue = A.uValue * B.uValue; break;
		case '/': Result.uValue = Result.bUnsigned ? A.uValue / B.uValue : (iB == -1) ? -A.uValue : (ui64)(iA / iB); break;
		case '%': Result.uValue = Result.bUnsigned ? A.uValue % B.uValue : (iB == -1) ? 0 : (ui64)(iA % iB); break;
		case '&': Result.uValue = A.uValue & B.uValue; break;
		case '|': Result.uValue = A.uValue | B.uValue; break;
		case '^': Result.uValue = A.uValue ^ B.uValue; break;
		case '<': Result.uValue = (B.uValue < 64) ? A.uValue << B.uValue : 0; break;
		default: Result.uValue = (B.uValue >= 64) ? 0 : A.bUnsigned ? A.uValue >> B.uValue : (ui64)(iA >> B.uValue); break;
	}
	if(!Result.b64)
	{
		Result.uValue = Result.bUnsigned ? (ui64)(uint)Result.uValue : (ui64)(si64)(int)Result.uValue;
	}
	*pOut = this->FromNumber(Result);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool ValueReader::ParseUnary(DEBUGVALUE *pOut)
{
	if(++this->uNesting > MAX_NESTING)
	{
		return this->Fail("The expression is too long.");
	}
	bool bOK = false;
	this->SkipSpaces();
	const char cFirst = *this->sNext;
	const char *sBefore = this->sNext;
	DEBUGVALUE Operand;
	NUMBER Number;
	if((cFirst == '-' && this->sNext[1] != '-') || (cFirst == '+' && this->sNext[1] != '+') || cFirst == '!' || cFirst == '~')
	{
		this->sNext++;
		bOK = this->ParseUnary(&Operand) && this->ToNumber(Operand, &Number);
		if(bOK && cFirst == '!')
		{
			Number.uValue = Number.bFloat ? Number.fValue == 0 : Number.uValue == 0;
			Number.bFloat = Number.b64 = Number.bUnsigned = false;
			*pOut = this->FromNumber(Number);
			this->SetType(pOut, Basic("bool"));
		}
		else if(bOK)
		{
			if(cFirst == '-')
			{
				Number.fValue = -Number.fValue;
				Number.uValue = -Number.uValue;
			}
			else if(cFirst == '~')
			{
				Number.uValue = ~Number.uValue;
				bOK = !Number.bFloat || this->Fail("\"~\" is not possible with a floating point number.");
			}
			Number.uValue = (Number.b64 || Number.bFloat) ? Number.uValue : Number.bUnsigned ? (ui64)(uint)Number.uValue : (ui64)(si64)(int)Number.uValue;
			*pOut = this->FromNumber(Number);
		}
	}
	else if(cFirst == '*')
	{
		this->sNext++;
		ui64 uAddress;
		DEBUGTYPE Target;
		bOK = this->ParseUnary(&Operand);
		const TYPEKIND eKind = bOK ? this->KindOf(Operand.Type) : TYPE_VOID;
		if(bOK && ((eKind != TYPE_POINTER && eKind != TYPE_ARRAY) || !this->TargetOf(Operand.Type, &Target)))
		{
			bOK = this->Fail("\"*\" needs a pointer, and this is %s.", Operand.TypeName.Text());
		}
		bOK = bOK && this->ToAddress(Operand, &uAddress) && this->AtAddress(Target, uAddress, pOut);
	}
	else if(cFirst == '&' && this->sNext[1] != '&')
	{
		this->sNext++;
		bOK = this->ParseUnary(&Operand) && (Operand.bMemory || this->Fail("It is not in the memory, so it has no address."));
		if(bOK)
		{
			memset(&Number, 0, sizeof(Number));
			Number.uValue = Operand.uAddress;
			Number.b64 = Number.bUnsigned = true;
			*pOut = this->FromNumber(Number);
			this->SetType(pOut, PointerTo(Operand.Type));
		}
	}
	else if(this->Take("sizeof"))
	{
		DEBUGTYPE Type;
		const char *sOperand = this->sNext;
		bOK = this->Take("(") && this->ParseType(&Type) && this->Take(")");
		if(!bOK)
		{
			this->sNext = sOperand;
			this->Error = "";
			bOK = this->ParseUnary(&Operand);
			Type = Operand.Type;
		}
		if(bOK)
		{
			memset(&Number, 0, sizeof(Number));
			Number.uValue = this->SizeOf(Type);
			Number.b64 = Number.bUnsigned = true;
			*pOut = this->FromNumber(Number);
		}
	}
	else{
		//"(Shape *)pItem" or "(a + b)".
		DEBUGTYPE Type;
		if(this->Take("(") && this->ParseType(&Type) && this->Take(")") && (this->SkipSpaces(), true)
			&& (IsNameCharacter(*this->sNext) || *this->sNext == '(' || *this->sNext == '*' || *this->sNext == '&' || *this->sNext == '-' || *this->sNext == '$'
			|| *this->sNext == '!' || *this->sNext == '~' || *this->sNext == '\''))
		{
			bOK = this->ParseUnary(&Operand);
			const TYPEKIND eKind = this->KindOf(Type);
			if(bOK && this->KindOf(Operand.Type) == TYPE_CLASS && eKind == TYPE_CLASS)
			{
				*pOut = Operand;
				this->SetType(pOut, Type);
			}
			else if(bOK && (eKind == TYPE_CLASS || eKind == TYPE_ARRAY || eKind == TYPE_OTHER || eKind == TYPE_VOID || eKind == TYPE_FUNCTION || eKind == TYPE_REFERENCE))
			{
				bOK = this->Fail("Nothing can be changed to %s.", this->NameOf(Type).Text());
			}
			else if(bOK && this->ToNumber(Operand, &Number))
			{
				DEBUGVALUE Value = this->FromNumber(Number);
				const ui64 uSize = this->SizeOf(Type);
				if(eKind == TYPE_FLOAT)
				{
					const double fValue = Number.bFloat ? Number.fValue : Number.bUnsigned ? (double)Number.uValue : (double)(si64)Number.uValue;
					const float fSmall = (float)fValue;
					memcpy(Value.Data, (uSize == 4) ? (const void *)&fSmall : (const void *)&fValue, (uSize == 4) ? 4 : 8);
				}
				else{
					const ui64 uValue = (eKind == TYPE_BOOL) ? (Number.bFloat ? Number.fValue != 0 : Number.uValue != 0) : Number.bFloat ? (ui64)(si64)Number.fValue : Number.uValue;
					memcpy(Value.Data, &uValue, sizeof(uValue));
				}
				*pOut = Value;
				this->SetType(pOut, Type);
			}
			else{
				bOK = false;
			}
		}
		else{
			this->sNext = sBefore;
			this->Error = "";
			bOK = this->ParsePostfix(pOut);
		}
	}
	this->uNesting--;
	return bOK;
}

bool ValueReader::ParsePostfix(DEBUGVALUE *pOut)
{
	if(!this->ParsePrimary(pOut))
	{
		return false;
	}
	for(;;)
	{
		this->SkipSpaces();
		ui64 uAddress;
		DEBUGTYPE Target;
		if(*this->sNext == '[')
		{
			this->sNext++;
			const DEBUGVALUE Array = *pOut;
			DEBUGVALUE Index;
			ui64 uIndex;
			if(!this->ParseBinary(0, &Index) || !this->ToAddress(Index, &uIndex))
			{
				return false;
			}
			if(!this->Take("]"))
			{
				return this->Fail("There is a \"]\" missing.");
			}
			const TYPEKIND eKind = this->KindOf(Array.Type);
			ui64 uCount;
			if(eKind == TYPE_CLASS && this->ElementsOfVector(Array, &Target, &uAddress, &uCount))
			{
				if(uIndex >= uCount)
				{
					return this->Fail("It has only %llu items.", uCount);
				}
			}
			else if((eKind != TYPE_POINTER && eKind != TYPE_ARRAY) || !this->TargetOf(Array.Type, &Target))
			{
				return this->Fail("\"[]\" needs a pointer or an array, and this is %s.", Array.TypeName.Text());
			}
			else if(!this->ToAddress(Array, &uAddress))
			{
				return false;
			}
			if(!this->AtAddress(Target, uAddress + uIndex * this->SizeOf(Target), pOut))
			{
				return false;
			}
		}
		else if(*this->sNext == '.' || (this->sNext[0] == '-' && this->sNext[1] == '>'))
		{
			this->sNext += (*this->sNext == '.') ? 1 : 2;
			//Either works for both, because it is clear what is meant.
			if(this->KindOf(pOut->Type) == TYPE_POINTER)
			{
				const DEBUGVALUE Pointer = *pOut;
				if(!this->TargetOf(Pointer.Type, &Target) || !this->ToAddress(Pointer, &uAddress))
				{
					return this->Fail("%s has no members.", Pointer.TypeName.Text());
				}
				if(!uAddress)
				{
					return this->Fail("The pointer is NULL.");
				}
				(void)this->AtAddress(Target, uAddress, pOut);
			}
			String Name;
			this->SkipSpaces();
			while(IsNameCharacter(*this->sNext))
			{
				Name += *this->sNext++;
			}
			const DEBUGVALUE Object = *pOut;
			if(this->KindOf(Object.Type) != TYPE_CLASS)
			{
				return this->Fail("%s has no members.", Object.TypeName.Text());
			}
			if(!this->FindMember(Object, Object.Type, 0, Name.Text(), pOut, 0))
			{
				return this->Fail("%s has no member \"%s\".", Object.TypeName.Text(), Name.Text());
			}
		}
		else if(*this->sNext == '(')
		{
			return this->Fail("The debugger can not call functions.");
		}
		else{
			return true;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//"Shapes::Circle<int>::iCount". The "<" only counts when the name with it exists, otherwise it is an operator.
bool ValueReader::ParseName(String *pOut)
{
	this->SkipSpaces();
	const char *sText = this->sNext;
	*pOut = "";
	if(sText[0] == ':' && sText[1] == ':')
	{
		sText += 2;
	}
	if(!IsNameCharacter(*sText) && *sText != '$')
	{
		return false;
	}
	for(;;)
	{
		if(*sText == '$')
		{
			*pOut += *sText++;
		}
		while(IsNameCharacter(*sText))
		{
			*pOut += *sText++;
		}
		if(*sText == '<')
		{
			uint uDepth = 0;
			const char *sEnd = sText;
			do
			{
				uDepth += (*sEnd == '<') ? 1 : (*sEnd == '>') ? -1 : 0;
				sEnd++;
			} while(*sEnd && uDepth);
			const String Full = *pOut + String(sText, (uint)(sEnd - sText));
			DEBUGTYPE Type;
			if(!uDepth && (this->FindType(Full.Text(), &Type) || (sEnd[0] == ':' && sEnd[1] == ':')))
			{
				*pOut = Full;
				sText = sEnd;
			}
		}
		if(sText[0] != ':' || sText[1] != ':' || !IsNameCharacter(sText[2]))
		{
			break;
		}
		*pOut += "::";
		sText += 2;
	}
	this->sNext = sText;
	return true;
}

//"const Shape *" or "unsigned int". False without an error if it is something else.
bool ValueReader::ParseType(DEBUGTYPE *pOut)
{
	bool bUnsigned = false, bSigned = false;
	uint uLongs = 0;
	String Name;
	for(;;)
	{
		if(this->Take("const") || this->Take("volatile") || this->Take("struct") || this->Take("class") || this->Take("enum") || this->Take("union"))
		{
			continue;
		}
		if(this->Take("unsigned"))
		{
			bUnsigned = true;
		}
		else if(this->Take("signed"))
		{
			bSigned = true;
		}
		else if(this->Take("long"))
		{
			uLongs++;
		}
		else{
			const char *sBefore = this->sNext;
			String Next;
			if(!Name.IsEmpty() || !this->ParseName(&Next))
			{
				break;
			}
			if((bUnsigned || bSigned || uLongs) && !Next.Is("int") && !Next.Is("char") && !Next.Is("short") && !Next.Is("double"))
			{
				this->sNext = sBefore;
				break;
			}
			Name = Next;
			if(Name.Is("short"))
			{
				(void)this->Take("int");
			}
		}
	}
	if(Name.IsEmpty() && !bUnsigned && !bSigned && !uLongs)
	{
		return false;
	}
	if(Name.IsEmpty() || Name.Is("int"))
	{
		Name = (uLongs > 1) ? "long long" : uLongs ? "long" : "int";
	}
	if(bUnsigned || (bSigned && Name.Is("char")))
	{
		Name = String(bUnsigned ? "unsigned " : "signed ") + Name;
	}
	*pOut = Basic(Name.Text());
	if(!pOut->uBasic && !Name.Is("void") && !this->FindType(Name.Text(), pOut))
	{
		//In the namespace or class of the function.
		String Scope = (this->pFile && this->pFrame->pFunction) ? this->pFile->FullName(this->pFrame->pFunction->Die) : String();
		bool bFound = false;
		while(!bFound && !Scope.IsEmpty())
		{
			int iEnd = LastIndexOf(Scope.Text(), ':');
			Scope = (iEnd > 0) ? Scope.Start(iEnd - 1) : String();
			bFound = !Scope.IsEmpty() && this->FindType((Scope + "::" + Name).Text(), pOut);
		}
		if(!bFound)
		{
			return false;
		}
	}
	for(;;)
	{
		if(this->Take("*"))
		{
			*pOut = PointerTo(*pOut);
		}
		else if(!this->Take("const"))
		{
			return true;
		}
	}
}

bool ValueReader::ParseNumber(DEBUGVALUE *pOut)
{
	this->SkipSpaces();
	const char *sText = this->sNext;
	NUMBER Number;
	memset(&Number, 0, sizeof(Number));
	if(!isdigit(*sText) && !(*sText == '.' && isdigit(sText[1])))
	{
		return this->Fail("There is a number missing.");
	}
	const bool bHex = sText[0] == '0' && (sText[1] == 'x' || sText[1] == 'X');
	if(bHex)
	{
		for(sText += 2; isxdigit(*sText); sText++)
		{
			const char cDigit = ToUpper(*sText);
			Number.uValue = Number.uValue * 16 + (isdigit(cDigit) ? cDigit - '0' : cDigit - 'A' + 10);
		}
	}
	else{
		for(; isdigit(*sText); sText++)
		{
			Number.uValue = Number.uValue * 10 + (*sText - '0');
			Number.fValue = Number.fValue * 10 + (*sText - '0');
		}
		if(*sText == '.')
		{
			Number.bFloat = true;
			double fPart = 0.1;
			for(sText++; isdigit(*sText); sText++, fPart /= 10)
			{
				Number.fValue += (*sText - '0') * fPart;
			}
		}
		if(*sText == 'f' || *sText == 'F')
		{
			sText++;
		}
	}
	for(; *sText == 'u' || *sText == 'U' || *sText == 'l' || *sText == 'L'; sText++)
	{
		Number.bUnsigned = Number.bUnsigned || ToUpper(*sText) == 'U';
		Number.b64 = Number.b64 || ToUpper(*sText) == 'L';
	}
	if(!Number.bFloat)
	{
		Number.b64 = Number.b64 || Number.uValue > ((bHex || Number.bUnsigned) ? 0xFFFFFFFFull : 0x7FFFFFFFull);
		Number.bUnsigned = Number.bUnsigned || (Number.b64 ? (Number.uValue >> 63) != 0 : Number.uValue > 0x7FFFFFFFu);
	}
	this->sNext = sText;
	*pOut = this->FromNumber(Number);
	return true;
}

bool ValueReader::ParsePrimary(DEBUGVALUE *pOut)
{
	this->SkipSpaces();
	const char cFirst = *this->sNext;
	NUMBER Number;
	memset(&Number, 0, sizeof(Number));
	if(!cFirst)
	{
		return this->Fail("The expression is not complete.");
	}
	if(cFirst == '(')
	{
		this->sNext++;
		return this->ParseAssignment(pOut) && (this->Take(")") || this->Fail("There is a \")\" missing."));
	}
	if(isdigit(cFirst) || cFirst == '.')
	{
		return this->ParseNumber(pOut);
	}
	if(cFirst == '\'')
	{
		const char *sText = this->sNext + 1;
		char cValue = *sText;
		if(cValue == '\\')
		{
			sText++;
			cValue = (*sText == 'n') ? '\n' : (*sText == 'r') ? '\r' : (*sText == 't') ? '\t' : (*sText == '0') ? '\0' : *sText;
		}
		if(!*sText || sText[1] != '\'')
		{
			return this->Fail("There is a \"'\" missing.");
		}
		this->sNext = sText + 2;
		Number.uValue = (ui64)(si64)cValue;
		*pOut = this->FromNumber(Number);
		this->SetType(pOut, Basic("char"));
		return true;
	}
	if(this->Take("true") || this->Take("false"))
	{
		Number.uValue = this->sNext[-2] == 'u';	//"true" and not "false".
		*pOut = this->FromNumber(Number);
		this->SetType(pOut, Basic("bool"));
		return true;
	}
	if(this->Take("NULL") || this->Take("nullptr"))
	{
		Number.b64 = Number.bUnsigned = true;
		*pOut = this->FromNumber(Number);
		this->SetType(pOut, PointerTo(Basic("void")));
		return true;
	}
	String Name;
	if(!this->ParseName(&Name))
	{
		return this->Fail("\"%s\" is not possible here.", this->sNext);
	}
	return this->FindName(Name.Text(), pOut) || this->Fail("There is no \"%s\" here.", Name.Text());
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool ValueReader::FindRegister(const char *sName, DEBUGVALUE *pOut)
{
	sName += (*sName == '$') ? 1 : 0;
	for(uint uRegister = 0; uRegister < sizeof(gRegisterNames) / sizeof(gRegisterNames[0]); uRegister++)
	{
		if(strcmpi(gRegisterNames[uRegister], sName) != 0)
		{
			continue;
		}
		if(!this->pFrame->Registers.bKnown[uRegister])
		{
			return this->Fail("The value of this register is not known here.");
		}
		NUMBER Number;
		memset(&Number, 0, sizeof(Number));
		Number.uValue = this->pFrame->Registers.uValue[uRegister];
		Number.b64 = Number.bUnsigned = true;
		*pOut = this->FromNumber(Number);
		pOut->uRegister = uRegister;
		return true;
	}
	return false;
}

//A variable, as the function sees it: its own, those of its class, those of its namespaces, and all others.
bool ValueReader::FindName(const char *sName, DEBUGVALUE *pOut)
{
	if(*sName == '$')
	{
		return this->FindRegister(sName, pOut);
	}
	DIE Die;
	if(this->pFile && this->pFrame->pFunction)
	{
		if(this->FindLocal(this->pFrame->pFunction->Die, sName, &Die))
		{
			return this->ReadVariable(this->pFile, Die, true, pOut);
		}
		DEBUGVALUE This;
		DEBUGTYPE Class;
		ui64 uAddress;
		if(this->FindLocal(this->pFrame->pFunction->Die, "this", &Die))
		{
			if(this->ReadVariable(this->pFile, Die, true, &This) && this->TargetOf(This.Type, &Class) && this->ToAddress(This, &uAddress))
			{
				DEBUGVALUE Object;
				(void)this->AtAddress(Class, uAddress, &Object);
				if(this->FindMember(Object, Class, 0, sName, pOut, 0))
				{
					return true;
				}
			}
			this->Error = "";
		}
	}
	String Scope = (this->pFile && this->pFrame->pFunction) ? this->pFile->FullName(this->pFrame->pFunction->Die) : String();
	const uint uUnit = (this->pFile && this->pFrame->pFunction) ? this->pFrame->pFunction->Die.uUnit : 0;
	for(;;)
	{
		const int iEnd = LastIndexOf(Scope.Text(), ':');
		Scope = (iEnd > 0) ? Scope.Start(iEnd - 1) : String();
		const String Full = Scope.IsEmpty() ? String(sName) : Scope + "::" + sName;
		for(uint uFile = 0; uFile <= this->pProcess->FileCount(); uFile++)
		{
			const DebugFile *pFile = uFile ? this->pProcess->FileAtIndex(uFile - 1) : this->pFile;
			const DEBUGNAME *pGlobal = pFile ? pFile->FindGlobal(Full.Text(), (pFile == this->pFile) ? uUnit : ~0u) : NULL;
			if(!pGlobal || !pFile->ReadDie(pGlobal->uDie, &Die))
			{
				continue;
			}
			if(pGlobal->uTag != DW_TAG_ENUMERATOR)
			{
				return this->ReadVariable(pFile, Die, false, pOut);
			}
			NUMBER Number;
			memset(&Number, 0, sizeof(Number));
			(void)pFile->GetNumber(Die, DW_AT_CONSTVALUE, &Number.uValue);
			Number.uValue = (ui64)(si64)(int)Number.uValue;
			*pOut = this->FromNumber(Number);
			return true;
		}
		//The address of a function.
		for(uint uFile = 0; uFile < this->pProcess->FileCount(); uFile++)
		{
			const DebugFile *pFile = this->pProcess->FileAtIndex(uFile);
			const DEBUGFUNCTION *pFunction = pFile->FindFunction(Full.Text());
			if(pFunction)
			{
				NUMBER Number;
				memset(&Number, 0, sizeof(Number));
				Number.uValue = pFunction->uStart + pFile->Base();
				Number.b64 = Number.bUnsigned = true;
				*pOut = this->FromNumber(Number);
				pOut->Type.pFile = pFile;
				pOut->Type.Die = pFunction->Die;
				pOut->Type.uBasic = 0;
				pOut->Type.uPointers = 1;
				pOut->TypeName = "function";
				return true;
			}
		}
		//One of an "enum class", or of another one with its name: the debug information has it next to the enum.
		const int iName = LastIndexOf(Full.Text(), ':');
		DEBUGTYPE Enum;
		if(iName > 0 && this->FindType(Full.Start(iName - 1).Text(), &Enum) && this->KindOf(Enum) == TYPE_ENUM && this->Resolve(&Enum))
		{
			for(bool bMore = Enum.pFile->FirstChild(Enum.Die, &Die); bMore; bMore = Enum.pFile->NextSibling(Die, &Die))
			{
				NUMBER Number;
				memset(&Number, 0, sizeof(Number));
				if(Die.uTag == DW_TAG_ENUMERATOR && strcmp(Enum.pFile->NameOf(Die), Full.Text() + iName + 1) == 0
					&& Enum.pFile->GetNumber(Die, DW_AT_CONSTVALUE, &Number.uValue))
				{
					Number.uValue = (ui64)(si64)(int)Number.uValue;
					*pOut = this->FromNumber(Number);
					return true;
				}
			}
		}
		if(Scope.IsEmpty())
		{
			break;
		}
	}
	return this->FindRegister(sName, pOut);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
