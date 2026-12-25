////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DEBUGVALUE_H_
#define _DEBUGVALUE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The value of an expression in a stopped process, as a text and as a tree:

        ValueReader Reader(&Process, &Frame);
        DEBUGVALUE Value;
        if(Reader.Evaluate("pForm->Items[iItem].sName", false, &Value))
        {
            const String Text = Reader.Format(Value);       //0x000000000052A010 "Hello"
            const List<DEBUGVALUE> Parts = Reader.Children(Value);
        }

    An expression has variables, numbers, registers like $rax, and the operators of C++ that do not change anything. It can not call functions. After it,
        ",x" gives hexadecimal numbers, and ",10" the first 10 things that a pointer points to.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "DebugFile.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Stack_Frame {
	ui64 uAddress;						//In the memory.
	bool bCall;							//It is where a call returns to.
	uint uThread;
	REGISTERSET Registers;
	ui64 uCfa;							//The value of rsp before the function was called. 0 if it is not known.
	const DebugFile *pFile;				//NULL if it is in none.
	const DEBUGFUNCTION *pFunction;		//NULL without debug information.
	String Function;
	uint uOffset;						//From the start of the function.
	String Module;						//The file name of the library, empty for the application.
	String Path;						//Of the source. Empty if it is not known.
	uint uLine;
	bool bSystem;						//The source is a header of the SDK.
} STACKFRAME;

//The memory of the process and what is in it.
class DebugProcess : public DebugMemory {
public:
	virtual bool WriteMemory(ui64 /*uAddress*/, const void * /*pIn*/, uint /*uBytes*/) { return false; }
	virtual bool WriteRegister(uint /*uThread*/, uint /*uRegister*/, ui64 /*uValue*/) { return false; }
	virtual uint FileCount(void) const { return 0; }
	virtual const DebugFile *FileAtIndex(uint /*uIndex*/) const { return NULL; }
	virtual const DebugFile *FileAt(ui64 /*uAddress*/) const { return NULL; }
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

enum TYPEKIND {
	TYPE_VOID = 0,
	TYPE_BOOL,
	TYPE_CHAR,
	TYPE_SIGNED,
	TYPE_UNSIGNED,
	TYPE_FLOAT,
	TYPE_ENUM,
	TYPE_POINTER,
	TYPE_REFERENCE,
	TYPE_ARRAY,
	TYPE_CLASS,							//Also a struct or a union.
	TYPE_FUNCTION,
	TYPE_OTHER
};

//One of the debug information, or one of the language. With pointers to it, and an array of those.
typedef struct _tag_Debug_Type {
	const DebugFile *pFile;				//NULL for one of the language.
	DIE Die;
	uint uBasic;						//Which one of the language.
	uint uPointers;
	ui64 uArray;						//0 for none.
} DEBUGTYPE;

typedef struct _tag_Debug_Value {
	String Name;						//As it is displayed: "[3]", "iWidth".
	String Expression;					//That gives this value again. Empty if there is none.
	String Error;						//Why it has no value.
	DEBUGTYPE Type;
	String TypeName;
	bool bMemory;						//It is at uAddress.
	ui64 uAddress;
	uint uRegister;						//REGISTERS if it is in none. It is in Data.
	byte Data[16];
	uint uBitOffset;					//Of a bit field, with uBits.
	uint uBits;
	bool bHex;
	bool bStatement;					//A base class, and not a member: its name is that of the class.
} DEBUGVALUE;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class ValueReader {
public:
	ValueReader(DebugProcess *pProcess, const STACKFRAME *pFrame);

	//bChange: "iCount = 5" is possible, and changes it. False with pOut->Error.
	bool Evaluate(const char *sExpression, bool bChange, DEBUGVALUE *pOut);
	List<DEBUGVALUE> Locals(void);		//The parameters and variables of the function.

	String Format(const DEBUGVALUE &Value, uint uDepth = 0);
	bool HasChildren(const DEBUGVALUE &Value);
	List<DEBUGVALUE> Children(const DEBUGVALUE &Value);

private:
	typedef struct _tag_Debug_Number { bool bFloat; bool bUnsigned; bool b64; ui64 uValue; double fValue; } NUMBER;

	//Types.
	bool Resolve(DEBUGTYPE *pType);			//Without typedef and const, and the complete class. False for a mistake in the information.
	TYPEKIND KindOf(const DEBUGTYPE &Type);
	ui64 SizeOf(const DEBUGTYPE &Type);
	bool TargetOf(const DEBUGTYPE &Type, DEBUGTYPE *pOut);	//What it points to, or has many of. False for void.
	ui64 CountOf(const DEBUGTYPE &Type);
	String NameOf(const DEBUGTYPE &Type);
	bool FindType(const char *sName, DEBUGTYPE *pOut);
	static DEBUGTYPE Basic(const char *sName);
	static DEBUGTYPE PointerTo(const DEBUGTYPE &Type);
	bool TypeOfDie(const DebugFile *pFile, const DIE &Die, DEBUGTYPE *pOut);

	//Values.
	bool Fail(const char *sFormat, ...) __attribute__((format(printf, 2, 3)));	//Returns false. The first reason counts.
	void SetType(DEBUGVALUE *pValue, const DEBUGTYPE &Type);
	bool ReadVariable(const DebugFile *pFile, const DIE &Die, bool bLocal, DEBUGVALUE *pOut);
	bool FollowReference(DEBUGVALUE *pValue);
	bool ReadBytes(const DEBUGVALUE &Value, void *pOut, uint uBytes);
	bool ToNumber(const DEBUGVALUE &Value, NUMBER *pOut);
	DEBUGVALUE FromNumber(const NUMBER &Number);
	bool ToAddress(const DEBUGVALUE &Value, ui64 *pOut);	//Of a pointer, an array or a number.
	bool AtAddress(const DEBUGTYPE &Type, ui64 uAddress, DEBUGVALUE *pOut);
	bool FindMember(const DEBUGVALUE &Object, const DEBUGTYPE &Class, ui64 uOffset, const char *sName, DEBUGVALUE *pOut, uint uDepth);
	bool PlaceMember(const DEBUGVALUE &Object, const DebugFile *pFile, const DIE &Member, ui64 uOffset, DEBUGVALUE *pOut, ui64 *pMember);
	void AddMembers(const DEBUGVALUE &Object, const DEBUGTYPE &Class, List<DEBUGVALUE> *pOut);
	bool Assign(DEBUGVALUE *pTarget, const DEBUGVALUE &Source);
	bool IsText(const DEBUGTYPE &Type);
	bool ElementsOfVector(const DEBUGVALUE &Value, DEBUGTYPE *pElement, ui64 *pFirst, ui64 *pCount);
	String TextAt(ui64 uAddress, ui64 uMaxLength, bool bExact);
	String FormatNumber(const DEBUGVALUE &Value, TYPEKIND eKind, ui64 uSize);
	String FormatEnum(const DEBUGTYPE &Type, ui64 uValue);

	//Names.
	bool IsOpen(const DIE &Block);
	bool FindLocal(const DIE &Block, const char *sName, DIE *pOut);
	void AddLocals(const DIE &Block, List<DEBUGVALUE> *pOut);
	bool FindName(const char *sName, DEBUGVALUE *pOut);
	bool FindRegister(const char *sName, DEBUGVALUE *pOut);

	//The expression.
	bool ParseAssignment(DEBUGVALUE *pOut);
	bool ParseBinary(uint uLevel, DEBUGVALUE *pOut);
	bool ParseUnary(DEBUGVALUE *pOut);
	bool ParsePostfix(DEBUGVALUE *pOut);
	bool ParsePrimary(DEBUGVALUE *pOut);
	bool ParseType(DEBUGTYPE *pOut);
	bool ParseNumber(DEBUGVALUE *pOut);
	bool ParseName(String *pOut);
	bool Calculate(const char *sOperator, const DEBUGVALUE &Left, const DEBUGVALUE &Right, DEBUGVALUE *pOut);
	void SkipSpaces(void);
	bool Take(const char *sText);			//If it is what comes next.

	DebugProcess *pProcess;
	const STACKFRAME *pFrame;
	const DebugFile *pFile;					//Of the frame, or the application.
	ui64 uCodeAddress;						//In the file, in the instruction that is being executed.
	const char *sNext;
	bool bChange;
	String Error;
	uint uNesting;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
