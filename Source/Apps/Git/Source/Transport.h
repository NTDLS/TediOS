////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_TRANSPORT_H_
#define _GIT_TRANSPORT_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The way to another repository: HttpTransport speaks the protocol of Git with a server, LocalTransport uses a directory, like one on a USB
        stick. Remote.cpp only knows Transport.

    The protocol: the server first says which refs it has. To fetch, the client says which commits it wants and which ones it has, and gets a
        pack with what is between those. To push, it sends which refs should change, and a pack.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Http.h"
#include "PackWriter.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Ref_Change {
	char sName[REF_MAX_NAME];		//On the other side, like "refs/heads/main".
	OBJECTID Old;					//Zero if it does not exist yet.
	OBJECTID New;					//Zero to delete it.
	bool bOk;						//Push() sets these.
	char sReason[128];
} REFCHANGE;

class Transport {
public:
	virtual ~Transport(void) { }

	//All refs, also "HEAD" if there is one. *sHead is the branch that HEAD has, like "refs/heads/main", or "".
	virtual bool Connect(bool bPush, RefList *pOut, char *sHead) = 0;
	//Writes a pack to sPackPath with what pWanted needs, for somebody who has pHave. uDepth: only so many commits of each, 0 for all.
	//	pShallow are the commits whose parents are missing here, and becomes those that are missing afterwards.
	virtual bool Fetch(const PodList<OBJECTID> *pWanted, const PodList<OBJECTID> *pHave, uint uDepth, IdTable *pShallow, const char *sPackPath) = 0;
	//False if it failed as a whole, otherwise each change has bOk.
	virtual bool Push(PodList<REFCHANGE> *pChanges, PackWriter *pPack) = 0;

	void SetQuiet(bool bValue) { this->bQuiet = bValue; }

protected:
	Transport(void) { this->bQuiet = false; }
	bool bQuiet;
};

//For an address, or the path of a directory. NULL after Fail(). pOurs is only needed for its settings.
Transport *OpenTransport(Repository *pOurs, const char *sAddress);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
