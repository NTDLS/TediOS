////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_GITCONFIG_H_
#define _GIT_GITCONFIG_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The settings: .git\config of a repository, and AppData\Git\config for all of them. The first one has precedence. Both are the same format as
        everywhere else:

            [user]
                name = Ted
            [remote "origin"]
                url = https://example.com/ted/stuff.git

    A name here is "user.name" or "remote.origin.url". Capitals only matter in the middle part.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "GitCommon.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class GitConfig {
public:
	GitConfig(void);
	~GitConfig(void);

	bool Load(const char *sRepositoryFile);	//"" outside of a repository: then there are only the settings for all.

	const char *Get(const char *sName, const char *sDefault) const;	//The last one, if there are several.
	bool GetBool(const char *sName, bool bDefault) const;
	uint Count(void) const { return this->Values.Count(); }
	const char *NameAt(uint uIndex) const { return this->Values[uIndex].sName; }
	const char *ValueAt(uint uIndex) const { return this->Values[uIndex].sValue; }

	//Changes the file, and reads it again. sValue is NULL to remove it.
	bool Set(const char *sName, const char *sValue, bool bForAll);
	bool RemoveSection(const char *sSection);	//Like "remote.origin", in the repository.

private:
	GitConfig(const GitConfig &);
	GitConfig &operator=(const GitConfig &);

	struct VALUE {
		char *sName;
		char *sValue;
	};
	struct LINE {			//What a line of a file is.
		size_t uStart;
		size_t uEnd;		//After its line break, also of those that it goes on in.
		bool bSection;
		char sSection[256];	//The one that it is in, or starts.
		char sKey[128];		//"" if it is not a setting.
	};

	bool Reload(void);
	void Clear(void);
	void ReadFrom(const char *sPath);
	static bool NextLine(const ByteBuffer *pText, size_t *pPosition, LINE *pLine, ByteBuffer *pValue);
	static bool Split(const char *sName, char *sSection, char *sKey);

	PodList<VALUE> Values;
	char sRepository[APPLICATION_MAX_PATH];
	char sForAll[APPLICATION_MAX_PATH];
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
