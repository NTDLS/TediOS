////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _LIBRARY_H_
#define _LIBRARY_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What is built: libraries and applications.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SourcesFile.h"

#define SYSTEM_LIBRARY	"TEDIOS"	//The files in Common itself and the application library: every application uses that one.

//A library that applications share: a directory in Source\Common, like Forms.
class Library {
public:
	Library(void) : bArchive(false), bSeparate(false), bLinked(false), ExcludedFiles(NULL) { }
	~Library(void) { delete this->ExcludedFiles; }

	String Name;						//The name of its file without the extension, in upper case.
	List<SOURCEPATH> Directories;		//In Source\Common. An empty path is Common itself.
	List<String> HeaderDirectories;		//What applications include from it.
	String CompilerOptions;
	COMPILEROPTIONS LastOptions;		//After those of the libraries that it uses.
	List<SOURCEPATH> SourceFiles;		//Single files with their options.
	bool bArchive;						//What uses it gets a copy of the parts that it needs, instead of sharing it. Its file is an archive, .a.
	String ArchivePath;					//Where the archive goes for the linker in TediOS, from FileSystem. Empty when it does not.
	bool bSeparate;						//Only used by what names it: a C library has the same names as CRuntime.
	bool bLinked;
	StringSet *ExcludedFiles;			//Can be NULL.
	List<String> NamedLibraries;		//The separate libraries that it uses.
	COMPILEROPTIONS UserOptions;		//For the compiler, when it compiles an application that uses this library.
	List<SOURCEPATH> UserDirectories;
	List<String> UserObjects;			//Linked into each application that uses this library.
	List<String> Objects;
	List<Library *> Libraries;			//Those that it uses itself.
	//Changes with every change in a header, also in those of the libraries that it uses. A class can have another size then. It is the version of the
	//	library for the linker, which puts it in everything that uses the library: the kernel does not let an application use a library with another
	//	version than the one it was built with.
	String Interface;

private:
	Library(const Library &);
	Library &operator=(const Library &);
};

//An application to build, or the kernel.
class BuildTarget {
public:
	BuildTarget(const String &Line);	//Like: "C:\TediOS\Source\Apps\Notepad\" Notepad Forms Imaging
	bool IsKernel(void) const { return this->Name.IsSameName("Kernel"); }
	String SourceDirectory(void) const { return this->Directory + "\\Source"; }

	String Directory;
	String Name;					//Of its file, without the extension.
	List<String> Libraries;			//The directories in Common that it uses besides the application library, like Forms.
	String OutputDirectory;			//From FileSystem.
	List<String> Objects;			//To link, in this order.
};

//A driver that the kernel loads: a directory in Source\Drivers.
class Driver {
public:
	String Name;					//Of its file, without the extension.
	List<String> Objects;			//To link, in this order.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
