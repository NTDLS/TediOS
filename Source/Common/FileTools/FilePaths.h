////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILETOOLS_FILEPATHS_H_
#define _FILETOOLS_FILEPATHS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Complete paths, like "C:\Files\Notes.txt", and lists of them. For what Explore and Desktop do with files.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../SysCall.H"
#include "../Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SHORTCUT_EXTENSION	".lnk"
#define ZIP_EXTENSION		".zip"

namespace FilePaths {
	//All results have room for APPLICATION_MAX_PATH characters.
	void Join(char *sOut, const char *sDirectory, const char *sName);
	const char *NameOf(const char *sPath);				//The last part, "" for "C:\".
	void ParentOf(const char *sPath, char *sOut);		//"C:\" for something in the root directory.
	bool IsRoot(const char *sPath);						//"C:\"
	bool IsInside(const char *sPath, const char *sDirectory);	//Also when it is the directory itself.
	bool HasExtension(const char *sName, const char *sExtension);	//The extension with its dot.
	bool IsShortcut(const char *sName);
	bool IsApplication(const char *sName);
	bool IsDirectory(const char *sPath);				//It is there, and it is one.
	bool Exists(const char *sPath);

	bool GetDisk(const char *sPath, SYSDISKINFO *pOut);
	bool IsReadOnly(const char *sPath);					//Its disk can not be written, or is not there.

	//The name as it is displayed: without ".lnk", unless the user wants to see it. See Shortcut::ShowExtensions().
	void DisplayName(const char *sName, char *sOut);
	void TypeText(const SYSFILEINFO *pInfo, char *sOut, uint uSize);	//"Directory", "Shortcut", "TXT file".
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class PathList {
public:
	PathList(void);
	~PathList(void);

	bool Add(const char *sPath);		//False without memory.
	bool AddAll(const char *const *sPaths, uint uCount);
	void Clear(void);
	uint Count(void) const { return this->uCount; }
	const char *Get(uint uIndex) const { return this->sPaths[uIndex]; }
	const char *const *All(void) const { return this->sPaths; }
	void Describe(char *sOut, uint uSize) const;	//"Notes.txt", or "3 items".

private:
	PathList(const PathList &);
	PathList &operator=(const PathList &);

	char **sPaths;
	uint uCount;
	uint uSpace;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
