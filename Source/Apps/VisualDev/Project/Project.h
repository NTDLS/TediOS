////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _VISUALDEV_PROJECT_H_
#define _VISUALDEV_PROJECT_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Project: the files of an application and how it is built, in a .vdproj file. That is JSON, see Documentation/Guide/VisualDev.md:

            Project Current;
            String Why;
            if(!Current.Load("C:\\Projects\\Hello\\Hello.vdproj", &Why)) ...

    Paths in it are from the directory of the project. In the file they have "/", in memory "\".
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../ApplicationBuilder/Source/Strings.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PROJECT_EXTENSION		".vdproj"
#define PROJECT_LIBRARY			".bxl"			//When the output ends in it, the project makes a library.

#define FOLDER_SOURCES			"Source Files"	//Where Visual Dev puts new files.
#define FOLDER_HEADERS			"Header Files"
#define FOLDER_OTHERS			"Other Files"

//What a file is, by its extension.
enum FILEKIND {
	FILEKIND_OTHER = 0,
	FILEKIND_CPP,
	FILEKIND_C,
	FILEKIND_GAS,			//Assembly for as, .s or .S.
	FILEKIND_NASM,			//.asm
	FILEKIND_HEADER
};

//How the compiler optimizes.
enum OPTIMIZE {
	OPTIMIZE_NONE = 0,
	OPTIMIZE_SPEED,
	OPTIMIZE_SIZE,
	OPTIMIZE_COUNT
};

//A folder in the project pane. It is not one on the disk.
class ProjectFolder {
public:
	String Name;
	List<String> Files;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Project {
public:
	Project(void);

	//False with the reason, a whole sentence. The project is empty then.
	bool Load(const char *sPath, String *pWhy);
	bool Save(String *pWhy) const;
	void Clear(void);

	bool IsOpen(void) const { return !this->Path.IsEmpty(); }
	String Directory(void) const;
	String FullPath(const String &Relative) const;		//Empty if it would be too long.
	String RelativePath(const String &Full) const;
	String OutputPath(void) const { return this->FullPath(this->Output); }
	bool IsLibrary(void) const;

	bool FindFile(const String &Relative, uint *pFolder = NULL, uint *pFile = NULL) const;
	ProjectFolder *FindFolder(const char *sName, bool bCreate);	//NULL if there is none.
	void AddFile(const String &Relative, const char *sFolder = NULL);	//NULL: the folder for this kind of file. Nothing if it is there already.
	void RemoveFile(uint uFolder, uint uFile);
	void RemoveFolder(uint uFolder);

	static FILEKIND KindOf(const String &Path);
	static bool IsCompiled(FILEKIND eKind) { return eKind != FILEKIND_OTHER && eKind != FILEKIND_HEADER; }

	String Path;				//Of the .vdproj file.
	String Name;
	String Output;				//Like "Bin\Hello.bxe".
	String Intermediate;		//The directory for the objects.
	List<String> Headers;		//Directories in which #include looks.
	List<String> Defines;		//NAME or NAME=value.
	List<String> Libraries;		//Those that are not in the SDK, like "MYLIB" for MYLIB.BXL.
	List<String> LibraryDirectories;
	OPTIMIZE eOptimize;
	bool bWarnings;				//All that are usually useful.
	bool bDebug;				//For the debugger. The linker can also say in which line something is missing.
	String Standard;			//Of C++, like "gnu++17".
	String CompilerOptions;		//As they are typed.
	String LinkerOptions;
	String Arguments;			//For running it.
	List<ProjectFolder> Folders;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
