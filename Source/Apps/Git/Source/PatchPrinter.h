////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_PATCHPRINTER_H_
#define _GIT_PATCHPRINTER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Displays what is different between two lists of files, for diff, show, log and merge.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "WorkTree.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CHANGES_PATCH		0x01	//The lines.
#define CHANGES_STAT		0x02	//How many lines of each file.
#define CHANGES_NAMES		0x04	//Only the paths.
#define CHANGES_STATUS		0x08	//The paths with M, A or D.

typedef struct _tag_Change_View {
	uint uStyle;			//CHANGES_*
	PathFilter *pFilter;	//NULL for all files.
	bool bWorkTree;			//The new files are those on the disk, and not in the repository.
} CHANGEVIEW;

//Both lists must be sorted. *pCount gets how many files are different, it can be NULL.
bool PrintChanges(Repository *pRepository, const FileList *pOld, const FileList *pNew, const CHANGEVIEW *pView, uint *pCount);

//The numbers of lines, after a merge.
void PrintChangeSummary(Repository *pRepository, const FileList *pOld, const FileList *pNew);

//Does anything that fits the filter differ?
bool HasChanges(const FileList *pOld, const FileList *pNew, PathFilter *pFilter);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
