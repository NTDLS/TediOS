////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_REFSTORE_H_
#define _GIT_REFSTORE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Refs: names for commits, like "refs/heads/main" for the branch main, "refs/tags/v1.0", and "refs/remotes/origin/main" for what the server
        had. HEAD is what is checked out: it usually has the name of a branch in it.

    A ref is a file in .git with the id, or a line in .git\packed-refs. A file has precedence. Names from a server always go to packed-refs:
        there it does not matter which names a disk can have, and that TediOS sees no difference between "Fix" and "fix".
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "GitCommon.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define REF_MAX_NAME	256
#define REF_HEADS		"refs/heads/"
#define REF_TAGS		"refs/tags/"
#define REF_REMOTES		"refs/remotes/"

typedef struct _tag_Ref {
	char *sName;
	OBJECTID Id;
	bool bPeeled;		//A tag with a text of its own: Peeled is the commit. Only from a server.
	OBJECTID Peeled;
} REF;

class RefList {
public:
	RefList(void) { }
	~RefList(void);
	uint Count(void) const { return this->List.Count(); }
	REF &operator[](uint uIndex) { return this->List[uIndex]; }
	const REF &operator[](uint uIndex) const { return this->List[uIndex]; }
	REF *Add(const char *sName, const OBJECTID *pId);
	const REF *Find(const char *sName) const;
	void Remove(uint uIndex);
	void Sort(void);		//By name. Of those with the same name only the last one stays.

private:
	RefList(const RefList &);
	RefList &operator=(const RefList &);

	PodList<REF> List;
};

class RefStore {
public:
	RefStore(void);
	void Open(const char *sGitDirectory);

	bool Read(const char *sName, OBJECTID *pOut);				//Follows a name to another one. False if it does not exist.
	bool ReadSymbolic(const char *sName, char *sOut);			//The name that is in it, room for REF_MAX_NAME. False if it has an id.
	bool Write(const char *sName, const OBJECTID *pId);
	bool WriteSymbolic(const char *sName, const char *sTarget);
	bool Delete(const char *sName);
	void List(const char *sPrefix, RefList *pOut);				//All that start with this, by name.

	//Changes many at once in packed-refs, and removes those of sRemove. For what a server has.
	bool Update(const RefList *pNew, const TextList *pRemove);

	static bool IsValidName(const char *sName);

private:
	bool PathOf(const char *sName, char *sOut) const;
	void ReadPacked(RefList *pOut);
	bool WritePacked(RefList *pRefs);
	void AddLoose(const char *sName, RefList *pOut);

	char sDirectory[APPLICATION_MAX_PATH];
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
