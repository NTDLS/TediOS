////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _OBJECTSTATE_H_
#define _OBJECTSTATE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Knows if an object must be compiled again. Next to each is a file .state: the command that made it, and then two lines for the source and for every
        header that it includes, the path, and the time and size. When any of that is different, the object is out of date. Comparing for "different" instead
        of "newer" also finds an older file that was put back.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Job.h"

class ObjectState {
public:
	ObjectState(void) : Paths(true) { }
	bool IsCurrent(const Job *pJob);			//The same command made the object from the same files.
	static void Remove(const Job *pJob);		//Before compiling: what is there is not used again, also if the build is stopped.
	//After compiling. A file that was changed in the second in which the job started can have been read before or after that: normally the object is then
	//	compiled again the next time. bSavedBefore: it was before, like when an editor saves and then builds.
	static void Save(const Job *pJob, bool bSavedBefore);
	static void Save(const Job *pJob) { Save(pJob, false); }
	static String ListPath(const String &Object);	//The file in which the compiler lists the files that it used, with -MMD.

private:
	static String Stamp(const String &Path, ui64 *pTime = NULL);
	static List<String> ReadList(const Job *pJob);
	//Many files include the same headers, so each is only looked up once.
	StringSet Paths;
	List<String> Stamps;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
