////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_PACKWRITER_H_
#define _GIT_PACKWRITER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Makes a pack with the objects that another repository does not have, to send them there. It has no deltas: that would take long to
        calculate, and the server makes its own ones anyway.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Repository.h"
#include "Output.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class PackWriter {
public:
	PackWriter(Repository *pRepository);

	//Finds all objects of the commits and tags of pWanted, without those that somebody has who has pKnown. Of pKnown, those that are not in
	//	this repository are of no use, and are left out.
	bool Collect(const PodList<OBJECTID> *pWanted, const PodList<OBJECTID> *pKnown);
	uint Count(void) const { return this->Objects.Count(); }
	bool Write(const char *sPath, bool bQuiet);

private:
	bool AddTree(const OBJECTID *pTree, IdTable *pOut, uint uDepth);

	Repository *pRepository;
	IdTable Objects;		//To send, in this order.
	IdTable Known;			//The files and directories that the other one has.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
