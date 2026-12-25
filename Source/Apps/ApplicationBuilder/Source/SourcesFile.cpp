////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SOURCESFILE_CPP_
#define _SOURCESFILE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See SourcesFile.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"

#include "Files.h"
#include "SourcesFile.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static String Trimmed(const String &Text)
{
	uint uStart = 0;
	uint uEnd = Text.Length();
	while(uStart < uEnd && IsWhiteSpace(Text.Text()[uStart]))
	{
		uStart++;
	}
	while(uEnd > uStart && IsWhiteSpace(Text.Text()[uEnd - 1]))
	{
		uEnd--;
	}
	return String(Text.Text() + uStart, uEnd - uStart);
}

//The first word, and everything after it. False if there is only one.
static bool SplitWord(const String &Text, String *pFirst, String *pRest)
{
	const int iSpace = IndexOf(Text.Text(), ' ');
	if(iSpace < 0)
	{
		*pFirst = Text;
		*pRest = String();
		return false;
	}
	*pFirst = Text.Start(iSpace);
	*pRest = Trimmed(Text.From(iSpace + 1));
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

SourcesFile::SourcesFile(const String &Base, const String &Name, const char *sFileName)
	: ExcludedFiles(true), bArchive(false), bSeparate(false), Base(Base), Name(Name), Path(Base + "\\" + Name + "\\" + sFileName)
{
	if(!Files::Exists(this->Path))
	{
		return;
	}
	const List<String> Lines = Files::ReadLines(this->Path);
	for(uint uLine = 0; uLine < Lines.Count(); uLine++)
	{
		const String Line = Trimmed(Lines[uLine]);
		if(Line.IsEmpty() || Line.Text()[0] == '#')
		{
			continue;
		}
		if(Line.Is("separate"))
		{
			this->bSeparate = true;
			continue;
		}
		if(Line.Is("archive"))
		{
			this->bArchive = true;
			continue;
		}
		String Keyword, Value;
		if(!SplitWord(Line, &Keyword, &Value))
		{
			FailBuild("This line of %s has only one word: %s", this->Path.Text(), Line.Text());
		}
		this->Add(Keyword, Value);
	}
}

void SourcesFile::Add(const String &Keyword, const String &Value)
{
	if(Keyword.Is("sources"))
	{
		this->SourceDirectories.Add(this->GetSourceDirectory(Value));
	}
	else if(Keyword.Is("source"))
	{
		this->AddSourceFile(Value);
	}
	else if(Keyword.Is("exclude"))
	{
		this->ExcludedFiles.Add(this->GetFile(Value).Text());
	}
	else if(Keyword.Is("include"))
	{
		this->CompilerOptions += this->IncludeOption(this->GetDirectory(Value));
	}
	else if(Keyword.Is("define"))
	{
		this->CompilerOptions += " \"-D";
		for(const char *sChar = Value.Text(); *sChar; sChar++)
		{
			this->CompilerOptions += (*sChar == '"') ? "\\" : "";
			this->CompilerOptions += *sChar;
		}
		this->CompilerOptions += '"';
	}
	else if(Keyword.Is("option"))
	{
		this->LastOptions.All += String(" ") + Value;
	}
	else if(Keyword.Is("cpp-option"))
	{
		this->LastOptions.Cpp += String(" ") + Value;
	}
	else if(Keyword.Is("output"))
	{
		this->OutputDirectory = Value;
	}
	else if(Keyword.Is("archive"))
	{
		this->bArchive = true;
		this->ArchivePath = Value;
	}
	else if(Keyword.Is("copy") || Keyword.Is("copy-headers"))
	{
		this->AddCopy(Value, Keyword.Is("copy-headers"));
	}
	else if(Keyword.Is("user-include"))
	{
		const String Directory = this->GetDirectory(Value);
		this->UserIncludeDirectories.Add(Directory);
		this->CompilerOptions += this->IncludeOption(Directory);
		this->UserOptions.All += this->IncludeOption(Directory);
	}
	else if(Keyword.Is("user-option"))
	{
		this->UserOptions.All += String(" ") + Value;
	}
	else if(Keyword.Is("user-cpp-option"))
	{
		this->UserOptions.Cpp += String(" ") + Value;
	}
	else if(Keyword.Is("user-sources"))
	{
		this->UserSourceDirectories.Add(this->GetSourceDirectory(Value));
	}
	else if(Keyword.Is("uses"))
	{
		this->UsedLibraries.Add(Value);
	}
	else{
		FailBuild("%s has a line that starts with %s, which means nothing.", this->Path.Text(), Keyword.Text());
	}
}

//The last line for a file counts.
void SourcesFile::AddSourceFile(const String &Value)
{
	SOURCEPATH Source;
	String Name;
	if(SplitWord(Value, &Name, &Source.Options))
	{
		Source.Options = String(" ") + Source.Options;
	}
	Source.Path = this->GetFile(Name);
	this->ExcludedFiles.Add(Source.Path.Text());
	for(uint uFile = 0; uFile < this->SourceFiles.Count(); uFile++)
	{
		if(this->SourceFiles[uFile].Path.IsSameName(Source.Path.Text()))
		{
			this->SourceFiles[uFile].Options = Source.Options;
			return;
		}
	}
	this->SourceFiles.Add(Source);
}

void SourcesFile::AddCopy(const String &Value, bool bHeadersOnly)
{
	COPIEDDIRECTORY Copy;
	String Name;
	if(!SplitWord(Value, &Name, &Copy.Target))
	{
		FailBuild("%s does not say where to copy %s", this->Path.Text(), Value.Text());
	}
	Copy.Source = Files::Combine(this->Base, this->RelativePath(Name));
	if(!Files::Exists(Copy.Source))
	{
		Copy.Source = Files::Combine(this->Base, this->GetDirectory(Name));
	}
	Copy.bHeadersOnly = bHeadersOnly;
	this->CopiedDirectories.Add(Copy);
}

//With the full path: applications are compiled in another directory.
String SourcesFile::IncludeOption(const String &Directory)
{
	return String(" -I\"") + Files::Combine(this->Base, Directory) + "\"";
}

SOURCEPATH SourcesFile::GetSourceDirectory(const String &Value)
{
	SOURCEPATH Source;
	String Name;
	if(SplitWord(Value, &Name, &Source.Options))
	{
		Source.Options = String(" ") + Source.Options;
	}
	Source.Path = this->GetDirectory(Name);
	return Source;
}

String SourcesFile::GetDirectory(const String &Name)
{
	const String Directory = this->RelativePath(Name);
	if(!Files::DirectoryExists(Files::Combine(this->Base, Directory)))
	{
		FailBuild("%s has a directory that does not exist: %s", this->Path.Text(), Name.Text());
	}
	return Directory;
}

String SourcesFile::GetFile(const String &Name)
{
	const String File = this->RelativePath(Name);
	if(!Files::Exists(Files::Combine(this->Base, File)))
	{
		FailBuild("%s has a file that does not exist: %s", this->Path.Text(), Name.Text());
	}
	return File;
}

//From the base directory. An application can also use files of a library, with ..\ at the start.
String SourcesFile::RelativePath(const String &Name)
{
	return Files::Relative(this->Base, Files::Combine(this->Base + "\\" + this->Name, Name));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
