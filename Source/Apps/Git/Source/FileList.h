////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_FILELIST_H_
#define _GIT_FILELIST_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    FileList: all files of a commit, by path. GitIndex: the file .git\index, the files that the next commit will have. "git add" changes it.
    Paths are from the directory of the repository, with "/".

    The index also has the size and time that each file had when it was the same as its object. So a file that still has those does not have to be
        read to know that it has not changed.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "GitCommon.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_File_Entry {
	char *sPath;
	uint uMode;			//MODE_*
	OBJECTID Id;
	uint uSize;			//These two are only in the index, 0 if they are not known.
	uint uTime;
	byte uStage;		//0, or in a conflict: 1 is the common one, 2 is ours, 3 is theirs. Then there is none with 0.
	bool bSkip;			//It is not on the disk on purpose, because the disk can not have its name.
} FILEENTRY;

class FileList {
public:
	FileList(void) { }
	~FileList(void) { this->Clear(); }

	uint Count(void) const { return this->Entries.Count(); }
	FILEENTRY &operator[](uint uIndex) { return this->Entries[uIndex]; }
	const FILEENTRY &operator[](uint uIndex) const { return this->Entries[uIndex]; }

	void Append(const char *sPath, uint uMode, const OBJECTID *pId);	//At the end. Sort() when that is not where it belongs.
	void Append(const FILEENTRY *pEntry);
	void Sort(void);
	int Find(const char *sPath) const;		//The first one with this path, -1 if there is none.
	uint LowerBound(const char *sPath) const;	//The first one that is not before it.
	void Clear(void);
	void Swap(FileList *pOther) { this->Entries.Swap(&pOther->Entries); }

protected:
	PodList<FILEENTRY> Entries;		//By path, then by stage.

private:
	FileList(const FileList &);
	FileList &operator=(const FileList &);
};

class GitIndex : public FileList {
public:
	GitIndex(void);

	bool Read(const char *sPath);		//An index that does not exist is empty.
	bool Write(void);					//Always writes it.
	bool WriteIfChanged(void);

	FILEENTRY *Set(const char *sPath, uint uMode, const OBJECTID *pId);	//Adds or replaces it, and ends a conflict.
	void SetStage(const char *sPath, uint uStage, uint uMode, const OBJECTID *pId);
	bool Remove(const char *sPath);		//With all stages. False if it was not there.
	void Touch(void) { this->bChanged = true; }
	bool HasConflicts(void) const;
	uint WrittenTime(void) const { return this->uWritten; }	//Of the file, 0 if there was none.

private:
	char sFile[APPLICATION_MAX_PATH];
	uint uWritten;
	bool bChanged;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
