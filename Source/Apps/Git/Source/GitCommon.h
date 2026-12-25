////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_GITCOMMON_H_
#define _GIT_GITCOMMON_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What all sources of Git use: the id of an object, lists and buffers that grow, small functions for files, and the reason why
        something failed.

    A function that can fail returns false after Fail("why"), or after another function that did. ApplicationMain() displays FailText().
        Only running out of memory is different: like with "new", the process exits with a message. All files of a repository are
        written next to the old one and then put in its place, so that is safe at any moment.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/VAList.H"
#include "../../../Common/Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ID_BYTES		20
#define ID_TEXT_SIZE	41						//As text, with the 0.
#define ID_SHORT		7						//Digits that are displayed.
#define GIT_AGENT		"git/2.0-TediOS"		//Servers want to see "git/" first.
#define MAX_OBJECT_SIZE	(1024u * 1024 * 1024)	//An object has to fit in the memory.

//The numbers are those in a pack.
#define OBJECT_NONE		0
#define OBJECT_COMMIT	1
#define OBJECT_TREE		2
#define OBJECT_BLOB		3
#define OBJECT_TAG		4

//What an entry of a directory is, in octal like Git displays it.
#define MODE_KIND		0170000
#define MODE_TREE		0040000
#define MODE_FILE		0100644
#define MODE_EXECUTABLE	0100755
#define MODE_LINK		0120000		//A symbolic link: a file with the path in it, as TediOS has no links.
#define MODE_MODULE		0160000		//Another repository, only its id is here.

typedef struct _tag_Object_Id {
	byte uBytes[ID_BYTES];
} OBJECTID;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Fail(const char *sFormat, ...);	//Remembers why, always false.
bool FailFile(const char *sWhat, const char *sPath);	//With the reason of the file system: "Could not write C:\x: The disk is full".
const char *FailText(void);
bool Cancelled(void);					//Ctrl+C. Also remembers that as the reason.

void *Allocate(void *pOld, size_t uBytes);	//Like realloc(), but never NULL.
char *CopyOf(const char *sText);
char *CopyOf(const char *pText, uint uLength);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool ParseId(const char *sText, OBJECTID *pOut);	//40 hexadecimal digits, more text can follow.
char *FormatId(const OBJECTID *pId, char *sOut);	//Room for ID_TEXT_SIZE. Returns sOut.
char *FormatShortId(const OBJECTID *pId, char *sOut);
int CompareBytes(const void *pFirst, const void *pSecond, size_t uBytes);
int ComparePaths(const char *sFirst, const char *sSecond);	//In the order of Git: as bytes without a sign.
inline bool SameId(const OBJECTID *pFirst, const OBJECTID *pSecond) { return CompareBytes(pFirst, pSecond, ID_BYTES) == 0; }
bool IsZeroId(const OBJECTID *pId);

uint TypeOf(const char *sName);			//OBJECT_* of "commit".
const char *TypeName(uint uType);
bool IsModule(uint uMode);
bool IsTree(uint uMode);
char *FormatMode(uint uMode, char *sOut);	//Six octal digits, like "100644". Room for 8. Returns sOut.

//Numbers in files and packs of Git have their highest byte first.
uint GetBig32(const byte *pFrom);
ui64 GetBig64(const byte *pFrom);
void PutBig32(byte *pTo, uint uValue);

uint ParseNumber(const char *sText, uint uDefault);	//Decimal, uDefault if it is no number.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Bytes that grow. There is always a 0 after them, so they can be used as text.
class ByteBuffer {
public:
	ByteBuffer(void);
	~ByteBuffer(void);

	void Add(const void *pBytes, size_t uBytes);
	void AddText(const char *sText);
	void AddFormat(const char *sFormat, ...);	//At most 2047 characters.
	void AddByte(byte uByte);
	void Reserve(size_t uSize);		//Room for this many in all.
	void SetSize(size_t uSize);		//New bytes are not cleared.
	void Remove(size_t uFrom, size_t uBytes);
	void Insert(size_t uAt, const char *sText);
	void Clear(void);
	void Free(void);
	void Swap(ByteBuffer *pOther);

	byte *Data(void) { return this->pData; }
	const byte *Data(void) const { return this->pData; }
	const char *Text(void) const { return this->pData ? (const char *)this->pData : ""; }
	size_t Size(void) const { return this->uSize; }

private:
	ByteBuffer(const ByteBuffer &);
	ByteBuffer &operator=(const ByteBuffer &);

	byte *pData;
	size_t uSize;
	size_t uRoom;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A list of numbers, pointers or plain structures: they are moved as bytes, and what they point to is not freed.
template<class T> class PodList {
public:
	PodList(void) { this->pItems = NULL; this->uCount = 0; this->uRoom = 0; }
	~PodList(void) { free(this->pItems); }

	uint Count(void) const { return this->uCount; }
	T &operator[](uint uIndex) { return this->pItems[uIndex]; }
	const T &operator[](uint uIndex) const { return this->pItems[uIndex]; }
	T *Items(void) { return this->pItems; }

	void Reserve(uint uNeeded)
	{
		if(uNeeded > this->uRoom)
		{
			this->uRoom = (uNeeded > this->uRoom * 2) ? uNeeded : this->uRoom * 2;
			this->uRoom = (this->uRoom < 16) ? 16 : this->uRoom;
			this->pItems = (T *)Allocate(this->pItems, (size_t)this->uRoom * sizeof(T));
		}
	}
	void Add(const T &Item)
	{
		const T Copy = Item;	//It can be in this list.
		this->Reserve(this->uCount + 1);
		this->pItems[this->uCount++] = Copy;
	}
	void Insert(uint uAt, const T &Item)
	{
		this->Add(Item);
		const T Copy = this->pItems[this->uCount - 1];
		memmove(this->pItems + uAt + 1, this->pItems + uAt, (size_t)(this->uCount - 1 - uAt) * sizeof(T));
		this->pItems[uAt] = Copy;
	}
	void Remove(uint uAt)
	{
		memmove(this->pItems + uAt, this->pItems + uAt + 1, (size_t)(this->uCount - 1 - uAt) * sizeof(T));
		this->uCount--;
	}
	void Cut(uint uNewCount) { this->uCount = uNewCount; }
	void Swap(PodList *pOther)
	{
		T *pOldItems = this->pItems;
		const uint uOldCount = this->uCount;
		const uint uOldRoom = this->uRoom;
		this->pItems = pOther->pItems;
		this->uCount = pOther->uCount;
		this->uRoom = pOther->uRoom;
		pOther->pItems = pOldItems;
		pOther->uCount = uOldCount;
		pOther->uRoom = uOldRoom;
	}

	//Sorts them, equal ones keep their order. Compare is negative when the first one comes first.
	void Sort(int (*Compare)(const T *pFirst, const T *pSecond))
	{
		if(this->uCount < 2)
		{
			return;
		}
		T *pFrom = this->pItems;
		T *pTo = (T *)Allocate(NULL, (size_t)this->uCount * sizeof(T));
		T *pTemporary = pTo;
		for(size_t uWidth = 1; uWidth < this->uCount; uWidth *= 2)
		{
			for(size_t uStart = 0; uStart < this->uCount; uStart += uWidth * 2)
			{
				const size_t uMiddle = (uStart + uWidth < this->uCount) ? uStart + uWidth : this->uCount;
				const size_t uEnd = (uStart + uWidth * 2 < this->uCount) ? uStart + uWidth * 2 : this->uCount;
				size_t uLeft = uStart;
				size_t uRight = uMiddle;
				for(size_t uOut = uStart; uOut < uEnd; uOut++)
				{
					const bool bLeft = uLeft < uMiddle && (uRight >= uEnd || Compare(&pFrom[uLeft], &pFrom[uRight]) <= 0);
					pTo[uOut] = pFrom[bLeft ? uLeft++ : uRight++];
				}
			}
			T *pSwap = pFrom;
			pFrom = pTo;
			pTo = pSwap;
		}
		if(pFrom != this->pItems)
		{
			memcpy(this->pItems, pFrom, (size_t)this->uCount * sizeof(T));
		}
		free(pTemporary);
	}

private:
	PodList(const PodList &);
	PodList &operator=(const PodList &);

	T *pItems;
	uint uCount;
	uint uRoom;
};

//Texts, which it frees.
class TextList {
public:
	TextList(void) { }
	~TextList(void) { this->Clear(); }
	uint Count(void) const { return this->List.Count(); }
	const char *operator[](uint uIndex) const { return this->List[uIndex]; }
	void Add(const char *sText) { this->List.Add(CopyOf(sText)); }
	void Clear(void);
	void Sort(void);
	bool Has(const char *sText) const;

private:
	PodList<char *> List;
};

//Ids, each only once, with a number in the order in which they were added.
class IdTable {
public:
	IdTable(void);
	~IdTable(void);
	int Find(const OBJECTID *pId) const;	//Its number, -1 if it is not there.
	uint Add(const OBJECTID *pId);			//Its number, also when it was there.
	bool Has(const OBJECTID *pId) const { return this->Find(pId) >= 0; }
	void Clear(void);
	uint Count(void) const { return this->Ids.Count(); }
	const OBJECTID *operator[](uint uIndex) const { return &this->Ids[uIndex]; }

private:
	IdTable(const IdTable &);
	IdTable &operator=(const IdTable &);
	uint Slot(const OBJECTID *pId) const;

	PodList<OBJECTID> Ids;
	uint *pSlots;	//The number of the id plus 1, 0 when it is free.
	uint uSlots;	//A power of 2.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool ReadFile(const char *sPath, ByteBuffer *pOut);		//All of it.
bool SaveFile(const char *sPath, const void *pData, size_t uBytes);	//Replaces it when all is written.
bool FileExists(const char *sPath);			//Also a directory.
bool DirectoryExists(const char *sPath);
bool MakeDirectories(const char *sPath);	//Also those that it is in.
bool MakeDirectoriesFor(const char *sPath);	//The directories that a file needs.
bool JoinPath(char *sOut, const char *sDirectory, const char *sName);	//"/" in sName becomes "\". False if it is too long.
uint FileTimeNumber(const SYSFILETIME *pTime);	//Seconds since 1970, as the clock of the user displayed them.

//Seconds since 1970 in UTC, and the minutes that the clock of the user is ahead of that.
uint CurrentTime(int *pOffset);

//Creates the header that Git adds to an object, and calculates its id from both.
void HashObject(uint uType, const void *pData, size_t uBytes, OBJECTID *pOut);
//The same for a file. False if it could not be read.
bool HashFile(const char *sPath, OBJECTID *pOut);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
