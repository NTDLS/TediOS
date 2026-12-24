////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_PATTERN_H_
#define _GIT_PATTERN_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Patterns for names, like "*.obj", and IgnoreRules: the files that Git does not see, from .gitignore in each directory and
        .git\info\exclude.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "GitCommon.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//"*", "?" and "[a-z]". With bPath those stop at a "/", and "**" does not. Capitals do not matter, like on the disk.
bool MatchPattern(const char *sPattern, const char *sText, bool bPath);
bool HasWildcard(const char *sText);

class IgnoreRules {
public:
	IgnoreRules(void) { }
	~IgnoreRules(void) { this->Cut(0); }

	uint Count(void) const { return this->Rules.Count(); }
	void Load(const char *sFile, const char *sBase);	//sBase is the directory that they are for: "" or like "Source/".
	void Cut(uint uCount);								//Forgets those that were loaded later.
	bool Ignores(const char *sPath, bool bDirectory) const;	//Only the path itself, not the directories that it is in.

private:
	IgnoreRules(const IgnoreRules &);
	IgnoreRules &operator=(const IgnoreRules &);

	struct RULE {
		char *sPattern;
		uint uBase;			//The length of the directory that it is for.
		char *sBase;
		bool bNot;			//"!name": do not ignore it after all.
		bool bDirectory;	//"name/"
		bool bPath;			//With a "/" it is for the whole path, otherwise for the name in any directory.
	};
	PodList<RULE> Rules;	//The last one that fits decides.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
