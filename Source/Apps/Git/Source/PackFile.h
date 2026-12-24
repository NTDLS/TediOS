////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_PACKFILE_H_
#define _GIT_PACKFILE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    A pack has many objects in one file, most of them as a delta: how to make the object from another one. Everything that comes from a server
        is a pack. Its index, the .idx file next to it, says where each object is.

    PackReader reads what is at a place in a pack, without knowing anything else. PackFile finds an object with the index.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Compression.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PACK_HEADER_SIZE	12
#define DELTA_OFFSET		6		//A delta of the object at uBase.
#define DELTA_ID			7		//A delta of the object BaseId.

typedef struct _tag_Pack_Entry {
	uint uType;			//OBJECT_* or DELTA_*.
	uint uSize;			//Of the data, for a delta that of the delta itself.
	ui64 uBase;
	OBJECTID BaseId;
	uint uCrc;			//Of its bytes in the pack.
	ui64 uNext;			//Where the next one starts.
} PACKENTRY;

class PackReader {
public:
	PackReader(void);
	~PackReader(void);

	bool Open(const char *sPath);
	void Close(void);
	ui64 Size(void) const { return this->uFileSize; }
	bool ReadHeader(uint *pCount);						//How many objects there are.
	bool ReadEntry(ui64 uOffset, PACKENTRY *pEntry, ByteBuffer *pData);
	bool ReadAt(ui64 uOffset, void *pOut, uint uBytes);

private:
	PackReader(const PackReader &);
	PackReader &operator=(const PackReader &);

	bool GoTo(ui64 uOffset);
	bool Fill(void);
	void Take(uint uBytes);
	bool ReadByte(byte *pOut);

	File Input;
	ui64 uFileSize;
	byte *pWindow;		//A part of the file, most objects are close to each other.
	ui64 uWindowStart;
	uint uWindowSize;
	uint uPosition;		//In the window.
	uint uCrc;			//Of what was taken since GoTo().
	z_stream Stream;
	bool bStream;
};

//Makes an object from another one. False if the delta is not valid.
bool ApplyDelta(const ByteBuffer *pBase, const ByteBuffer *pDelta, ByteBuffer *pOut);

class PackFile {
public:
	PackFile(void);
	~PackFile(void);

	bool Open(const char *sIndexPath);						//The pack has the same name, with .pack.
	bool Find(const OBJECTID *pId, ui64 *pOffset) const;
	uint Count(void) const { return this->uCount; }
	void GetId(uint uIndex, OBJECTID *pOut) const;			//In the order of the ids.
	uint LowerBound(const OBJECTID *pId) const;				//The first one that is not before it.

	PackReader Reader;

private:
	PackFile(const PackFile &);
	PackFile &operator=(const PackFile &);

	ByteBuffer Index;
	uint uCount;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
