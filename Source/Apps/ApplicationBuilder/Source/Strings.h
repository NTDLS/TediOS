////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _STRINGS_H_
#define _STRINGS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    A text that copies itself, lists of anything, and sets of texts. The builder puts together thousands of commands and paths, and nothing here has to be
        freed. Without memory, the build ends.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Types.H"
#include "../../../Common/Application/API.h"

//Displays why the build can not go on, and ends the application. Entry.cpp has it.
void FailBuild(const char *sFormat, ...) __attribute__((format(printf, 1, 2), noreturn));

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class String {
public:
	String(void);
	String(const char *sText);
	String(const char *pText, uint uLength);
	String(const String &Other);
	~String(void);
	String &operator=(const String &Other);
	String &operator+=(const char *sText);
	String &operator+=(char cChar);
	String &operator+=(const String &Other);

	const char *Text(void) const { return this->sText ? this->sText : ""; }
	uint Length(void) const { return this->uLength; }
	bool IsEmpty(void) const { return this->uLength == 0; }
	char Last(void) const { return this->uLength ? this->sText[this->uLength - 1] : '\0'; }
	String From(uint uStart) const { return String(this->Text() + uStart); }
	String Start(uint uLength) const { return String(this->Text(), uLength); }
	bool Is(const char *sOther) const;			//Capitals matter.
	bool IsSameName(const char *sOther) const;	//They do not, as in the names of files.

private:
	void Add(const char *pText, uint uLength);
	char *sText;	//NULL when it is empty.
	uint uLength;
	uint uSize;
};

inline String operator+(const String &First, const String &Second) { String Both(First); Both += Second; return Both; }
inline String operator+(const String &First, const char *sSecond) { String Both(First); Both += sSecond; return Both; }

//How names are sorted: as capitals, so that a "_" comes after all letters. That is the order in which Windows sorts them, and the order decides
//	what is where in an application.
int CompareNames(const char *sFirst, const char *sSecond);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

template <class T> class List {
public:
	List(void) : pItems(NULL), uCount(0), uSize(0) { }
	List(const List &Other) : pItems(NULL), uCount(0), uSize(0) { this->Add(Other); }
	~List(void) { delete[] this->pItems; }

	List &operator=(const List &Other)
	{
		if(this != &Other)
		{
			this->Clear();
			this->Add(Other);
		}
		return *this;
	}

	void Add(const T &Item)
	{
		if(this->uCount == this->uSize)
		{
			const T Copy(Item);	//It can be one of this list.
			this->Grow(this->uSize ? this->uSize * 2 : 8);
			this->pItems[this->uCount++] = Copy;
			return;
		}
		this->pItems[this->uCount++] = Item;
	}

	void Add(const List &Other)
	{
		const uint uOther = Other.uCount;
		for(uint uItem = 0; uItem < uOther; uItem++)
		{
			this->Add(Other.pItems[uItem]);
		}
	}

	void Clear(void)
	{
		delete[] this->pItems;
		this->pItems = NULL;
		this->uCount = 0;
		this->uSize = 0;
	}

	uint Count(void) const { return this->uCount; }
	T &operator[](uint uIndex) { return this->pItems[uIndex]; }
	const T &operator[](uint uIndex) const { return this->pItems[uIndex]; }

	//Those that are the same for Compare stay in their order.
	void Sort(int (*Compare)(const T &First, const T &Second))
	{
		if(this->uCount < 2)
		{
			return;
		}
		T *pOther = new T[this->uCount];
		//Sorted parts of uPart items become parts that are twice as long.
		for(uint uPart = 1; uPart < this->uCount; uPart *= 2)
		{
			for(uint uStart = 0; uStart < this->uCount; uStart += 2 * uPart)
			{
				const uint uMiddle = (uStart + uPart < this->uCount) ? uStart + uPart : this->uCount;
				const uint uEnd = (uMiddle + uPart < this->uCount) ? uMiddle + uPart : this->uCount;
				uint uLeft = uStart, uRight = uMiddle;
				for(uint uOut = uStart; uOut < uEnd; uOut++)
				{
					const bool bLeft = uLeft < uMiddle && (uRight == uEnd || Compare(this->pItems[uLeft], this->pItems[uRight]) <= 0);
					pOther[uOut] = this->pItems[bLeft ? uLeft++ : uRight++];
				}
			}
			T *pSorted = pOther;
			pOther = this->pItems;
			this->pItems = pSorted;
		}
		delete[] pOther;
		this->uSize = this->uCount;
	}

private:
	void Grow(uint uNewSize)
	{
		T *pNew = new T[uNewSize];
		for(uint uItem = 0; uItem < this->uCount; uItem++)
		{
			pNew[uItem] = this->pItems[uItem];
		}
		delete[] this->pItems;
		this->pItems = pNew;
		this->uSize = uNewSize;
	}

	T *pItems;
	uint uCount;
	uint uSize;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Texts that are looked up by themselves, each with a number.
class StringSet {
public:
	StringSet(bool bNames = false);	//bNames: capitals do not matter.
	~StringSet(void);
	bool Add(const char *sText, uint uNumber = 0);	//False if it is there already, then nothing changes.
	bool Has(const char *sText) const { return this->Find(sText) != NULL; }
	const uint *Find(const char *sText) const;		//Its number. NULL if it is not there.
	uint Count(void) const { return this->uCount; }
	const char *Text(uint uIndex) const { return this->pItems[uIndex].sText; }	//In the order that they were added.

private:
	StringSet(const StringSet &);
	StringSet &operator=(const StringSet &);
	typedef struct _tag_Set_Item {
		char *sText;
		uint uHash;
		uint uNumber;
		uint uNext;		//With the same place in pPlaces, from 1. 0 for none.
	} SETITEM;
	uint Hash(const char *sText) const;
	void Grow(void);
	bool bNames;
	SETITEM *pItems;
	uint uCount;
	uint uSize;
	uint *pPlaces;		//As many as uSize, which is a power of 2.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
