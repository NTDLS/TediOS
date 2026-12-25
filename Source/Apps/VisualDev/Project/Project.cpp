////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _VISUALDEV_PROJECT_CPP_
#define _VISUALDEV_PROJECT_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Project, see Project.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Application/API.h"
#include "../../../Common/Text/Text.h"

#include "../../ApplicationBuilder/Source/Files.h"
#include "Project.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static const char * const gOptimize[OPTIMIZE_COUNT] = { "none", "speed", "size" };

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Project::Project(void)
{
	this->Clear();
}

void Project::Clear(void)
{
	this->Path = this->Name = this->Output = this->CompilerOptions = this->LinkerOptions = this->Arguments = String();
	this->Intermediate = "Obj";
	this->Standard = "gnu++17";
	this->eOptimize = OPTIMIZE_SPEED;
	this->bWarnings = true;
	this->bDebug = true;
	this->Headers.Clear();
	this->Defines.Clear();
	this->Libraries.Clear();
	this->LibraryDirectories.Clear();
	this->Folders.Clear();
}

String Project::Directory(void) const
{
	return Files::Directory(this->Path);
}

String Project::FullPath(const String &Relative) const
{
	const char *sPath = Relative.Text();
	const String Joined = (sPath[0] && sPath[1] == ':') ? Relative : (sPath[0] == '\\') ? this->Path.Start(2) + Relative
		: this->Directory() + "\\" + Relative;
	char sFull[APPLICATION_MAX_PATH];
	return ::FullPath(Joined.Text(), sFull) ? String(sFull) : String();
}

String Project::RelativePath(const String &Full) const
{
	return Files::Relative(this->Directory(), Full);
}

bool Project::IsLibrary(void) const
{
	return Files::Extension(this->Output).IsSameName(PROJECT_LIBRARY);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

FILEKIND Project::KindOf(const String &Path)
{
	static const struct {
		const char *sExtension;
		FILEKIND eKind;
	} gKinds[] = {
		{ ".cpp", FILEKIND_CPP }, { ".cc", FILEKIND_CPP }, { ".cxx", FILEKIND_CPP }, { ".c", FILEKIND_C }, { ".s", FILEKIND_GAS },
		{ ".asm", FILEKIND_NASM }, { ".h", FILEKIND_HEADER }, { ".hpp", FILEKIND_HEADER }, { ".hh", FILEKIND_HEADER }, { ".inl", FILEKIND_HEADER }
	};
	const String Extension = Files::Extension(Path);
	for(uint uKind = 0; uKind < sizeof(gKinds) / sizeof(gKinds[0]); uKind++)
	{
		if(Extension.IsSameName(gKinds[uKind].sExtension))
		{
			return gKinds[uKind].eKind;
		}
	}
	return FILEKIND_OTHER;
}

bool Project::FindFile(const String &Relative, uint *pFolder, uint *pFile) const
{
	for(uint uFolder = 0; uFolder < this->Folders.Count(); uFolder++)
	{
		const List<String> &Names = this->Folders[uFolder].Files;
		for(uint uFile = 0; uFile < Names.Count(); uFile++)
		{
			if(Names[uFile].IsSameName(Relative.Text()))
			{
				if(pFolder)
				{
					*pFolder = uFolder;
				}
				if(pFile)
				{
					*pFile = uFile;
				}
				return true;
			}
		}
	}
	return false;
}

ProjectFolder *Project::FindFolder(const char *sName, bool bCreate)
{
	for(uint uFolder = 0; uFolder < this->Folders.Count(); uFolder++)
	{
		if(this->Folders[uFolder].Name.IsSameName(sName))
		{
			return &this->Folders[uFolder];
		}
	}
	if(!bCreate)
	{
		return NULL;
	}
	ProjectFolder New;
	New.Name = sName;
	this->Folders.Add(New);
	return &this->Folders[this->Folders.Count() - 1];
}

void Project::AddFile(const String &Relative, const char *sFolder)
{
	if(this->FindFile(Relative))
	{
		return;
	}
	const FILEKIND eKind = KindOf(Relative);
	const char *sKind = (eKind == FILEKIND_HEADER) ? FOLDER_HEADERS : (eKind == FILEKIND_OTHER) ? FOLDER_OTHERS : FOLDER_SOURCES;
	this->FindFolder(sFolder ? sFolder : sKind, true)->Files.Add(Relative);
}

//A list has no function to take something out: the rest goes into a new one.
template <class T> static void RemoveAt(List<T> *pList, uint uIndex)
{
	List<T> Rest;
	for(uint uItem = 0; uItem < pList->Count(); uItem++)
	{
		if(uItem != uIndex)
		{
			Rest.Add((*pList)[uItem]);
		}
	}
	*pList = Rest;
}

void Project::RemoveFile(uint uFolder, uint uFile)
{
	RemoveAt(&this->Folders[uFolder].Files, uFile);
}

void Project::RemoveFolder(uint uFolder)
{
	RemoveAt(&this->Folders, uFolder);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Reading.

//"/" in the file is "\" here.
static String ToPath(const char *sText)
{
	String Path;
	for(; sText && *sText; sText++)
	{
		Path += (*sText == '/') ? '\\' : *sText;
	}
	return Path;
}

static void ReadList(const DataDocument &Document, const char *sPath, bool bPaths, List<String> *pOut)
{
	const DataNode *pList = Document.Find(sPath);
	for(const DataNode *pItem = pList ? pList->First() : NULL; pItem; pItem = pItem->Next())
	{
		if(pItem->Text() && pItem->Text()[0])
		{
			pOut->Add(bPaths ? ToPath(pItem->Text()) : String(pItem->Text()));
		}
	}
}

bool Project::Load(const char *sPath, String *pWhy)
{
	this->Clear();
	char sFull[APPLICATION_MAX_PATH];
	DataDocument Document;
	if(!::FullPath(sPath, sFull))
	{
		*pWhy = String("The path of the project is too long: ") + sPath;
		return false;
	}
	if(!Document.Load(sFull, DATA_FORMAT_JSON))
	{
		char sReason[APPLICATION_MAX_PATH + 160];
		if(Document.ErrorLine())
		{
			snprintf(sReason, sizeof(sReason), "%s, line %d: %s.", sFull, Document.ErrorLine(), Document.ErrorText());
		}
		else{
			snprintf(sReason, sizeof(sReason), "%s could not be opened: %s.", sFull, Document.ErrorText());
		}
		*pWhy = sReason;
		return false;
	}

	this->Path = sFull;
	this->Name = Document.GetText("name", Files::WithoutExtension(Files::Name(this->Path)).Text());
	this->Output = ToPath(Document.GetText("output", (this->Name + ".bxe").Text()));
	this->Intermediate = ToPath(Document.GetText("intermediate", "Obj"));
	ReadList(Document, "headers", true, &this->Headers);
	this->Arguments = Document.GetText("arguments", "");
	const char *sOptimize = Document.GetText("compiler.optimize", gOptimize[OPTIMIZE_SPEED]);
	for(int iOptimize = 0; iOptimize < OPTIMIZE_COUNT; iOptimize++)
	{
		this->eOptimize = (strcmp(sOptimize, gOptimize[iOptimize]) == 0) ? (OPTIMIZE)iOptimize : this->eOptimize;
	}
	this->bWarnings = Document.GetBool("compiler.warnings", true);
	this->bDebug = Document.GetBool("compiler.debug", true);
	this->Standard = Document.GetText("compiler.standard", "gnu++17");
	ReadList(Document, "compiler.defines", false, &this->Defines);
	this->CompilerOptions = Document.GetText("compiler.options", "");
	ReadList(Document, "linker.libraries", false, &this->Libraries);
	ReadList(Document, "linker.directories", true, &this->LibraryDirectories);
	this->LinkerOptions = Document.GetText("linker.options", "");

	const DataNode *pFolders = Document.Find("layout");
	for(const DataNode *pFolder = pFolders ? pFolders->First() : NULL; pFolder; pFolder = pFolder->Next())
	{
		const DataNode *pName = pFolder->Child("folder");
		const DataNode *pFiles = pFolder->Child("files");
		ProjectFolder New;
		New.Name = (pName && pName->Text() && pName->Text()[0]) ? pName->Text() : FOLDER_OTHERS;
		for(const DataNode *pFile = pFiles ? pFiles->First() : NULL; pFile; pFile = pFile->Next())
		{
			if(pFile->Text() && pFile->Text()[0])
			{
				New.Files.Add(ToPath(pFile->Text()));
			}
		}
		this->Folders.Add(New);
	}
	if(this->Name.IsEmpty() || this->Output.IsEmpty() || this->Intermediate.IsEmpty())
	{
		*pWhy = this->Path + " needs a name, an output and an intermediate directory.";
		this->Clear();
		return false;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Writing.

static String Quote(const String &Text, bool bPath = false)
{
	String Out("\"");
	for(const char *sText = Text.Text(); *sText; sText++)
	{
		const char cChar = (bPath && *sText == '\\') ? '/' : *sText;
		if(cChar == '"' || cChar == '\\')
		{
			Out += '\\';
			Out += cChar;
		}
		else if((byte)cChar < ' ')
		{
			char sCode[8];
			snprintf(sCode, sizeof(sCode), "\\u%04x", (byte)cChar);
			Out += sCode;
		}
		else{
			Out += cChar;
		}
	}
	Out += '"';
	return Out;
}

static String QuoteList(const List<String> &Texts, bool bPaths)
{
	String Out("[");
	for(uint uText = 0; uText < Texts.Count(); uText++)
	{
		Out += uText ? ", " : "";
		Out += Quote(Texts[uText], bPaths);
	}
	Out += "]";
	return Out;
}

bool Project::Save(String *pWhy) const
{
	String Text("{\r\n");
	Text += String("  \"name\": ") + Quote(this->Name) + ",\r\n";
	Text += String("  \"output\": ") + Quote(this->Output, true) + ",\r\n";
	Text += String("  \"intermediate\": ") + Quote(this->Intermediate, true) + ",\r\n";
	Text += String("  \"headers\": ") + QuoteList(this->Headers, true) + ",\r\n";
	Text += String("  \"arguments\": ") + Quote(this->Arguments) + ",\r\n";
	Text += "  \"compiler\": {\r\n";
	Text += String("    \"standard\": ") + Quote(this->Standard) + ",\r\n";
	Text += String("    \"optimize\": \"") + gOptimize[this->eOptimize] + "\",\r\n";
	Text += String("    \"warnings\": ") + (this->bWarnings ? "true" : "false") + ",\r\n";
	Text += String("    \"debug\": ") + (this->bDebug ? "true" : "false") + ",\r\n";
	Text += String("    \"defines\": ") + QuoteList(this->Defines, false) + ",\r\n";
	Text += String("    \"options\": ") + Quote(this->CompilerOptions) + "\r\n  },\r\n";
	Text += "  \"linker\": {\r\n";
	Text += String("    \"libraries\": ") + QuoteList(this->Libraries, false) + ",\r\n";
	Text += String("    \"directories\": ") + QuoteList(this->LibraryDirectories, true) + ",\r\n";
	Text += String("    \"options\": ") + Quote(this->LinkerOptions) + "\r\n  },\r\n";
	Text += "  \"layout\": [";
	for(uint uFolder = 0; uFolder < this->Folders.Count(); uFolder++)
	{
		const ProjectFolder &Folder = this->Folders[uFolder];
		Text += uFolder ? ",\r\n" : "\r\n";
		Text += String("    {\r\n      \"folder\": ") + Quote(Folder.Name) + ",\r\n      \"files\": [";
		for(uint uFile = 0; uFile < Folder.Files.Count(); uFile++)
		{
			Text += uFile ? ",\r\n        " : "\r\n        ";
			Text += Quote(Folder.Files[uFile], true);
		}
		Text += Folder.Files.Count() ? "\r\n      ]\r\n    }" : "]\r\n    }";
	}
	Text += this->Folders.Count() ? "\r\n  ]\r\n}\r\n" : "]\r\n}\r\n";

	//The old file stays until the new one is complete.
	char sTemporary[APPLICATION_MAX_PATH];
	File Output;
	bool bOK = FileSystem::MakeTemporary(this->Path.Text(), sTemporary) && Output.Open(sTemporary, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE);
	if(bOK)
	{
		bOK = Output.Write(Text.Text(), Text.Length()) == Text.Length();
		Output.Close();
		bOK = bOK && FileSystem::Replace(sTemporary, this->Path.Text());
	}
	if(!bOK)
	{
		*pWhy = this->Path + " could not be saved: " + FileSystem::LastErrorText() + ".";
		SYSFILEINFO Info;
		if(FileSystem::GetFileInfo(this->Path.Text(), &Info))
		{
			(void)FileSystem::DeleteFile(sTemporary); //Not when the old file is gone: it is the only one then.
		}
	}
	return bOK;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
