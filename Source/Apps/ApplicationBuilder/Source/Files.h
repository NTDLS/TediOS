////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILES_H_
#define _FILES_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Paths, and files that must be there: when something does not work, the build ends and says why.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Strings.h"

namespace Files {
	String Combine(const String &Directory, const String &Path);	//Path itself if it is complete. Without "." and "..".
	String Full(const char *sPath);				//Complete, without "." and "..".
	String Relative(const String &Directory, const String &Path);	//Both complete: "..\Common\Gcc".
	String Directory(const String &Path);		//Without the "\" at the end.
	String Name(const String &Path);
	String Extension(const String &Path);		//With the dot, empty if there is none.
	String WithoutExtension(const String &Path);

	bool Exists(const String &Path);			//A file.
	bool DirectoryExists(const String &Path);
	//Their complete paths, by name.
	List<String> InDirectory(const String &Path, bool bDirectories = false);
	List<String> InTree(const String &Path, bool bDirectories = false);	//Also in the directories in it.

	void MakeDirectory(const String &Path);		//Also those that it is in.
	void Delete(const String &Path);			//Nothing if it is not there.
	void Copy(const String &From, const String &To);
	void CopyIfChanged(const String &From, const String &To);	//Not if the same file has been copied already.
	String ReadText(const String &Path);
	byte *ReadAll(const String &Path, uint *pBytes);	//For free().
	void WriteText(const String &Path, const String &Text);
	List<String> ReadLines(const String &Path);
	bool GetInfo(const String &Path, SYSFILEINFO *pOut);
	ui64 TimeNumber(const SYSFILETIME *pTime);	//A later time is larger.
	ui64 CurrentTime(void);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
