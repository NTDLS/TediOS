////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SOURCESFILE_H_
#define _SOURCESFILE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Library.txt in the directory of a library, or Application.txt in that of an application, for code from others that is in several directories. A library
        without it only has the sources of its own directory, and an application those in Source.
    Tools\ApplicationBuilder\SourcesFile.cs says what can be in it: this reads the same files.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Strings.h"

//For the compiler. Each starts with a space, unless there are none.
typedef struct _tag_Compiler_Options {
	String All;		//For C and C++.
	String Cpp;		//Only for C++, after the others.

	void Add(const struct _tag_Compiler_Options &Other)
	{
		this->All += Other.All;
		this->Cpp += Other.Cpp;
	}
} COMPILEROPTIONS;

typedef struct _tag_Source_Path {
	String Path;		//Of a directory or a file, from Source\Common or from Source\Apps.
	String Options;		//For the compiler, only for this one. Starts with a space, unless there are none.
} SOURCEPATH;

typedef struct _tag_Copied_Directory {
	String Source;		//The full path. It can also be a file.
	String Target;		//From FileSystem.
	bool bHeadersOnly;	//Not those of the directories in it.
} COPIEDDIRECTORY;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class SourcesFile {
public:
	//Base: Source\Common, Source\Drivers or Source\Apps, where the compiler runs. Name: of the directory of the library, driver or application in it.
	SourcesFile(const String &Base, const String &Name, const char *sFileName);

	List<SOURCEPATH> SourceDirectories;
	List<SOURCEPATH> SourceFiles;		//Single files with their options. They are not compiled again with their directory.
	StringSet ExcludedFiles;			//Also those in SourceFiles.
	String CompilerOptions;
	COMPILEROPTIONS LastOptions;		//After those of the libraries that it uses.
	String OutputDirectory;				//Where the application goes, from FileSystem. Empty for Apps.
	bool bArchive;
	String ArchivePath;					//Where the archive goes for the linker in TediOS, from FileSystem. Empty when it does not.
	List<COPIEDDIRECTORY> CopiedDirectories;
	bool bSeparate;
	List<String> UserIncludeDirectories;
	COMPILEROPTIONS UserOptions;
	List<SOURCEPATH> UserSourceDirectories;
	List<String> UsedLibraries;			//The names of the separate libraries that this one uses.

private:
	void Add(const String &Keyword, const String &Value);
	void AddSourceFile(const String &Value);
	void AddCopy(const String &Value, bool bHeadersOnly);
	String IncludeOption(const String &Directory);
	SOURCEPATH GetSourceDirectory(const String &Value);
	String GetDirectory(const String &Name);
	String GetFile(const String &Name);
	String RelativePath(const String &Name);
	String Base;
	String Name;
	String Path;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
