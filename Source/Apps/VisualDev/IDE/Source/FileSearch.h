////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _VISUALDEV_FILESEARCH_H_
#define _VISUALDEV_FILESEARCH_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    FileSearch: looks for a text in many files, a few at a time, so that the form keeps working:

            Search.Start("Printf", FIND_WORD);
            Search.AddFile("C:\\Projects\\Hello\\Main.cpp");
            Search.AddTree("C:\\Development\\Includes");
            while(Search.Step(50, &Out)) ...						//Milliseconds. Adds lines like "C:\...\Main.cpp:12: 	printf(...)"
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../ApplicationBuilder/Source/Strings.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class FileSearch {
public:
	FileSearch(void);
	void Start(const String &Find, uint uFlags);	//FIND_CASE and FIND_WORD.
	void AddFile(const String &Path);
	void AddTree(const String &Directory) { this->Trees.Add(Directory); }
	bool Step(uint uMilliseconds, String *pOut);	//False when all was searched.
	void Stop(void);
	bool IsRunning(void) const { return this->bRunning; }
	uint Matches(void) const { return this->uMatches; }
	uint MatchingFiles(void) const { return this->uMatching; }
	uint SearchedFiles(void) const { return this->uNextFile; }

private:
	void SearchFile(const String &Path, String *pOut);

	String Find;
	uint uFlags;
	List<String> Paths;
	List<String> Trees;
	uint uNextFile;
	uint uNextTree;
	uint uMatches;
	uint uMatching;
	bool bRunning;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
