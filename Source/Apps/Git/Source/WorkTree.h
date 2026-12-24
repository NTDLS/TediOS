////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_WORKTREE_H_
#define _GIT_WORKTREE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The files in the directory of a repository: what has changed in them, and replacing them with those of another commit.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Repository.h"
#include "Pattern.h"
#include "Output.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//How Checkout() handles changes that are not in a commit.
#define CHECKOUT_SAFE	0		//It does nothing at all if one would be lost.
#define CHECKOUT_ABORT	1		//They are lost in files that were added to the index, and stay in all others.
#define CHECKOUT_FORCE	2		//They are lost.

#define FILE_SAME		0
#define FILE_CHANGED	1
#define FILE_MISSING	2

//Which files the user means: a file, a directory, or a pattern. Without any it is all of them.
class PathFilter {
public:
	bool Add(Repository *pRepository, const char *sText);	//As the user typed it, from the current directory.
	uint Count(void) const { return this->Paths.Count(); }
	bool Fits(const char *sPath);							//Remembers which ones were of use.
	const char *Unused(void) const;							//One that did not fit anything, NULL if there is none.
	const char *operator[](uint uIndex) const { return this->Paths[uIndex]; }	//"" is everything.

private:
	TextList Paths;
	PodList<byte> Used;
};

//The path of a file from the directory of the repository, with "/". False if it is not in there.
bool PathInRepository(Repository *pRepository, const char *sText, char *sOut);

class WorkTree {
public:
	WorkTree(Repository *pRepository, GitIndex *pIndex);
	~WorkTree(void);

	//Looks at all files. Afterwards State() is what happened to each one of the index. bAllFiles: also those in directories that Git
	//	does not know. Otherwise such a directory is in Untracked() as "name/".
	bool Scan(bool bAllFiles);
	uint State(uint uEntry) const { return this->States[uEntry]; }	//FILE_*
	const TextList *Untracked(void) const { return &this->NewFiles; }
	int FindNoCase(const char *sPath);		//In the index, -1 if there is none.

	//One file now. pInfo is NULL if it does not exist. When it is the same, the index gets its time.
	uint Check(uint uEntry, const SYSFILEINFO *pInfo);

	//Replaces the files of pOld (the current commit) with those of pNew, also in the index. uHow is a CHECKOUT_*.
	bool Checkout(const FileList *pOld, const FileList *pNew, uint uHow, bool bQuiet);
	bool CanHave(const char *sPath) const;		//Can a disk of TediOS have a file with this path?
	bool WriteEntry(uint uEntry);				//Writes the file of one entry of the index.
	bool WriteFile(const FILEENTRY *pEntry);	//The same for one that is not in the index.
	bool DeleteFile(const char *sPath);			//Also the directories that are empty then. It is no error if there is none.

private:
	WorkTree(const WorkTree &);
	WorkTree &operator=(const WorkTree &);

	bool ScanDirectory(const char *sPath, IgnoreRules *pRules, bool bInIndex, bool bAllFiles, bool *pFound);
	void SortNoCase(void);
	bool HasDirectory(const char *sPath);
	bool WriteBlob(const char *sPath, const OBJECTID *pId, uint *pSize, uint *pTime);
	void RemoveEmptyDirectories(const char *sPath);
	bool SkipBadNames(FileList *pFiles);
	bool IsInTheWay(const char *sPath, const TextList *pRemove);

	Repository *pRepository;
	GitIndex *pIndex;
	PodList<byte> States;
	TextList NewFiles;
	PodList<uint> NoCase;	//The entries of the index, sorted without capitals. Empty when it has to be made.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
