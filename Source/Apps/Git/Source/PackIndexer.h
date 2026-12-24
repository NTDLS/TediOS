////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_PACKINDEXER_H_
#define _GIT_PACKINDEXER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Makes the index of a pack that came from a server. A pack does not say which objects are in it: each has to be decompressed, and the
        deltas applied, to calculate its id. That also proves that everything arrived whole.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "PackFile.h"
#include "Output.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class PackIndexer {
public:
	PackIndexer(void);
	~PackIndexer(void);

	//Reads the pack at sPath, and moves it into sPackDirectory with its index. Without objects it is only deleted. bQuiet: no progress.
	bool Run(const char *sPath, const char *sPackDirectory, bool bQuiet);
	uint Count(void) const { return this->Entries.Count(); }

private:
	PackIndexer(const PackIndexer &);
	PackIndexer &operator=(const PackIndexer &);

	struct ENTRY {
		OBJECTID Id;
		ui64 uOffset;
		uint uCrc;
		uint uType;			//Of the pack, so it can be a DELTA_*.
		int iFirstChild;	//The deltas of this one, -1 if there is none.
		int iNextChild;		//Another delta of the same base.
		bool bKnown;		//Id is right.
	};
	struct WAITING {		//A DELTA_ID, its base can be anywhere in the pack.
		OBJECTID BaseId;
		uint uEntry;
	};
	struct LEVEL;			//An object whose deltas are being made.

	bool CheckTrailer(void);
	bool ReadAll(uint uCount);
	bool ResolveAll(void);
	bool ResolveFrom(uint uRoot);
	bool NextChild(LEVEL *pLevel, uint *pEntry);
	int FindOffset(ui64 uOffset) const;
	uint FirstWaiting(const OBJECTID *pBase) const;
	bool WriteIndex(const char *sPath);
	static int CompareWaiting(const WAITING *pFirst, const WAITING *pSecond);
	static int CompareEntries(const ENTRY *pFirst, const ENTRY *pSecond);

	PackReader Reader;
	PodList<ENTRY> Entries;		//In the order of the pack, until WriteIndex().
	PodList<WAITING> Waiting;	//By the id of the base.
	OBJECTID Trailer;			//The hash at the end of the pack.
	Progress Shown;
	uint uDeltas;
	uint uResolved;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
