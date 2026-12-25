////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BUILDER_CPP_
#define _BUILDER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See Builder.h. The jobs and libraries are only freed when the application ends: until then, something can still need them.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Crypto/Sha256.h"

#include "Builder.h"
#include "ElfFile.h"
#include "Files.h"
#include "ObjectState.h"

static const char *const KernelDirectories[] = { "Core", "Drivers", "FileSystems", "HyperV", "Network", "Desktop", "USB", "Sound" };
static const char *const KernelLibraries[] = { "", "Crypto" };
static const char *const KernelAssemblies[] = { "Start", "BIOS", "ApStart" };	//The start comes first: it has the header.

#define COUNT(List)	(sizeof(List) / sizeof(List[0]))

//For the linker. The kernel only has to put addresses in tables and data (-z text). The file gets the names of the libraries that it really uses
//	(--as-needed).
#define LOAD_OPTIONS	"-z text -z now -z nocopyreloc -z noexecstack --as-needed --no-dynamic-linker --hash-style=sysv --build-id=sha1"
//Everything that a file needs must be in it or in its libraries (-z defs).
#define SHARED_OPTIONS	"-z defs " LOAD_OPTIONS
#define LINKER_TABLE	"_GLOBAL_OFFSET_TABLE_"		//The linker makes it: where the addresses are that the kernel fills in.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Builder::Builder(const String &Root)
	: ApplicationTools("CFLAGS"), KernelTools("KERNEL_CFLAGS"), DriverTools("DRIVER_CFLAGS"), CompileOutputs(true)
{
	this->CommonDirectory = Root + "\\Source\\Common";
	this->ObjectsDirectory = Root + "\\Obj";
	this->SystemDirectory = Root + "\\FileSystem";
	this->AppsDirectory = this->SystemDirectory + "\\Apps";
	this->LibrariesDirectory = this->SystemDirectory + "\\System\\Libraries";
	this->DriverSourcesDirectory = Root + "\\Source\\Drivers";
	this->DriversDirectory = this->SystemDirectory + "\\" DRIVER_DIRECTORY;
	this->VersionsDirectory = this->ObjectsDirectory + "\\Libraries";
	this->DevelopmentDirectory = this->SystemDirectory + "\\Development\\Libraries";
	this->StartObject = this->ObjectsDirectory + "\\start.obj";
	this->LinkerScript = this->CommonDirectory + "\\Application\\link.ld";
}

static String Quoted(const String &Text)
{
	return String("\"") + Text + "\"";
}

static int CompareFileNames(const String &First, const String &Second)
{
	return CompareNames(First.Text() + LastIndexOf(First.Text(), '\\') + 1, Second.Text() + LastIndexOf(Second.Text(), '\\') + 1);
}

static int ComparePaths(const String &First, const String &Second)
{
	return CompareNames(First.Text(), Second.Text());
}

static bool IsSource(const String &Path)
{
	const String Extension = Files::Extension(Path);
	return Extension.IsSameName(".cpp") || Extension.Is(".cc") || Extension.Is(".S") || Extension.Is(".c");
}

static SourcesFile *GetSourcesFile(const BuildTarget *pTarget)
{
	return new SourcesFile(Files::Directory(pTarget->Directory), Files::Name(pTarget->Directory), "Application.txt");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Builder::Build(List<BuildTarget *> &Targets, bool bAll, bool bClean)
{
	const uint uStart = GetTickCount();
	bool bApplications = false;
	for(uint uTarget = 0; uTarget < Targets.Count(); uTarget++)
	{
		if(!Targets[uTarget]->IsKernel())
		{
			bApplications = true;
			SourcesFile *pFile = GetSourcesFile(Targets[uTarget]);
			if(!pFile->OutputDirectory.IsEmpty())
			{
				Targets[uTarget]->OutputDirectory = pFile->OutputDirectory;
			}
			delete pFile;
		}
	}
	this->DeleteApplications(Targets, bAll);

	if(bApplications)
	{
		this->AddLibraries();
		this->AddAssembly(this->ApplicationTools, this->StartObject, this->CommonDirectory + "\\Application\\Start.asm");
		this->NoteObjects.Add(this->AddCommon(this->ApplicationTools, "Common", "Application", COMPILEROPTIONS()));
	}
	for(uint uTarget = 0; uTarget < Targets.Count(); uTarget++)
	{
		this->AddTarget(Targets[uTarget]);
	}
	this->Compile(bClean);

	printf("Linking...\n");
	this->LinkLibraries();
	List<Job *> LinkJobs;
	for(uint uTarget = 0; uTarget < Targets.Count(); uTarget++)
	{
		if(Targets[uTarget]->IsKernel())
		{
			this->AddSymbols(Targets[uTarget]);
		}
		LinkJobs.Add(this->GetLinkJob(Targets[uTarget]));
	}
	for(uint uDriver = 0; uDriver < this->Drivers.Count(); uDriver++)
	{
		LinkJobs.Add(this->GetLinkJob(this->Drivers[uDriver]));
	}
	Job::RunAll(LinkJobs);
	for(uint uDriver = 0; uDriver < this->Drivers.Count(); uDriver++)
	{
		this->CheckConstructors(this->Drivers[uDriver]->Name, this->GetOutput(this->Drivers[uDriver]));
	}
	for(uint uTarget = 0; uTarget < Targets.Count(); uTarget++)
	{
		if(!Targets[uTarget]->IsKernel() && this->GetUserObjects(Targets[uTarget]).Count() == 0)
		{
			this->CheckConstructors(Targets[uTarget]->Name, this->GetOutput(Targets[uTarget]));
		}
	}
	if(bApplications)
	{
		this->WriteDevelopmentFiles();
	}

	const uint uTenths = (GetTickCount() - uStart) / 100;
	if(Targets.Count() == 1)
	{
		printf("Build succeeded: %s, %u.%u seconds\n", Files::Name(this->GetOutput(Targets[0])).Text(), uTenths / 10, uTenths % 10);
	}
	else{
		printf("Build succeeded: the kernel, %u drivers, %u applications and %u libraries, %u.%u seconds\n", this->Drivers.Count(), Targets.Count() - 1,
			this->Libraries.Count(), uTenths / 10, uTenths % 10);
	}
}

void Builder::Compile(bool bClean)
{
	ObjectState State;
	List<Job *> Changed;
	for(uint uJob = 0; uJob < this->CompileJobs.Count(); uJob++)
	{
		if(bClean || !State.IsCurrent(this->CompileJobs[uJob]))
		{
			Changed.Add(this->CompileJobs[uJob]);
		}
	}
	if(Changed.Count())
	{
		printf("Compiling %u of %u files...\n", Changed.Count(), this->CompileJobs.Count());
	}
	for(uint uJob = 0; uJob < Changed.Count(); uJob++)
	{
		ObjectState::Remove(Changed[uJob]);
	}
	Job::RunAll(Changed, ObjectState::Save);
	Job::RunAll(this->AssembleJobs);
}

//Never leaves a stale application behind to be mistaken for a good build.
void Builder::DeleteApplications(const List<BuildTarget *> &Targets, bool bAll)
{
	Files::MakeDirectory(this->AppsDirectory);
	Files::MakeDirectory(this->LibrariesDirectory);
	Files::MakeDirectory(this->VersionsDirectory);
	if(bAll)
	{
		List<String> Old = Files::InDirectory(this->AppsDirectory);
		Old.Add(Files::InDirectory(this->LibrariesDirectory));
		for(uint uFile = 0; uFile < Old.Count(); uFile++)
		{
			const String Extension = Files::Extension(Old[uFile]);
			if(Extension.IsSameName(APPLICATION_EXTENSION) || Extension.IsSameName(LIBRARY_EXTENSION))
			{
				Files::Delete(Old[uFile]);
			}
		}
	}
	for(uint uTarget = 0; uTarget < Targets.Count(); uTarget++)
	{
		if(Targets[uTarget]->IsKernel())
		{
			Files::MakeDirectory(this->DriversDirectory);
			const List<String> Old = Files::InDirectory(this->DriversDirectory);
			for(uint uFile = 0; uFile < Old.Count(); uFile++)
			{
				if(Files::Extension(Old[uFile]).IsSameName(DRIVER_EXTENSION))
				{
					Files::Delete(Old[uFile]);
				}
			}
		}
		const String Output = this->GetOutput(Targets[uTarget]);
		Files::MakeDirectory(Files::Directory(Output));
		Files::Delete(Output);
	}
}

String Builder::GetOutput(const BuildTarget *pTarget)
{
	return pTarget->IsKernel() ? this->SystemDirectory + "\\KERNEL.BIN"
		: this->SystemDirectory + "\\" + pTarget->OutputDirectory + "\\" + pTarget->Name + APPLICATION_EXTENSION;
}

//The file for the kernel, and also for the linker, when something uses the library.
String Builder::GetOutput(const Library *pLibrary)
{
	return pLibrary->bArchive ? this->VersionsDirectory + "\\" + pLibrary->Name + ".a"
		: this->LibrariesDirectory + "\\" + pLibrary->Name + LIBRARY_EXTENSION;
}

String Builder::GetOutput(const Driver *pDriver)
{
	return this->DriversDirectory + "\\" + pDriver->Name + DRIVER_EXTENSION;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Libraries:

static SOURCEPATH NewSourcePath(const char *sPath)
{
	SOURCEPATH Source;
	Source.Path = sPath;
	return Source;
}

//Each directory in Common with sources is a library. The files in Common itself and the application library are one. Library.txt in the directory can add
//	more, see SourcesFile.
void Builder::AddLibraries(void)
{
	Library *pSystem = new Library();
	pSystem->Name = SYSTEM_LIBRARY;
	pSystem->Directories.Add(NewSourcePath(""));
	pSystem->Directories.Add(NewSourcePath("Application\\API"));
	pSystem->HeaderDirectories.Add("");
	pSystem->HeaderDirectories.Add("Application");
	pSystem->HeaderDirectories.Add("Application\\API");
	this->Libraries.Add(pSystem);

	const List<String> Directories = Files::InDirectory(this->CommonDirectory, true);
	for(uint uDirectory = 0; uDirectory < Directories.Count(); uDirectory++)
	{
		this->AddLibrary(Files::Name(Directories[uDirectory]));
	}
	for(uint uLibrary = 0; uLibrary < this->Libraries.Count(); uLibrary++)
	{
		this->AddLibrarySources(this->Libraries[uLibrary]);
	}
}

//Nothing if the directory has no sources.
void Builder::AddLibrary(const String &Name)
{
	SourcesFile *pFile = new SourcesFile(this->CommonDirectory, Name, "Library.txt");
	this->CopiedDirectories.Add(pFile->CopiedDirectories);
	const List<String> Own = Files::InDirectory(this->CommonDirectory + "\\" + Name);
	bool bSources = pFile->SourceDirectories.Count() != 0;
	for(uint uFile = 0; uFile < Own.Count(); uFile++)
	{
		bSources = bSources || IsSource(Own[uFile]);
	}
	if(!bSources || Name.Is("Application")) //That one has what goes into each file, see Build().
	{
		delete pFile;
		return;
	}

	Library *pLibrary = new Library();
	for(const char *sChar = Name.Text(); *sChar; sChar++)
	{
		pLibrary->Name += ToUpper(*sChar);
	}
	pLibrary->Directories.Add(NewSourcePath(Name.Text()));
	pLibrary->Directories.Add(pFile->SourceDirectories);
	pLibrary->HeaderDirectories.Add(Name);
	for(uint uInclude = 0; uInclude < pFile->UserIncludeDirectories.Count(); uInclude++)
	{
		const String &Include = pFile->UserIncludeDirectories[uInclude];
		pLibrary->HeaderDirectories.Add(Include);
		const List<String> Inner = Files::InTree(Files::Combine(this->CommonDirectory, Include), true);
		for(uint uInner = 0; uInner < Inner.Count(); uInner++)
		{
			pLibrary->HeaderDirectories.Add(Files::Relative(this->CommonDirectory, Inner[uInner]));
		}
	}
	pLibrary->CompilerOptions = pFile->CompilerOptions;
	pLibrary->LastOptions = pFile->LastOptions;
	pLibrary->SourceFiles = pFile->SourceFiles;
	pLibrary->bArchive = pFile->bArchive;
	pLibrary->ArchivePath = pFile->ArchivePath;
	pLibrary->bSeparate = pFile->bSeparate;
	pLibrary->NamedLibraries = pFile->UsedLibraries;
	pLibrary->UserOptions = pFile->UserOptions;
	pLibrary->UserDirectories = pFile->UserSourceDirectories;
	pLibrary->ExcludedFiles = new StringSet(true);
	for(uint uFile = 0; uFile < pFile->ExcludedFiles.Count(); uFile++)
	{
		pLibrary->ExcludedFiles->Add(pFile->ExcludedFiles.Text(uFile));
	}
	this->Libraries.Add(pLibrary);
	delete pFile;
}

//Once all libraries are known: the options can come from another one.
void Builder::AddLibrarySources(Library *pLibrary)
{
	COMPILEROPTIONS Options;
	Options.All = pLibrary->CompilerOptions;
	Options.Add(this->GetCLibraryOptions(pLibrary->NamedLibraries, pLibrary->bSeparate));
	Options.Add(pLibrary->LastOptions);
	for(uint uDirectory = 0; uDirectory < pLibrary->Directories.Count(); uDirectory++)
	{
		const SOURCEPATH &Directory = pLibrary->Directories[uDirectory];
		pLibrary->Objects.Add(this->AddCommon(this->ApplicationTools, "Common", Directory.Path, Options, Directory.Options, pLibrary->ExcludedFiles));
	}
	for(uint uFile = 0; uFile < pLibrary->SourceFiles.Count(); uFile++)
	{
		const SOURCEPATH &File = pLibrary->SourceFiles[uFile];
		pLibrary->Objects.Add(this->AddSource(this->ApplicationTools, this->CommonDirectory, File.Path,
			this->GetCommonObjects("Common", Files::Directory(File.Path)), Options, File.Options));
	}
	pLibrary->Objects.Sort(CompareFileNames);
	for(uint uDirectory = 0; uDirectory < pLibrary->UserDirectories.Count(); uDirectory++)
	{
		const SOURCEPATH &Directory = pLibrary->UserDirectories[uDirectory];
		pLibrary->UserObjects.Add(this->AddCommon(this->ApplicationTools, "Common", Directory.Path, pLibrary->UserOptions, Directory.Options));
	}
	pLibrary->UserObjects.Sort(CompareFileNames);
}

//Where code from others finds the headers of the C library: those of the separate one that it names, otherwise CRuntime. bCLibrary: it is one itself, and
//	only uses its own headers.
COMPILEROPTIONS Builder::GetCLibraryOptions(const List<String> &Names, bool bCLibrary)
{
	COMPILEROPTIONS Options;
	const List<Library *> Separate = this->FindSeparate(Names);
	for(uint uLibrary = 0; uLibrary < Separate.Count(); uLibrary++)
	{
		Options.Add(Separate[uLibrary]->UserOptions);
	}
	if(!bCLibrary && Options.All.IsEmpty())
	{
		Options.Cpp = String();
		Options.All = String(" -I") + Quoted(this->CommonDirectory + "\\CRuntime");
	}
	return Options;
}

Library *Builder::FindLibrary(const String &Name)
{
	for(uint uLibrary = 0; uLibrary < this->Libraries.Count(); uLibrary++)
	{
		if(this->Libraries[uLibrary]->Name.IsSameName(Name.Text()))
		{
			return this->Libraries[uLibrary];
		}
	}
	return NULL;
}

List<Library *> Builder::FindSeparate(const List<String> &Names)
{
	List<Library *> Found;
	for(uint uName = 0; uName < Names.Count(); uName++)
	{
		Library *pLibrary = this->FindLibrary(Names[uName]);
		if(pLibrary && pLibrary->bSeparate)
		{
			Found.Add(pLibrary);
		}
	}
	return Found;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Applications and the kernel:

//Finds all sources of a target. The objects with the start come first. The others are by name, so that the same files always give exactly the same
//	application.
void Builder::AddTarget(BuildTarget *pTarget)
{
	const String Directory = this->ObjectsDirectory + "\\" + pTarget->Name;
	Files::MakeDirectory(Directory);
	if(pTarget->IsKernel())
	{
		this->AddKernel(pTarget, Directory);
	}
	else{
		this->AddApplication(pTarget, Directory);
	}
}

void Builder::AddKernel(BuildTarget *pTarget, const String &ObjectDirectory)
{
	for(uint uAssembly = 0; uAssembly < COUNT(KernelAssemblies); uAssembly++)
	{
		String Output = ObjectDirectory + "\\";
		for(const char *sChar = KernelAssemblies[uAssembly]; *sChar; sChar++)
		{
			Output += ToLower(*sChar);
		}
		Output += ".obj";
		this->AddAssembly(this->KernelTools, Output, pTarget->SourceDirectory() + "\\Core\\" + KernelAssemblies[uAssembly] + ".asm");
		pTarget->Objects.Add(Output);
	}
	List<String> Objects;
	for(uint uDirectory = 0; uDirectory < COUNT(KernelDirectories); uDirectory++)
	{
		Objects.Add(this->AddSources(this->KernelTools, pTarget->SourceDirectory(), KernelDirectories[uDirectory], ObjectDirectory, COMPILEROPTIONS()));
	}
	for(uint uLibrary = 0; uLibrary < COUNT(KernelLibraries); uLibrary++)
	{
		Objects.Add(this->AddCommon(this->KernelTools, "KernelCommon", KernelLibraries[uLibrary], COMPILEROPTIONS()));
	}
	Objects.Sort(CompareFileNames);
	pTarget->Objects.Add(Objects);
	this->AddDrivers();
}

//Each directory in Source\Drivers is a driver, except Common, which has what several of them use. Driver.txt in the directory can add more sources, see
//	SourcesFile. They are always built together with the kernel.
void Builder::AddDrivers(void)
{
	const List<String> Directories = Files::InDirectory(this->DriverSourcesDirectory, true);
	for(uint uDirectory = 0; uDirectory < Directories.Count(); uDirectory++)
	{
		const String Name = Files::Name(Directories[uDirectory]);
		if(!Name.IsSameName("Common"))
		{
			this->AddDriver(Name);
		}
	}
}

void Builder::AddDriver(const String &Name)
{
	const String ObjectDirectory = this->ObjectsDirectory + "\\Drivers\\" + Name;
	Files::MakeDirectory(ObjectDirectory);
	SourcesFile *pFile = new SourcesFile(this->DriverSourcesDirectory, Name, "Driver.txt");
	COMPILEROPTIONS Options;
	Options.All = pFile->CompilerOptions;
	Options.Add(pFile->LastOptions);

	Driver *pDriver = new Driver();
	pDriver->Name = Name;
	pDriver->Objects = this->AddSources(this->DriverTools, this->DriverSourcesDirectory, Name, ObjectDirectory, Options, String(), &pFile->ExcludedFiles);
	for(uint uDirectory = 0; uDirectory < pFile->SourceDirectories.Count(); uDirectory++)
	{
		const SOURCEPATH &Directory = pFile->SourceDirectories[uDirectory];
		pDriver->Objects.Add(this->AddSources(this->DriverTools, this->DriverSourcesDirectory, Directory.Path, ObjectDirectory, Options, Directory.Options,
			&pFile->ExcludedFiles));
	}
	for(uint uFile = 0; uFile < pFile->SourceFiles.Count(); uFile++)
	{
		const SOURCEPATH &File = pFile->SourceFiles[uFile];
		pDriver->Objects.Add(this->AddSource(this->DriverTools, this->DriverSourcesDirectory, File.Path, ObjectDirectory, Options, File.Options));
	}
	pDriver->Objects.Sort(CompareFileNames);
	this->Drivers.Add(pDriver);
	delete pFile;
}

void Builder::AddApplication(BuildTarget *pTarget, const String &ObjectDirectory)
{
	pTarget->Objects.Add(this->StartObject);
	pTarget->Objects.Add(this->GetUserObjects(pTarget));

	//From the directory Apps, so that errors say which application they are in.
	const String Apps = Files::Directory(pTarget->Directory);
	SourcesFile *pFile = GetSourcesFile(pTarget);
	this->CopiedDirectories.Add(pFile->CopiedDirectories);
	COMPILEROPTIONS Options;
	Options.All = pFile->CompilerOptions;
	Options.Add(this->GetCLibraryOptions(pTarget->Libraries, false));
	Options.Add(pFile->LastOptions);

	List<String> Objects;
	if(Files::DirectoryExists(pTarget->SourceDirectory()))
	{
		Objects.Add(this->AddSources(this->ApplicationTools, Apps, Files::Relative(Apps, pTarget->SourceDirectory()), ObjectDirectory, Options));
	}
	for(uint uDirectory = 0; uDirectory < pFile->SourceDirectories.Count(); uDirectory++)
	{
		const SOURCEPATH &Directory = pFile->SourceDirectories[uDirectory];
		Objects.Add(this->AddSources(this->ApplicationTools, Apps, Directory.Path, ObjectDirectory, Options, Directory.Options, &pFile->ExcludedFiles));
	}
	for(uint uFile = 0; uFile < pFile->SourceFiles.Count(); uFile++)
	{
		const SOURCEPATH &File = pFile->SourceFiles[uFile];
		Objects.Add(this->AddSource(this->ApplicationTools, Apps, File.Path, ObjectDirectory, Options, File.Options));
	}
	Objects.Sort(CompareFileNames);
	pTarget->Objects.Add(Objects);
	delete pFile;
}

//What its libraries add to it, like the start of a C application.
List<String> Builder::GetUserObjects(const BuildTarget *pTarget)
{
	List<String> Objects;
	for(uint uName = 0; uName < pTarget->Libraries.Count(); uName++)
	{
		const Library *pLibrary = this->FindLibrary(pTarget->Libraries[uName]);
		if(pLibrary)
		{
			Objects.Add(pLibrary->UserObjects);
		}
	}
	return Objects;
}

void Builder::AddAssembly(const Toolchain &Tools, const String &Output, const String &Source)
{
	Job *pJob = new Job();
	pJob->Name = Source;
	pJob->Executable = Tools.Assembler;
	pJob->Arguments = Tools.AssemblerOptions + " -o " + Quoted(Output) + " " + Quoted(Source);
	pJob->Directory = Files::Directory(Source);
	pJob->Output = Output;
	this->AssembleJobs.Add(pJob);
}

//A directory in Common, or Common itself without a name. The kernel has objects of its own, which do not use the registers of the FPU and SSE.
List<String> Builder::AddCommon(const Toolchain &Tools, const char *sObjectDirectory, const String &Name, const COMPILEROPTIONS &Options,
	const String &LastOptions, const StringSet *pExcluded)
{
	return this->AddSources(Tools, this->CommonDirectory, Name, this->GetCommonObjects(sObjectDirectory, Name), Options, LastOptions, pExcluded);
}

String Builder::GetCommonObjects(const char *sObjectDirectory, const String &Name)
{
	const String Directory = Files::Combine(this->ObjectsDirectory + "\\" + sObjectDirectory, Name);
	Files::MakeDirectory(Directory);
	return Directory;
}

//Adds the sources in a directory, and returns their objects. Base: where the compiler runs, __FILE__ and errors have the path from there. LastOptions:
//	after all others. pExcluded: files that are not compiled, from Base.
List<String> Builder::AddSources(const Toolchain &Tools, const String &Base, const String &Name, const String &ObjectDirectory,
	const COMPILEROPTIONS &Options, const String &LastOptions, const StringSet *pExcluded)
{
	List<String> Objects;
	const List<String> Paths = Files::InDirectory(Files::Combine(Base, Name));
	for(uint uPath = 0; uPath < Paths.Count(); uPath++)
	{
		if(IsSource(Paths[uPath]))
		{
			const String Source = Files::Relative(Base, Paths[uPath]);
			if(!pExcluded || !pExcluded->Has(Source.Text()))
			{
				Objects.Add(this->AddSource(Tools, Base, Source, ObjectDirectory, Options, LastOptions));
			}
		}
	}
	return Objects;
}

//Adds one file, and returns its object. See AddSources().
String Builder::AddSource(const Toolchain &Tools, const String &Base, const String &Source, const String &ObjectDirectory, const COMPILEROPTIONS &Options,
	const String &LastOptions)
{
	const bool bC = Files::Extension(Source).Is(".c");
	const String Output = ObjectDirectory + "\\" + Files::WithoutExtension(Files::Name(Source)) + ".o";
	Job *pJob = new Job();
	pJob->Name = Source;
	pJob->Executable = bC ? Tools.CCompiler : Tools.Compiler;
	pJob->Arguments = String("-c ") + Quoted(Source) + " " + (bC ? Tools.CCompilerOptions : Tools.CompilerOptions) + Options.All
		+ (bC ? String() : Options.Cpp) + LastOptions + " -MMD -MF " + Quoted(ObjectState::ListPath(Output)) + " -o " + Quoted(Output);
	pJob->Directory = Base;
	pJob->Output = Output;

	const uint *puIndex = this->CompileOutputs.Find(Output.Text());
	if(!puIndex)
	{
		this->CompileOutputs.Add(Output.Text(), this->CompileJobs.Count());
		this->CompileJobs.Add(pJob);
		return Output;
	}
	if(!this->CompileJobs[*puIndex]->Name.Is(Source.Text()))
	{
		FailBuild("Two files make the same object: %s and %s", this->CompileJobs[*puIndex]->Name.Text(), Source.Text());
	}
	delete this->CompileJobs[*puIndex];
	this->CompileJobs[*puIndex] = pJob;
	return Output;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Linking:

//Links the libraries, first those that others use.
void Builder::LinkLibraries(void)
{
	this->FindUsedLibraries();
	for(uint uLinked = 0; uLinked < this->Libraries.Count(); )
	{
		List<Library *> Ready;
		String Rest;
		for(uint uLibrary = 0; uLibrary < this->Libraries.Count(); uLibrary++)
		{
			Library *pLibrary = this->Libraries[uLibrary];
			if(pLibrary->bLinked)
			{
				continue;
			}
			bool bReady = true;
			Rest += Rest.IsEmpty() ? "" : ", ";
			Rest += pLibrary->Name + " (";
			for(uint uUsed = 0; uUsed < pLibrary->Libraries.Count(); uUsed++)
			{
				bReady = bReady && pLibrary->Libraries[uUsed]->bLinked;
				Rest += uUsed ? ", " : "";
				Rest += pLibrary->Libraries[uUsed]->Name;
			}
			Rest += ")";
			if(bReady)
			{
				Ready.Add(pLibrary);
			}
		}
		if(!Ready.Count())
		{
			FailBuild("These libraries use each other: %s", Rest.Text());
		}
		this->LinkReady(Ready);
		uLinked += Ready.Count();
	}
}

void Builder::LinkReady(const List<Library *> &Ready)
{
	List<Job *> Jobs;
	for(uint uLibrary = 0; uLibrary < Ready.Count(); uLibrary++)
	{
		if(!Ready[uLibrary]->bArchive)
		{
			Ready[uLibrary]->Interface = this->GetInterface(Ready[uLibrary]);
			Jobs.Add(this->GetLinkJob(Ready[uLibrary]));
		}
		else if(!this->IsArchiveCurrent(Ready[uLibrary]))
		{
			Jobs.Add(this->GetArchiveJob(Ready[uLibrary]));
		}
	}
	Job::RunAll(Jobs);
	for(uint uLibrary = 0; uLibrary < Ready.Count(); uLibrary++)
	{
		if(!Ready[uLibrary]->bArchive)
		{
			this->CheckConstructors(Ready[uLibrary]->Name, this->GetOutput(Ready[uLibrary]));
		}
		Ready[uLibrary]->bLinked = true;
	}
}

//The names that each library has, and that it needs. NULL when nothing looks at them.
typedef struct _tag_Library_Symbols {
	const Library *pLibrary;
	StringSet *pDefined;
	StringSet *pNeeded;
} LIBRARYSYMBOLS;

void Builder::ReadSymbols(void *pContext, uint uIndex)
{
	LIBRARYSYMBOLS *pSymbols = &((LIBRARYSYMBOLS *)pContext)[uIndex];
	for(uint uObject = 0; pSymbols->pDefined && uObject < pSymbols->pLibrary->Objects.Count(); uObject++)
	{
		ElfFile File(pSymbols->pLibrary->Objects[uObject]);
		File.GetSymbols(true, pSymbols->pDefined);
		File.GetSymbols(false, pSymbols->pNeeded);
	}
}

//A library uses another one when its objects need something that only the other one has. What an archive needs is found when something is linked with it.
void Builder::FindUsedLibraries(void)
{
	const uint uCount = this->Libraries.Count();
	LIBRARYSYMBOLS *pSymbols = new LIBRARYSYMBOLS[uCount];
	for(uint uLibrary = 0; uLibrary < uCount; uLibrary++)
	{
		Library *pLibrary = this->Libraries[uLibrary];
		bool bNeeded = !pLibrary->bArchive;
		for(uint uOther = 0; uOther < uCount && !bNeeded; uOther++)
		{
			const List<Library *> Named = this->FindSeparate(this->Libraries[uOther]->NamedLibraries);
			for(uint uNamed = 0; uNamed < Named.Count(); uNamed++)
			{
				bNeeded = bNeeded || (Named[uNamed] == pLibrary && !this->Libraries[uOther]->bArchive);
			}
		}
		pSymbols[uLibrary].pLibrary = pLibrary;
		pSymbols[uLibrary].pDefined = bNeeded ? new StringSet() : NULL;
		pSymbols[uLibrary].pNeeded = bNeeded ? new StringSet() : NULL;
	}
	RunParallel(uCount, ReadSymbols, pSymbols);

	for(uint uLibrary = 0; uLibrary < uCount; uLibrary++)
	{
		Library *pLibrary = this->Libraries[uLibrary];
		if(pLibrary->bArchive)
		{
			continue;
		}
		pLibrary->Libraries = this->FindSeparate(pLibrary->NamedLibraries);
		const uint uNamed = pLibrary->Libraries.Count();
		bool *pbUsed = (bool *)calloc(uCount, sizeof(bool));
		if(!pbUsed)
		{
			FailBuild("There is not enough memory.");
		}
		for(uint uSymbol = 0; uSymbol < pSymbols[uLibrary].pNeeded->Count(); uSymbol++)
		{
			const char *sSymbol = pSymbols[uLibrary].pNeeded->Text(uSymbol);
			bool bFound = pSymbols[uLibrary].pDefined->Has(sSymbol);
			for(uint uOther = 0; uOther < uCount && !bFound; uOther++)
			{
				for(uint uUsed = 0; uUsed < uNamed && !bFound; uUsed++)
				{
					bFound = pLibrary->Libraries[uUsed] == this->Libraries[uOther] && pSymbols[uOther].pDefined->Has(sSymbol);
				}
			}
			for(uint uOther = 0; uOther < uCount && !bFound; uOther++)
			{
				if(!this->Libraries[uOther]->bSeparate && !this->Libraries[uOther]->bArchive && pSymbols[uOther].pDefined->Has(sSymbol))
				{
					pbUsed[uOther] = true;
				}
			}
		}
		for(uint uOther = 0; uOther < uCount; uOther++)
		{
			if(pbUsed[uOther])
			{
				pLibrary->Libraries.Add(this->Libraries[uOther]);
			}
		}
		free(pbUsed);
	}
	for(uint uLibrary = 0; uLibrary < uCount; uLibrary++)
	{
		delete pSymbols[uLibrary].pDefined;
		delete pSymbols[uLibrary].pNeeded;
	}
	delete[] pSymbols;
}

//A number for the headers in some directories, and for the interfaces of some libraries.
static String HashHeaders(const List<String> &Directories, const List<Library *> &Libraries)
{
	List<String> Headers;
	for(uint uDirectory = 0; uDirectory < Directories.Count(); uDirectory++)
	{
		const List<String> Paths = Files::InDirectory(Directories[uDirectory]);
		for(uint uPath = 0; uPath < Paths.Count(); uPath++)
		{
			if(Files::Extension(Paths[uPath]).IsSameName(".h"))
			{
				Headers.Add(Paths[uPath]);
			}
		}
	}
	Headers.Sort(ComparePaths);

	Sha256 Hash;
	for(uint uHeader = 0; uHeader < Headers.Count(); uHeader++)
	{
		uint uBytes;
		byte *pData = Files::ReadAll(Headers[uHeader], &uBytes);
		Hash.Add(pData, uBytes);
		free(pData);
	}
	for(uint uUsed = 0; uUsed < Libraries.Count(); uUsed++)
	{
		const String &Interface = Libraries[uUsed]->Interface;
		Hash.Add(Interface.Text(), Interface.Length());
	}
	byte Result[SHA256_SIZE];
	Hash.Finish(Result);
	String Text;
	for(uint uByte = 0; uByte < 8; uByte++)
	{
		char sByte[8];
		snprintf(sByte, sizeof(sByte), "%02X", Result[uByte]);
		Text += sByte;
	}
	return Text;
}

//See Library.Interface.
String Builder::GetInterface(const Library *pLibrary)
{
	List<String> Directories;
	for(uint uDirectory = 0; uDirectory < pLibrary->HeaderDirectories.Count(); uDirectory++)
	{
		Directories.Add(Files::Combine(this->CommonDirectory, pLibrary->HeaderDirectories[uDirectory]));
	}
	return pLibrary->Name + "_" + HashHeaders(Directories, pLibrary->Libraries);
}

//Changes with every change in a header of the kernel. A driver knows its structures from them, so the kernel only loads one with the same interface.
String Builder::GetInterface(const BuildTarget *pKernel)
{
	List<String> Directories;
	for(uint uDirectory = 0; uDirectory < COUNT(KernelDirectories); uDirectory++)
	{
		Directories.Add(pKernel->SourceDirectory() + "\\" + KernelDirectories[uDirectory]);
	}
	Directories.Add(this->CommonDirectory);
	return String("KERNEL_") + HashHeaders(Directories, List<Library *>());
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static int CompareSymbols(const String &First, const String &Second)
{
	return strcmp(First.Text(), Second.Text());
}

//Gives the kernel a table with the names and addresses of all its functions and variables, where it finds what a driver uses. It is a file for the
//	assembler, because only the linker knows the addresses.
void Builder::AddSymbols(BuildTarget *pKernel)
{
	StringSet Symbols;
	for(uint uObject = 0; uObject < pKernel->Objects.Count(); uObject++)
	{
		if(Files::Extension(pKernel->Objects[uObject]).Is(".o"))
		{
			ElfFile(pKernel->Objects[uObject]).GetSymbols(true, &Symbols);
		}
	}
	for(uint uDriver = 0; uDriver < this->Drivers.Count(); uDriver++)
	{
		this->CheckSymbols(this->Drivers[uDriver], Symbols);
	}
	List<String> Sorted;
	for(uint uSymbol = 0; uSymbol < Symbols.Count(); uSymbol++)
	{
		Sorted.Add(Symbols.Text(uSymbol));
	}
	Sorted.Sort(CompareSymbols);

	const String Interface = this->GetInterface(pKernel);
	const String Source = this->ObjectsDirectory + "\\" + pKernel->Name + "\\Symbols.asm";
	const String Output = this->ObjectsDirectory + "\\" + pKernel->Name + "\\symbols.obj";
	char sNumber[16];
	String Text("bits 64\nsection .rodata\nglobal gKernelSymbols, gKernelSymbolCount, gKernelInterface\nalign 8\ngKernelSymbols:\n");
	for(uint uSymbol = 0; uSymbol < Sorted.Count(); uSymbol++)
	{
		snprintf(sNumber, sizeof(sNumber), "%u", uSymbol);
		Text += String("extern $") + Sorted[uSymbol] + "\ndq N" + sNumber + ", $" + Sorted[uSymbol] + "\n";
	}
	snprintf(sNumber, sizeof(sNumber), "%u", Sorted.Count());
	Text += String("gKernelSymbolCount: dd ") + sNumber + "\ngKernelInterface: db '" + Interface + "', 0\n";
	for(uint uSymbol = 0; uSymbol < Sorted.Count(); uSymbol++)
	{
		snprintf(sNumber, sizeof(sNumber), "%u", uSymbol);
		Text += String("N") + sNumber + ": db '" + Sorted[uSymbol] + "', 0\n";
	}
	Files::WriteText(Source, Text);
	this->AssembleJobs.Clear();
	this->AddAssembly(this->KernelTools, Output, Source);
	Job::RunAll(this->AssembleJobs);
	pKernel->Objects.Add(Output);

	//Only StartDriver() can be seen from outside. The version is in a script, see GetLinkJob(Library).
	Files::WriteText(this->DriverVersion(), Interface + " { global: StartDriver; local: *; };\r\n");
}

String Builder::DriverVersion(void)
{
	return this->ObjectsDirectory + "\\Drivers\\Drivers.ver";
}

//The linker does not know the kernel, so it can not say that something is missing.
void Builder::CheckSymbols(const Driver *pDriver, const StringSet &KernelSymbols)
{
	StringSet Defined, Needed;
	for(uint uObject = 0; uObject < pDriver->Objects.Count(); uObject++)
	{
		ElfFile File(pDriver->Objects[uObject]);
		File.GetSymbols(true, &Defined);
		File.GetSymbols(false, &Needed);
	}
	String Missing;
	for(uint uSymbol = 0; uSymbol < Needed.Count(); uSymbol++)
	{
		const char *sSymbol = Needed.Text(uSymbol);
		if(!Defined.Has(sSymbol) && !KernelSymbols.Has(sSymbol) && strcmp(sSymbol, LINKER_TABLE) != 0)
		{
			Missing += Missing.IsEmpty() ? "" : ", ";
			Missing += sSymbol;
		}
	}
	if(!Missing.IsEmpty())
	{
		FailBuild("The driver %s uses something that the kernel does not have: %s", pDriver->Name.Text(), Missing.Text());
	}
	if(!Defined.Has("StartDriver"))
	{
		FailBuild("The driver %s has no StartDriver().", pDriver->Name.Text());
	}
}

//What it uses of the kernel stays open, see AddSymbols().
Job *Builder::GetLinkJob(const Driver *pDriver)
{
	const String Output = this->GetOutput(pDriver);
	return this->GetLinkJob(pDriver->Name, Output, this->LinkerScript, String("-shared -Bsymbolic -Ttext-segment=0 -soname ") + Files::Name(Output)
		+ " --version-script " + Quoted(this->DriverVersion()) + " " LOAD_OPTIONS " ", pDriver->Objects, String());
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The objects that are in an archive.
String Builder::GetArchiveList(const Library *pLibrary)
{
	return this->GetOutput(pLibrary) + ".objects";
}

static String JoinLines(const List<String> &Lines)
{
	String Text;
	for(uint uLine = 0; uLine < Lines.Count(); uLine++)
	{
		Text += uLine ? "\n" : "";
		Text += Lines[uLine];
	}
	return Text;
}

//Large ones take long, so they are only made again when an object is newer or others are in it.
bool Builder::IsArchiveCurrent(const Library *pLibrary)
{
	SYSFILEINFO Archive;
	const String ListFile = this->GetArchiveList(pLibrary);
	if(!Files::GetInfo(this->GetOutput(pLibrary), &Archive) || !Files::Exists(ListFile)
		|| !Files::ReadText(ListFile).Is(JoinLines(pLibrary->Objects).Text()))
	{
		return false;
	}
	for(uint uObject = 0; uObject < pLibrary->Objects.Count(); uObject++)
	{
		SYSFILEINFO Object;
		if(!Files::GetInfo(pLibrary->Objects[uObject], &Object) || Files::TimeNumber(&Object.Modified) >= Files::TimeNumber(&Archive.Modified))
		{
			return false;
		}
	}
	return true;
}

static void AddPaths(const String &Directory, const List<String> &Paths, String *pArguments)
{
	for(uint uPath = 0; uPath < Paths.Count(); uPath++)
	{
		*pArguments += uPath ? " \"" : "\"";
		*pArguments += Files::Relative(Directory, Paths[uPath]);
		*pArguments += '"';
	}
}

//Adds all to a new file, also those with the same name.
Job *Builder::GetArchiveJob(const Library *pLibrary)
{
	const String Output = this->GetOutput(pLibrary);
	Files::Delete(Output);
	Files::WriteText(this->GetArchiveList(pLibrary), JoinLines(pLibrary->Objects));
	Job *pJob = new Job();
	pJob->Name = pLibrary->Name;
	pJob->Executable = this->ApplicationTools.Archiver;
	pJob->Arguments = String("qcsD ") + Quoted(Output) + " ";
	AddPaths(this->ObjectsDirectory, pLibrary->Objects, &pJob->Arguments);
	pJob->Directory = this->ObjectsDirectory;
	pJob->Output = Output;
	return pJob;
}

//The library uses its own functions, also when an application has one with the same name (-Bsymbolic). Its version is in a script, which is the only way to
//	give the linker one.
Job *Builder::GetLinkJob(const Library *pLibrary)
{
	const String VersionPath = this->VersionsDirectory + "\\" + pLibrary->Name + ".ver";
	Files::WriteText(VersionPath, pLibrary->Interface + " { global: *; };\r\n");
	const String Output = this->GetOutput(pLibrary);
	return this->GetSharedLinkJob(pLibrary->Name, Output, String("-shared -Bsymbolic -Ttext-segment=0 -soname ") + Files::Name(Output)
		+ " --version-script " + Quoted(VersionPath), pLibrary->Objects, pLibrary->Libraries,
		pLibrary->bSeparate || pLibrary->NamedLibraries.Count() != 0);
}

Job *Builder::GetLinkJob(const BuildTarget *pTarget)
{
	const String Output = this->GetOutput(pTarget);
	if(pTarget->IsKernel())
	{
		return this->GetLinkJob(pTarget->Name, Output, pTarget->SourceDirectory() + "\\link.ld", String(), pTarget->Objects, String());
	}
	//Those in its Build.bat, and the one that all of them use.
	List<String> Names = pTarget->Libraries;
	Names.Add(SYSTEM_LIBRARY);
	List<Library *> Used;
	for(uint uName = 0; uName < Names.Count(); uName++)
	{
		Library *pLibrary = this->FindLibrary(Names[uName]);
		if(!pLibrary)
		{
			FailBuild("%s uses the library %s, which is not in Source\\Common.", pTarget->Name.Text(), Names[uName].Text());
		}
		Used.Add(pLibrary);
	}
	return this->GetSharedLinkJob(pTarget->Name, Output, "-e start", pTarget->Objects, Used, this->FindSeparate(pTarget->Libraries).Count() != 0);
}

//For an application or a library. bForOthers: it has code from others, which can need functions of the compiler. The linker only takes those that it uses.
Job *Builder::GetSharedLinkJob(const String &Name, const String &Output, const String &Options, const List<String> &Objects,
	const List<Library *> &Libraries, bool bForOthers)
{
	//Archives can need each other, so the linker looks in all of them until it finds nothing new.
	String Archives, Shared;
	for(uint uLibrary = 0; uLibrary < Libraries.Count(); uLibrary++)
	{
		String &Files = Libraries[uLibrary]->bArchive ? Archives : Shared;
		Files += String(" ") + Quoted(this->GetOutput(Libraries[uLibrary]));
	}
	String Last;
	if(!Archives.IsEmpty())
	{
		Last = String(" --start-group") + Archives + " --end-group";
	}
	Last += Shared;
	if(bForOthers)
	{
		Last += String(" ") + Quoted(this->ApplicationTools.CompilerLibrary);
	}
	List<String> AllObjects = Objects;
	AllObjects.Add(this->NoteObjects);
	return this->GetLinkJob(Name, Output, this->LinkerScript, Options + " " SHARED_OPTIONS " -rpath-link " + Quoted(this->LibrariesDirectory) + " ",
		AllObjects, Last);
}

//Last: after the objects.
Job *Builder::GetLinkJob(const String &Name, const String &Output, const String &Script, const String &Options, const List<String> &Objects,
	const String &Last)
{
	Job *pJob = new Job();
	pJob->Name = Name;
	pJob->Executable = this->ApplicationTools.Linker;
	pJob->Arguments = this->ApplicationTools.LinkerOptions + " " + Options + "-T " + Quoted(Script) + " -o " + Quoted(Output) + " ";
	AddPaths(this->ObjectsDirectory, Objects, &pJob->Arguments);
	pJob->Arguments += Last;
	pJob->Directory = this->ObjectsDirectory;
	pJob->Output = Output;
	return pJob;
}

//For everything without code that calls the constructors of its global objects.
void Builder::CheckConstructors(const String &Name, const String &Path)
{
	ElfFile File(Path);
	if(File.HasSection(".init_array"))
	{
		Files::Delete(Path);
		FailBuild("%s has a global object with a constructor. Nothing calls those, make it a pointer.", Name.Text());
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//What the linker in TediOS needs for an application:

#define DEVELOPMENT	"/Development/Libraries/"
#define LIBRARIES	"/System/Libraries"
#define HEADERS_DIRECTORY	"Development\\Includes"	//From FileSystem.

//Its start, the linker script, and the options. Main.rsp is for an application with a main(), which uses Newlib, and Application.rsp for one with an
//	ApplicationMain(). The paths in them are on the current disk. The start of those with a main() is Start.o, like that of all: here it is Main.o.
void Builder::WriteDevelopmentFiles(void)
{
	Files::MakeDirectory(this->DevelopmentDirectory);
	List<String> Copies = this->NoteObjects;
	Copies.Add(this->StartObject);
	String Start = this->ApplicationTools.LinkerOptions + " -e start " SHARED_OPTIONS " -rpath-link " LIBRARIES "\n-T " DEVELOPMENT
		+ Files::Name(this->LinkerScript) + "\n";
	for(uint uCopy = 0; uCopy < Copies.Count(); uCopy++)
	{
		Start += String(DEVELOPMENT) + Files::Name(Copies[uCopy]) + "\n";
	}
	Copies.Add(this->LinkerScript);
	for(uint uCopy = 0; uCopy < Copies.Count(); uCopy++)
	{
		Files::CopyIfChanged(Copies[uCopy], this->DevelopmentDirectory + "\\" + Files::Name(Copies[uCopy]));
	}
	const String System = LIBRARIES "/" SYSTEM_LIBRARY LIBRARY_EXTENSION "\n";
	Files::WriteText(this->DevelopmentDirectory + "\\Application.rsp", Start + System);

	const Library *pCLibrary = this->FindLibrary("NEWLIB");
	if(pCLibrary)
	{
		String Objects;
		for(uint uObject = 0; uObject < pCLibrary->UserObjects.Count(); uObject++)
		{
			Files::CopyIfChanged(pCLibrary->UserObjects[uObject], this->DevelopmentDirectory + "\\Main.o");
			Objects += DEVELOPMENT "Main.o\n";
		}
		Files::WriteText(this->DevelopmentDirectory + "\\Main.rsp", Start + Objects + LIBRARIES "/" + pCLibrary->Name + LIBRARY_EXTENSION "\n" + System);
	}

	//The functions of the compiler, without their debug information, which is most of the file.
	const String Functions = this->DevelopmentDirectory + "\\" + Files::Name(this->ApplicationTools.CompilerLibrary);
	if(!Functions.IsSameName(this->ApplicationTools.CompilerLibrary.Text()))
	{
		List<Job *> Jobs;
		Job *pJob = new Job();
		pJob->Name = Files::Name(Functions);
		pJob->Executable = this->ApplicationTools.Stripper;
		pJob->Arguments = String("-g -o ") + Quoted(Functions) + " " + Quoted(this->ApplicationTools.CompilerLibrary);
		pJob->Directory = this->ObjectsDirectory;
		pJob->Output = Functions;
		Jobs.Add(pJob);
		Job::RunAll(Jobs);
	}

	for(uint uLibrary = 0; uLibrary < this->Libraries.Count(); uLibrary++)
	{
		if(!this->Libraries[uLibrary]->ArchivePath.IsEmpty())
		{
			const String Target = Files::Combine(this->SystemDirectory, this->Libraries[uLibrary]->ArchivePath);
			Files::MakeDirectory(Files::Directory(Target));
			Files::CopyIfChanged(this->GetOutput(this->Libraries[uLibrary]), Target);
		}
	}
	this->CopyDirectories();
}

static List<String> GetCopiedFiles(const COPIEDDIRECTORY &Directory)
{
	List<String> Paths;
	if(Files::Exists(Directory.Source))
	{
		Paths.Add(Directory.Source);
		return Paths;
	}
	if(!Directory.bHeadersOnly)
	{
		return Files::InTree(Directory.Source);
	}
	const List<String> All = Files::InDirectory(Directory.Source);
	for(uint uPath = 0; uPath < All.Count(); uPath++)
	{
		if(Files::Extension(All[uPath]).IsSameName(".h"))
		{
			Paths.Add(All[uPath]);
		}
	}
	return Paths;
}

//What Library.txt and Application.txt copy, like the headers for a compiler in TediOS. The first of two files with the same name counts. All headers for
//	it come from here, so others are of files that do not exist any more.
void Builder::CopyDirectories(void)
{
	StringSet Copied(true);
	for(uint uDirectory = 0; uDirectory < this->CopiedDirectories.Count(); uDirectory++)
	{
		const COPIEDDIRECTORY &Directory = this->CopiedDirectories[uDirectory];
		const String TargetDirectory = Files::Combine(this->SystemDirectory, Directory.Target);
		const List<String> Paths = GetCopiedFiles(Directory);
		for(uint uPath = 0; uPath < Paths.Count(); uPath++)
		{
			const String Target = Files::Combine(TargetDirectory, Paths[uPath].IsSameName(Directory.Source.Text()) ? Files::Name(Paths[uPath])
				: Files::Relative(Directory.Source, Paths[uPath]));
			if(Copied.Add(Target.Text()))
			{
				Files::MakeDirectory(Files::Directory(Target));
				Files::CopyIfChanged(Paths[uPath], Target);
			}
		}
	}
	const List<String> Headers = Files::InTree(Files::Combine(this->SystemDirectory, HEADERS_DIRECTORY));
	for(uint uPath = 0; uPath < Headers.Count(); uPath++)
	{
		if(Copied.Add(Headers[uPath].Text()))
		{
			Files::Delete(Headers[uPath]);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
