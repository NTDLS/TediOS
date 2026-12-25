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
#include "../../../../Common/Forms/TextFile.h"

#include "../../../ApplicationBuilder/Source/Files.h"
#include "../../Project/Project.h"
#include "CodeHighlighter.h"
#include "Document.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_FILE_SIZE	(16 * 1024 * 1024)

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The colors for a file, NULL for text. They have nothing of their own, so all editors share them.
static Highlighter *HighlighterFor(const String &Path)
{
	static CodeHighlighter *pLanguages[LANGUAGE_COUNT];
	LANGUAGE eLanguage = LANGUAGE_CPP;
	switch(Project::KindOf(Path))
	{
		case FILEKIND_CPP:
		case FILEKIND_C:
		case FILEKIND_HEADER:	break;
		case FILEKIND_NASM:		eLanguage = LANGUAGE_NASM; break;
		case FILEKIND_GAS:		eLanguage = LANGUAGE_GAS; break;
		default:
		{
			const String Extension = Files::Extension(Path);
			if(Extension.IsSameName(".json") || Extension.IsSameName(PROJECT_EXTENSION))
			{
				eLanguage = LANGUAGE_JSON;
			}
			else if(IndexOf(Files::Name(Path).Text(), '.') >= 0)
			{
				return NULL; //Without an extension it is a header of C++, like "vector".
			}
		}
	}
	if(!pLanguages[eLanguage])
	{
		pLanguages[eLanguage] = new CodeHighlighter(eLanguage);
	}
	return pLanguages[eLanguage];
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
	const TEXTPOS Cursor = this->Editor.CursorPosition();
	const bool bAgain = this->sPath.IsSameName(sPath);
	char sWhy[TEXTFILE_WHY_SIZE];
	if(!TextFile::Load(&this->Editor, sPath, MAX_FILE_SIZE, sWhy))
	{
		*pWhy = sWhy;
		return false;
	}
	this->sPath = sPath;
	this->sName = Files::Name(this->sPath);
	this->Remember();
	this->Editor.SetHighlighter(HighlighterFor(this->sPath));
	if(bAgain)
	{
		this->Editor.Select(Cursor, Cursor);
	}
	return true;
}

bool Document::Save(const char *sPath, String *pWhy)
{
	char sWhy[TEXTFILE_WHY_SIZE];
	if(!TextFile::Save(&this->Editor, sPath, sWhy))
	{
		*pWhy = sWhy;
		return false;
	}
	this->sPath = sPath;
	this->sName = Files::Name(this->sPath);
	this->Remember();
	this->Editor.SetHighlighter(HighlighterFor(this->sPath));
	return true;
}

void Document::SetUntitled(const char *sName)
{
	this->sName = sName;
	this->Editor.SetHighlighter(HighlighterFor("Untitled.cpp"));
}

bool Document::IsUnused(void)
{
	return this->sPath.IsEmpty() && !this->IsModified() && this->Editor.Document()->LineCount() == 1 && this->Editor.Document()->LineLength(0) == 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
