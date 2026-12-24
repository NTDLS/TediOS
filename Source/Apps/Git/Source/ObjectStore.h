////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_OBJECTSTORE_H_
#define _GIT_OBJECTSTORE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The objects of a repository: commits, trees (directories), blobs (the contents of files) and tags. The id of an object is the hash of what
        is in it, so an object never changes. They are in packs, and new ones in a file each: .git\objects\ab\cdef...
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "PackFile.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CACHE_SLOTS		1024	//A power of 2.

class ObjectStore {
public:
	ObjectStore(void);
	~ObjectStore(void);

	bool Open(const char *sDirectory);		//.git\objects
	bool LoadPacks(void);					//Again, after a pack was added.

	//False if it does not exist or can not be read. With another type than uExpected (unless that is OBJECT_NONE) too.
	bool Read(const OBJECTID *pId, uint uExpected, ByteBuffer *pOut, uint *pType = NULL);
	bool Has(const OBJECTID *pId);
	bool Write(uint uType, const void *pData, size_t uBytes, OBJECTID *pOut);
	bool WriteFile(const char *sPath, OBJECTID *pOut);	//A blob of a file.

	//How many objects have an id that starts with these digits: 0, 1, or 2 when there are more. pOut is one of them.
	uint FindShort(const char *sDigits, OBJECTID *pOut);

	const char *PackDirectory(void) const { return this->sPacks; }

private:
	ObjectStore(const ObjectStore &);
	ObjectStore &operator=(const ObjectStore &);

	struct CACHED {			//The base of a delta is often needed again.
		PackFile *pPack;
		ui64 uOffset;
		uint uType;
		byte *pData;
		uint uSize;
	};

	void ClosePacks(void);
	void ClearCache(void);
	CACHED *CacheSlot(PackFile *pPack, ui64 uOffset);
	void AddToCache(PackFile *pPack, ui64 uOffset, uint uType, const ByteBuffer *pData);
	bool LoosePath(const OBJECTID *pId, char *sOut) const;
	bool ReadLoose(const char *sPath, ByteBuffer *pOut, uint *pType);
	bool ReadPacked(PackFile *pPack, ui64 uOffset, ByteBuffer *pOut, uint *pType);
	bool FindPacked(const OBJECTID *pId, PackFile **ppPack, ui64 *pOffset);

	char sDirectory[APPLICATION_MAX_PATH];
	char sPacks[APPLICATION_MAX_PATH];
	PodList<PackFile *> Packs;
	CACHED *pCache;
	size_t uCacheSize;
	uint uDepth;			//Of Read() that needs another object.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
