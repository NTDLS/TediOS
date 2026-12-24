////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_REMOTE_H_
#define _GIT_REMOTE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Remotes: other repositories that this one has a name for, like "origin" for the one that it was cloned from. FetchRemote() gets the new
        commits of its branches, as "origin/main", and PushRemote() sends ours there.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Transport.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Fetch_Options {
	uint uDepth;			//0 for all commits.
	bool bPrune;			//Also removes our copies of branches that do not exist there anymore.
	bool bAllTags;			//Otherwise only those of commits that we get.
	bool bQuiet;
	bool bNoNames;			//Do not list the branches and tags that came, like for a clone.
	const char *sBranch;	//Only this one, NULL for all.
} FETCHOPTIONS;

typedef struct _tag_Push_Options {
	bool bForce;			//Also when commits get lost there.
	bool bTags;				//All tags too.
	bool bUpstream;			//Remember where it was sent, for "git pull".
	bool bQuiet;
} PUSHOPTIONS;

//sRemote is a name or an address. *pFetched is what sBranch, or the branch of its HEAD, is there. sHead becomes the name of that HEAD, like
//	"refs/heads/main", or "". Both can be NULL.
bool FetchRemote(Repository *pRepository, const char *sRemote, const FETCHOPTIONS *pOptions, OBJECTID *pFetched, char *sHead);

//Each of pWhat is "branch", "branch:name there" or ":name there" to delete it.
bool PushRemote(Repository *pRepository, const char *sRemote, const TextList *pWhat, const PUSHOPTIONS *pOptions);

//"origin/main" as a ref, for the branch "main" that git pull uses. False if the branch has none.
bool FindUpstream(Repository *pRepository, const char *sBranch, char *sRemote, char *sMerge, char *sTracking);

//"refs/heads/main" there is "refs/remotes/origin/main" here. False if it is not fetched.
bool TrackingName(Repository *pRepository, const char *sRemote, const char *sName, char *sOut);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
