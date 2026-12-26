////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _VISUALDEV_DOCUMENT_CPP_
#define _VISUALDEV_DOCUMENT_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Document, see Document.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/String.H"
#include "../../../../Common/Application/API.h"

#include "../../../ApplicationBuilder/Source/Files.h"
#include "../../Project/Project.h"
#include "Document.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_FILE_SIZE	(16 * 1024 * 1024)

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//For SetLanguage(), NULL for plain text.
static const char *LanguageOf(const String &Path)
{
	switch(Project::KindOf(Path))
	{
		case FILEKIND_CPP:
		case FILEKIND_C:
		case FILEKIND_HEADER:	return "cpp";
		case FILEKIND_NASM:		return "asm";
		case FILEKIND_GAS:		return "gas";
		default:				break;
	}
	if(Files::Extension(Path).IsSameName(PROJECT_EXTENSION))
	{
		return "json";
	}
	const char *sLanguage = ScintillaEditor::LanguageOfFile(Path.Text());
	return (!sLanguage && IndexOf(Files::Name(Path).Text(), '.') < 0) ? "cpp" : sLanguage; //Without an extension it is a header of C++, like "vector".
}

Document::Document(void)
{
	this->uTime = 0;
	this->uSize = 0;
}

void Document::Remember(void)
{
	SYSFILEINFO Info;
	if(!this->sPath.IsEmpty() && FileSystem::GetFileInfo(this->sPath.Text(), &Info))
	{
		this->uTime = Files::TimeNumber(&Info.Modified);
		this->uSize = Info.uSize;
	}
}

bool Document::ChangedOnDisk(void)
{
	SYSFILEINFO Info;
	return !this->sPath.IsEmpty() && FileSystem::GetFileInfo(this->sPath.Text(), &Info)
		&& (Files::TimeNumber(&Info.Modified) != this->uTime || Info.uSize != this->uSize);
}

bool Document::Load(const char *sPath, String *pWhy)
{
	const int iLine = this->Editor.CursorLine();
	const int iColumn = this->Editor.CursorColumn();
	const bool bAgain = this->sPath.IsSameName(sPath);
	char sWhy[TEXTFILE_WHY_SIZE];
	if(!this->Editor.LoadFile(sPath, MAX_FILE_SIZE, sWhy))
	{
		*pWhy = sWhy;
		return false;
	}
	this->SetPath(sPath);
	this->Remember();
	if(bAgain)
	{
		const long iCursor = this->Editor.Send(SCI_FINDCOLUMN, iLine, iColumn);
		this->Editor.Select(iCursor, iCursor);
	}
	return true;
}

bool Document::Save(const char *sPath, String *pWhy)
{
	char sWhy[TEXTFILE_WHY_SIZE];
	if(!this->Editor.SaveFile(sPath, sWhy))
	{
		*pWhy = sWhy;
		return false;
	}
	this->SetPath(sPath);
	this->Remember();
	return true;
}

void Document::SetPath(const String &Path)
{
	this->sPath = Path;
	this->sName = Files::Name(this->sPath);
	(void)this->Editor.SetLanguage(LanguageOf(this->sPath));
}

void Document::SetUntitled(const char *sName)
{
	this->sName = sName;
	(void)this->Editor.SetLanguage("cpp");
}

bool Document::IsUnused(void)
{
	return this->sPath.IsEmpty() && !this->IsModified() && this->Editor.Length() == 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
