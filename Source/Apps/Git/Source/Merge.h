//LINE
#ifndef _GIT_MERGE_H_
#define _GIT_MERGE_H_
//LINE
/*
    Puts another commit and the current one together, for "git merge" and "git pull". When the current commit is a part of the other one's
        history, the branch only moves on. Otherwise the changes of both since their last common commit go together, and a commit with two parents
        is made. Where both changed the same lines of a file, the user has to decide: the file gets both, and the index has all three versions.
*/
//LINE

#include "WorkTree.h"

//LINE

#define MERGE_ERROR		0
#define MERGE_DONE		1
#define MERGE_CONFLICT	2

//sName is what the user called it, sMessage the message of the commit. bOnlyForward: never makes a commit.
uint MergeCommit(Repository *pRepository, const OBJECTID *pTheirs, const char *sName, const char *sMessage, bool bOnlyForward, bool bCommit);

//LINE
#endif
