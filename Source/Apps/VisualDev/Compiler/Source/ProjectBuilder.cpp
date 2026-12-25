////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _VDBUILD_PROJECTBUILDER_CPP_
#define _VDBUILD_PROJECTBUILDER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ProjectBuilder, see ProjectBuilder.h. What it prints is what Visual C++ prints, and the messages of the compiler are as they are. The IDE finds the
        places of the errors in them.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/String.H"
#include "../../../../Common/sprintf.H"
#include "../../../../Common/Application/API.h"

#include "../../../ApplicationBuilder/Source/Files.h"
#include "../../../ApplicationBuilder/Source/ObjectState.h"
#include "ProjectBuilder.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SDK_OPTIONS			"Development\\SDK.rsp"
#define LIBRARIES_DIRECTORY	"System\\Libraries"
#define MEMORY_FOR_JOB		((ui64)256 * 1024 * 1024)	//What g++ needs for a file with the C++ library, about.

static Mutex OutputMutex;	//The messages of two do not mix. Also for the counts.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The full path of what comes with TediOS, on the disk that this application is on.
static String SystemFile(const char *sName)
{
	char sPath[APPLICATION_MAX_PATH];
	if(!FindSystemFile(sName, sPath))
	{
		FailBuild("%s was not found. It comes with TediOS.", sName);
	}
	return String(sPath);
}

static bool Contains(const String &Text, const char *sFind)
{
	const uint uFind = strlen(sFind);
	for(uint uAt = 0; uAt + uFind <= Text.Length(); uAt++)
	{
		if(strncmp(Text.Text() + uAt, sFind, uFind) == 0)
		{
			return true;
		}
	}
	return false;
}

//An argument as Job::Arguments has them: a quote in it has a \ before it.
static String Quoted(const String &Text)
{
	String Out(" \"");
	for(const char *sText = Text.Text(); *sText; sText++)
	{
		Out += (*sText == '"') ? "\\" : "";
		Out += *sText;
	}
	return Out + "\"";
}

ProjectBuilder::ProjectBuilder(const Project *pProject)
{
	this->pProject = pProject;
	this->Directory = pProject->Directory();
	this->ObjectsDirectory = pProject->FullPath(pProject->Intermediate);
	this->Output = pProject->OutputPath();
	this->LinkStatePath = this->ObjectsDirectory + "\\" + Files::Name(this->Output) + ".link";
	this->bCpp = false;
	this->uErrors = 0;
	this->uWarnings = 0;
}

ProjectBuilder::~ProjectBuilder(void)
{
	for(uint uJob = 0; uJob < this->Jobs.Count(); uJob++)
	{
		delete this->Jobs[uJob];
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//"Source\Hello.cpp" is "Obj\Source\Hello.cpp.o", so Hello.c next to it is another one. A file that is not below the project has "__" for "..".
String ProjectBuilder::ObjectPath(const String &Source) const
{
	String Name;
	for(const char *sText = Source.Text(); *sText; sText++)
	{
		if(sText[0] == '.' && sText[1] == '.' && (sText[2] == '\\' || sText[2] == '\0'))
		{
			Name += "__";
			sText++;
		}
		else{
			Name += (*sText == ':') ? '_' : *sText;
		}
	}
	return this->ObjectsDirectory + "\\" + Name + ".o";
}

String ProjectBuilder::CompilerOptions(FILEKIND eKind) const
{
	const Project *pFrom = this->pProject;
	String Options;
	if(eKind == FILEKIND_NASM)
	{
		Options = pFrom->bDebug ? " -f elf64 -g -F dwarf" : " -f elf64";
	}
	else{
		static const char * const gOptimizeOptions[OPTIMIZE_COUNT] = { " -O0", " -O2", " -Os" };
		Options = gOptimizeOptions[pFrom->eOptimize];
		Options += pFrom->bWarnings ? " -Wall" : "";
		Options += pFrom->bDebug ? " -g" : "";
		Options += pFrom->IsLibrary() ? " -fPIC" : "";
		Options += " -fdiagnostics-column-unit=byte";	//A tab is one character for the editor, not 8.
	}
	if(eKind == FILEKIND_CPP)
	{
		//The libraries of TediOS have no information about types, so a class made from Form would not link with it.
		Options += pFrom->Standard.IsEmpty() ? String() : String(" -std=") + pFrom->Standard;
		Options += " -fno-rtti";
		//Otherwise the debugger does not know what is in a class of a library, like Form.
		Options += pFrom->bDebug ? " -femit-class-debug-always" : "";
	}
	for(uint uDefine = 0; uDefine < pFrom->Defines.Count(); uDefine++)
	{
		Options += Quoted(String("-D") + pFrom->Defines[uDefine]);
	}
	for(uint uHeaders = 0; uHeaders < pFrom->Headers.Count(); uHeaders++)
	{
		Options += Quoted(String("-I") + pFrom->Headers[uHeaders]);
	}
	if(eKind != FILEKIND_NASM && !pFrom->CompilerOptions.IsEmpty())
	{
		Options += String(" ") + pFrom->CompilerOptions;
	}
	return Options;
}

bool ProjectBuilder::AddJobs(void)
{
	String Compilers[FILEKIND_HEADER];	//By FILEKIND, looked up when it is needed.
	bool bAll = true;
	for(uint uFolder = 0; uFolder < this->pProject->Folders.Count(); uFolder++)
	{
		const List<String> &Sources = this->pProject->Folders[uFolder].Files;
		for(uint uFile = 0; uFile < Sources.Count(); uFile++)
		{
			const FILEKIND eKind = Project::KindOf(Sources[uFile]);
			if(!Project::IsCompiled(eKind))
			{
				continue;
			}
			if(!Files::Exists(this->pProject->FullPath(Sources[uFile])))
			{
				printf("%s:1: error: this file of the project does not exist\n", Sources[uFile].Text());
				this->uErrors++;
				bAll = false;
				continue;
			}
			if(Compilers[eKind].IsEmpty())
			{
				Compilers[eKind] = SystemFile((eKind == FILEKIND_CPP) ? "Apps\\G++" APPLICATION_EXTENSION
					: (eKind == FILEKIND_NASM) ? "Apps\\Nasm" APPLICATION_EXTENSION : "Apps\\Gcc" APPLICATION_EXTENSION);
			}
			this->bCpp = this->bCpp || eKind == FILEKIND_CPP;

			Job *pJob = new Job();
			pJob->Name = Sources[uFile];
			pJob->Executable = Compilers[eKind];
			pJob->Directory = this->Directory;
			pJob->Output = this->ObjectPath(Sources[uFile]);
			const String List = Quoted(ObjectState::ListPath(pJob->Output));
			pJob->Arguments = (eKind == FILEKIND_NASM) ? this->CompilerOptions(eKind) + " -MD" + List : String(" -c") + this->CompilerOptions(eKind) + " -MMD -MF" + List;
			//Only with the preprocessor there is a list of headers, and the defines work.
			pJob->Arguments += (eKind == FILEKIND_GAS) ? " -x assembler-with-cpp" : "";
			pJob->Arguments += String(" -o") + Quoted(pJob->Output) + Quoted(Sources[uFile]);
			this->Jobs.Add(pJob);
		}
	}
	return bAll;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ProjectBuilder::Count(const String &Text)
{
	static const char * const gErrors[] = { ": error: ", ": fatal error: ", ": error in ", ": undefined reference to ", ": multiple definition of ", ": cannot find " };
	const char *sLine = Text.Text();
	while(*sLine)
	{
		const int iLength = IndexOf(sLine, '\n');
		const String Line = (iLength >= 0) ? String(sLine, iLength) : String(sLine);
		sLine += Line.Length() + ((iLength >= 0) ? 1 : 0);
		bool bError = false;
		for(uint uError = 0; uError < sizeof(gErrors) / sizeof(gErrors[0]) && !bError; uError++)
		{
			bError = Contains(Line, gErrors[uError]);
		}
		this->uErrors += bError ? 1 : 0;
		this->uWarnings += (!bError && Contains(Line, ": warning: ")) ? 1 : 0;
	}
}

//How many compilers can run at the same time without using all of the memory.
uint ProjectBuilder::MostJobs(void)
{
	SYSMEMORYINFO Info;
	GetMemoryInfo(&Info);
	const ui64 uJobs = Info.Status.uBytesFree / MEMORY_FOR_JOB;
	return uJobs ? (uint)uJobs : 1;
}

typedef struct _tag_Compile_Work {
	ProjectBuilder *pBuilder;
	const List<Job *> *pJobs;
	volatile uint uFailed;
} COMPILEWORK;

//Of RunParallel().
void ProjectBuilder::CompileOne(void *pContext, uint uIndex)
{
	COMPILEWORK *pWork = (COMPILEWORK *)pContext;
	Job *pJob = (*pWork->pJobs)[uIndex];
	String Text;
	const bool bOK = pJob->Run(&Text);
	if(bOK)
	{
		ObjectState::Save(pJob, true);
	}
	OutputMutex.Lock();
	printf("%s\n", pJob->Name.Text());
	if(!Text.IsEmpty())
	{
		printf("%s\n", Text.Text());
	}
	const uint uBefore = pWork->pBuilder->uErrors;
	pWork->pBuilder->Count(Text);
	if(!bOK && pWork->pBuilder->uErrors == uBefore)
	{
		printf("%s:1: error: the compiler has failed\n", pJob->Name.Text());
		pWork->pBuilder->uErrors++;
	}
	OutputMutex.Unlock();
	if(!bOK)
	{
		(void)AtomicAdd(&pWork->uFailed, 1);
	}
}

//All of them, also after an error: so all errors are known at once.
bool ProjectBuilder::Compile(const List<Job *> &Jobs)
{
	if(!Jobs.Count())
	{
		return true;
	}
	printf("Compiling...\n");
	Files::Delete(this->LinkStatePath);
	for(uint uJob = 0; uJob < Jobs.Count(); uJob++)
	{
		Files::MakeDirectory(Files::Directory(Jobs[uJob]->Output));
		ObjectState::Remove(Jobs[uJob]);
	}
	COMPILEWORK Work = { this, &Jobs, 0 };
	RunParallel(Jobs.Count(), CompileOne, &Work, MostJobs());
	return Work.uFailed == 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void AddStamp(String *pState, const String &Path)
{
	SYSFILEINFO Info;
	char sStamp[64];
	const bool bThere = Files::GetInfo(Path, &Info);
	snprintf(sStamp, sizeof(sStamp), " %llu %llu\r\n", bThere ? Files::TimeNumber(&Info.Modified) : 0ull, bThere ? Info.uSize : 0ull);
	*pState += Path + sStamp;
}

//An application only starts with the version of a library that it was linked with, so the libraries of TediOS are a part of it.
String ProjectBuilder::LinkState(const Job *pLink) const
{
	String State = pLink->CommandLine() + "\r\n";
	for(uint uJob = 0; uJob < this->Jobs.Count(); uJob++)
	{
		AddStamp(&State, this->Jobs[uJob]->Output);
	}
	AddStamp(&State, SystemFile(SDK_OPTIONS));
	List<String> Libraries = Files::InDirectory(SystemFile(LIBRARIES_DIRECTORY));
	for(uint uDirectory = 0; uDirectory < this->pProject->LibraryDirectories.Count(); uDirectory++)
	{
		const String Path = this->pProject->FullPath(this->pProject->LibraryDirectories[uDirectory]);
		if(Files::DirectoryExists(Path))
		{
			Libraries.Add(Files::InDirectory(Path));
		}
	}
	for(uint uLibrary = 0; uLibrary < Libraries.Count(); uLibrary++)
	{
		const String Extension = Files::Extension(Libraries[uLibrary]);
		if((Extension.IsSameName(PROJECT_LIBRARY) || Extension.IsSameName(".a")) && !Libraries[uLibrary].IsSameName(this->Output.Text()))
		{
			AddStamp(&State, Libraries[uLibrary]);
		}
	}
	return State;
}

bool ProjectBuilder::ReplaceOutput(void)
{
	if(!Files::Exists(this->Output) || FileSystem::DeleteFile(this->Output.Text()))
	{
		return true;
	}
	if(FileSystem::LastError() == SFSERROR_IN_USE)
	{
		printf("error: %s is still running. Close it, and build again.\n", Files::Name(this->Output).Text());
	}
	else{
		printf("error: %s can not be replaced: %s.\n", this->Output.Text(), FileSystem::LastErrorText());
	}
	this->uErrors++;
	return false;
}

//The libraries come after the objects: the linker only takes one that something before it uses.
bool ProjectBuilder::Link(void)
{
	Job Link;
	Link.Name = Files::Name(this->Output);
	Link.Executable = SystemFile(this->bCpp ? "Apps\\G++" APPLICATION_EXTENSION : "Apps\\Gcc" APPLICATION_EXTENSION);
	Link.Directory = this->Directory;
	Link.Output = this->Output;
	Link.Arguments = this->pProject->IsLibrary() ? " -shared -fPIC" : "";
	Link.Arguments += String(" -o") + Quoted(this->Output);
	for(uint uJob = 0; uJob < this->Jobs.Count(); uJob++)
	{
		Link.Arguments += Quoted(this->Jobs[uJob]->Output);
	}
	for(uint uDirectory = 0; uDirectory < this->pProject->LibraryDirectories.Count(); uDirectory++)
	{
		Link.Arguments += Quoted(String("-L") + this->pProject->LibraryDirectories[uDirectory]);
	}
	for(uint uLibrary = 0; uLibrary < this->pProject->Libraries.Count(); uLibrary++)
	{
		Link.Arguments += Quoted(String("-l") + this->pProject->Libraries[uLibrary]);
	}
	Link.Arguments += Quoted(String("@") + SystemFile(SDK_OPTIONS));
	Link.Arguments += this->pProject->LinkerOptions.IsEmpty() ? String() : String(" ") + this->pProject->LinkerOptions;

	const String State = this->LinkState(&Link);
	if(Files::Exists(this->Output) && Files::Exists(this->LinkStatePath) && Files::ReadText(this->LinkStatePath).Is(State.Text()))
	{
		return true;
	}
	printf("Linking...\n");
	Files::Delete(this->LinkStatePath);
	if(!this->ReplaceOutput())
	{
		return false;
	}
	Files::MakeDirectory(Files::Directory(this->Output));
	String Text;
	const bool bOK = Link.Run(&Text);
	if(!Text.IsEmpty())
	{
		printf("%s\n", Text.Text());
	}
	const uint uBefore = this->uErrors;
	this->Count(Text);
	if(bOK)
	{
		Files::WriteText(this->LinkStatePath, State);
	}
	else if(this->uErrors == uBefore)
	{
		printf("error: the linker has failed\n");
		this->uErrors++;
	}
	return bOK;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Only what this project makes: other files in these directories are not touched.
void ProjectBuilder::Clean(void)
{
	for(uint uJob = 0; uJob < this->Jobs.Count(); uJob++)
	{
		ObjectState::Remove(this->Jobs[uJob]);
		Files::Delete(ObjectState::ListPath(this->Jobs[uJob]->Output));
	}
	Files::Delete(this->LinkStatePath);
}

bool ProjectBuilder::Finish(const String &Name)
{
	printf("\n%s - %u error(s), %u warning(s)\n", Name.Text(), this->uErrors, this->uWarnings);
	return this->uErrors == 0;
}

bool ProjectBuilder::Run(BUILDACTION eAction, const char *sFile)
{
	static const char * const gTitles[] = { "Build", "Rebuild All", "Clean", "Compile" };
	printf("--------------------%s: %s--------------------\n", gTitles[eAction], this->pProject->Name.Text());
	const String Name = Files::Name(this->Output);
	const bool bAll = this->AddJobs();

	if(eAction == BUILD_ONE)
	{
		const String Wanted = this->pProject->RelativePath(Files::Full(sFile));
		List<Job *> One;
		for(uint uJob = 0; uJob < this->Jobs.Count(); uJob++)
		{
			if(this->Jobs[uJob]->Name.IsSameName(Wanted.Text()))
			{
				One.Add(this->Jobs[uJob]);
			}
		}
		this->uErrors = 0; //Files that are not there do not matter for this one.
		if(!One.Count())
		{
			printf("error: %s is not a file of the project that can be compiled\n", Wanted.Text());
			this->uErrors++;
			return this->Finish(Wanted);
		}
		(void)this->Compile(One);
		return this->Finish(Files::Name(One[0]->Output));
	}

	if(eAction == BUILD_ALL || eAction == BUILD_CLEAN)
	{
		this->Clean();
	}
	if(eAction == BUILD_CLEAN)
	{
		this->uErrors = 0;
		(void)this->ReplaceOutput();
		return this->Finish(Name);
	}
	if(bAll && !this->Jobs.Count())
	{
		printf("error: the project has no files that can be compiled\n");
		this->uErrors++;
		return this->Finish(Name);
	}

	ObjectState State;
	List<Job *> Changed;
	for(uint uJob = 0; uJob < this->Jobs.Count(); uJob++)
	{
		if(!State.IsCurrent(this->Jobs[uJob]))
		{
			Changed.Add(this->Jobs[uJob]);
		}
	}
	if(this->Compile(Changed) && bAll)
	{
		(void)this->Link();
	}
	return this->Finish(Name);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
