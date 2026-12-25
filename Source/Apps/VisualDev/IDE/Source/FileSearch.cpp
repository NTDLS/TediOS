////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _VISUALDEV_FILESEARCH_CPP_
#define _VISUALDEV_FILESEARCH_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    FileSearch, see FileSearch.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/String.H"
#include "../../../../Common/sprintf.H"
#include "../../../../Common/Application/API.h"
#include "../../../../Common/Forms/TextDocument.h"

#include "FileSearch.h"
#include "FileTools.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_MATCHES		5000	//Then it stops.
#define MAX_SHOWN		200		//Characters of a line.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

FileSearch::FileSearch(void)
{
	this->bRunning = false;
	this->uFlags = 0;
	this->Stop();
}

void FileSearch::Stop(void)
{
	this->Paths.Clear();
	this->Trees.Clear();
	this->uNextFile = 0;
	this->uNextTree = 0;
	this->uMatches = 0;
	this->uMatching = 0;
	this->bRunning = false;
}

void FileSearch::Start(const String &Find, uint uFlags)
{
	this->Stop();
	this->Find = Find;
	this->uFlags = uFlags;
	this->bRunning = true;
}

void FileSearch::AddFile(const String &Path)
{
	this->Paths.Add(Path);
}

void FileSearch::SearchFile(const String &Path, String *pOut)
{
	String Text;
	String Why;
	if(!FileTools::ReadText(Path, &Text, &Why))
	{
		return;
	}
	const uint uFind = this->Find.Length();
	const uint uBefore = this->uMatches;
	const char *sLine = Text.Text();
	for(uint uLine = 1; *sLine && this->uMatches < MAX_MATCHES; uLine++)
	{
		uint uLength = 0;
		while(sLine[uLength] && sLine[uLength] != '\n')
		{
			uLength++;
		}
		for(uint uAt = 0; uAt + uFind <= uLength; uAt++)
		{
			const char *sAt = sLine + uAt;
			const bool bSame = (this->uFlags & FIND_CASE) ? strncmp(sAt, this->Find.Text(), uFind) == 0 : strnicmp(sAt, this->Find.Text(), uFind) == 0;
			if(bSame && (!(this->uFlags & FIND_WORD) || ((uAt == 0 || !TextDocument::IsWordChar(sAt[-1])) && !TextDocument::IsWordChar(sAt[uFind]))))
			{
				char sPlace[32];
				snprintf(sPlace, sizeof(sPlace), ":%u: ", uLine);
				uint uShown = (uLength > MAX_SHOWN) ? MAX_SHOWN : uLength;
				uShown -= (uShown && sLine[uShown - 1] == '\r') ? 1 : 0;
				*pOut += Path + sPlace;
				*pOut += String(sLine, uShown) + "\n";
				this->uMatches++;
				break;
			}
		}
		sLine += uLength + (sLine[uLength] ? 1 : 0);
	}
	this->uMatching += (this->uMatches != uBefore) ? 1 : 0;
}

bool FileSearch::Step(uint uMilliseconds, String *pOut)
{
	const uint uStart = GetTickCount();
	while(this->bRunning && GetTickCount() - uStart < uMilliseconds)
	{
		if(this->uNextFile < this->Paths.Count() && this->uMatches < MAX_MATCHES)
		{
			this->SearchFile(this->Paths[this->uNextFile], pOut);
			this->uNextFile++;
		}
		else if(this->uNextTree < this->Trees.Count() && this->uMatches < MAX_MATCHES)
		{
			const String Directory = this->Trees[this->uNextTree++];
			List<String> Names;
			FileTools::ListDirectory(Directory, false, &Names);
			for(uint uName = 0; uName < Names.Count(); uName++)
			{
				this->Paths.Add(Directory + "\\" + Names[uName]);
			}
			Names.Clear();
			FileTools::ListDirectory(Directory, true, &Names);
			for(uint uName = 0; uName < Names.Count(); uName++)
			{
				this->Trees.Add(Directory + "\\" + Names[uName]);
			}
		}
		else{
			this->bRunning = false;
		}
	}
	return this->bRunning;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
