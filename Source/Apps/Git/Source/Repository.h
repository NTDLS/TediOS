////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_REPOSITORY_H_
#define _GIT_REPOSITORY_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    A repository: a directory with .git in it. This has everything that is about commits and does not change the files in the directory, that is
        in WorkTree.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "ObjectStore.h"
#include "RefStore.h"
#include "GitConfig.h"
#include "FileList.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Commit {
public:
	bool Load(ObjectStore *pObjects, const OBJECTID *pId);

	OBJECTID Id;
	OBJECTID Tree;
	PodList<OBJECTID> Parents;
	uint uTime;						//When it was committed, in UTC.

	//The name and address of the "author" or the "committer", like "Ted <ted@example.com>". Also the time, and "+0100".
	void GetPerson(const char *sWhich, char *sOut, uint uSize, uint *pTime, char *sZone) const;
	const char *Message(void) const { return this->sMessage; }
	void GetSubject(char *sOut, uint uSize) const;	//The first line of the message.

private:
	ByteBuffer Raw;
	const char *sMessage;
};

//The history, for questions like what two branches have in common.
class History {
public:
	History(class Repository *pRepository);
	~History(void);

	//Each commit that Add() gets is a start, with bits: they go on to all commits before it.
	void Add(const OBJECTID *pId, uint uBits);
	//The next commit, the newest first. False when there is none, or after an error: then Failed() is true. It also ends when only commits with all bits
	//	of uStopAt are left. The same commit can come again with more bits, when somebody's clock was wrong.
	bool Next(OBJECTID *pOut, uint *pBits, uint uStopAt = 0);
	bool Failed(void) const { return this->bFailed; }

private:
	History(const History &);
	History &operator=(const History &);

	struct NODE {
		uint uTime;
		uint uBits;
		bool bLoaded;
		bool bQueued;
		bool bSeen;			//Next() has returned it, or it is in the queue for the first time.
		uint uFirstParent;	//In Parents.
		uint uParents;
	};
	bool Load(uint uNode);
	void Push(uint uNode);
	uint Pop(void);

	class Repository *pRepository;
	bool bFailed;
	IdTable Ids;
	PodList<NODE> Nodes;
	PodList<uint> Parents;	//Nodes.
	PodList<uint> Queue;	//A heap, the newest first.
};

class Repository {
public:
	Repository(void);

	bool Find(void);						//The one that the current directory is in.
	bool Open(const char *sRoot);
	//Makes .git in a directory that exists. bBare: without files that somebody works on, the directory itself is what .git is otherwise. Others
	//	can push to that, like one on a USB stick.
	static bool Create(const char *sRoot, const char *sBranch, bool bBare);
	bool IsBare(void) const { return this->bBare; }

	const char *Root(void) const { return this->sRoot; }			//Like "C:\Work"
	const char *GitDirectory(void) const { return this->sGit; }
	bool GitPath(const char *sName, char *sOut) const { return JoinPath(sOut, this->sGit, sName); }

	//The branch that is checked out, like "main". False if it is a commit without a branch.
	bool CurrentBranch(char *sOut);
	bool Head(OBJECTID *pOut) { return this->Refs.Read("HEAD", pOut); }	//False before the first commit.
	bool MoveHead(const OBJECTID *pId);		//The current branch, or HEAD itself, gets another commit.

	//What a user means: a name, an id, a part of an id, and "~2" or "^" after it.
	bool Resolve(const char *sText, OBJECTID *pOut);
	bool ResolveCommit(const char *sText, OBJECTID *pOut);
	bool Peel(const OBJECTID *pId, uint uType, OBJECTID *pOut);	//The commit of a tag, or the tree of a commit.

	bool ReadTree(const OBJECTID *pTree, FileList *pOut);		//All files, also in directories.
	bool ReadCommitFiles(const OBJECTID *pCommit, FileList *pOut);
	bool FindInTree(const OBJECTID *pTree, const char *sPath, uint *pMode, OBJECTID *pOut);	//False if there is no such thing, without a reason.
	bool WriteTree(const FileList *pFiles, OBJECTID *pOut);
	//With the settings of the user. pParents can be empty.
	bool WriteCommit(const OBJECTID *pTree, const PodList<OBJECTID> *pParents, const char *sMessage, const Commit *pAuthor, OBJECTID *pOut);
	bool GetIdentity(ByteBuffer *pOut);		//"Name <address> time zone", for a commit or a tag.

	bool MergeBase(const OBJECTID *pFirst, const OBJECTID *pSecond, OBJECTID *pOut);	//The last common commit. Having none is an error.
	bool IsAncestor(const OBJECTID *pOld, const OBJECTID *pNew);	//Also if they are the same.
	bool CountDifference(const OBJECTID *pFirst, const OBJECTID *pSecond, uint *pOnlyFirst, uint *pOnlySecond);

	bool IsShallow(const OBJECTID *pId) const { return this->Shallow.Has(pId); }	//Its parents are not here on purpose.
	const IdTable *ShallowCommits(void) const { return &this->Shallow; }
	bool SaveShallow(const IdTable *pNew);	//Also for this object.

	ObjectStore Objects;
	RefStore Refs;
	GitConfig Config;

private:
	bool ReadTreeInto(const OBJECTID *pTree, ByteBuffer *pPath, uint uDepth, FileList *pOut);
	bool WriteTreePart(const FileList *pFiles, uint *pIndex, uint uPrefix, OBJECTID *pOut);
	bool ResolveName(const char *sName, OBJECTID *pOut);
	void LoadShallow(void);

	char sRoot[APPLICATION_MAX_PATH];
	char sGit[APPLICATION_MAX_PATH];
	bool bBare;
	IdTable Shallow;
};

//One entry of a tree. *pPosition starts at 0. False at the end, or after Fail() if it is damaged.
bool NextTreeEntry(const ByteBuffer *pTree, size_t *pPosition, uint *pMode, const char **psName, OBJECTID *pId);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
