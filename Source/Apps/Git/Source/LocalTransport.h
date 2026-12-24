//LINE
#ifndef _GIT_LOCALTRANSPORT_H_
#define _GIT_LOCALTRANSPORT_H_
//LINE
/*
    A repository in another directory, see Transport.h.
*/
//LINE

#include "HttpTransport.h"

//LINE

class LocalTransport : public Transport {
public:
	bool Open(const char *sPath);
	virtual bool Connect(bool bPush, RefList *pOut, char *sHead);
	virtual bool Fetch(const PodList<OBJECTID> *pWanted, const PodList<OBJECTID> *pHave, uint uDepth, IdTable *pShallow, const char *sPackPath);
	virtual bool Push(PodList<REFCHANGE> *pChanges, PackWriter *pPack);

private:
	Repository Other;
};

//LINE
#endif
