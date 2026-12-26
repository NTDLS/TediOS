////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _OBJECTSTATE_CPP_
#define _OBJECTSTATE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See ObjectState.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"

#include "Files.h"
#include "ObjectState.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

String ObjectState::ListPath(const String &Object)
{
	return Object + ".d";
}

static String StatePath(const Job *pJob)
{
	return pJob->Output + ".state";
}

//Empty if there is no such file.
String ObjectState::Stamp(const String &Path, ui64 *pTime)
{
	SYSFILEINFO Info;
	if(!Files::GetInfo(Path, &Info))
	{
		return String();
	}
	const ui64 uTime = Files::TimeNumber(&Info.Modified);
	if(pTime)
	{
		*pTime = uTime;
	}
	char sStamp[64];
	snprintf(sStamp, sizeof(sStamp), "%llu %llu", uTime, Info.uSize);
	return String(sStamp);
}

bool ObjectState::IsCurrent(const Job *pJob)
{
	const String State = StatePath(pJob);
	if(!Files::Exists(pJob->Output) || !Files::Exists(State))
	{
		return false;
	}
	const List<String> Lines = Files::ReadLines(State);
	if(Lines.Count() < 3 || !Lines[0].Is(pJob->CommandLine().Text()))
	{
		return false;
	}
	const List<String> Searched = IncludeDirectories(pJob);
	String AllSearched;
	for(uint uDirectory = 0; uDirectory < Searched.Count(); uDirectory++)
	{
		AllSearched += Searched[uDirectory] + "|";
	}
	this->Directories.Add(AllSearched.Text(), this->Directories.Count());
	char sSet[16];
	snprintf(sSet, sizeof(sSet), "%u ", *this->Directories.Find(AllSearched.Text()));
	StringSet Known(true); //The paths in Lines, filled when it is needed.
	for(uint uLine = 1; uLine + 1 < Lines.Count(); uLine += 2)
	{
		if(this->Paths.Add(Lines[uLine].Text(), this->Stamps.Count()))
		{
			this->Stamps.Add(Stamp(Lines[uLine]));
		}
		if(!this->Stamps[*this->Paths.Find(Lines[uLine].Text())].Is(Lines[uLine + 1].Text()))
		{
			return false;
		}
		const String Header = String(sSet) + Lines[uLine];
		if(this->Headers.Add(Header.Text(), this->Earlier.Count()))
		{
			this->Earlier.Add(FindEarlier(Searched, Lines[uLine]));
		}
		const List<String> &Found = this->Earlier[*this->Headers.Find(Header.Text())];
		for(uint uPath = 1; Found.Count() && !Known.Count() && uPath + 1 < Lines.Count(); uPath += 2)
		{
			Known.Add(Lines[uPath].Text());
		}
		for(uint uFound = 0; uFound < Found.Count(); uFound++)
		{
			if(!Known.Has(Found[uFound].Text()))
			{
				return false;
			}
		}
	}
	return true;
}

void ObjectState::Remove(const Job *pJob)
{
	Files::Delete(StatePath(pJob));
	Files::Delete(pJob->Output);
}

void ObjectState::Save(const Job *pJob, bool bSavedBefore)
{
	String Text = pJob->CommandLine() + "\r\n";
	const List<String> Searched = IncludeDirectories(pJob);
	const List<String> Used = ReadList(pJob);
	List<String> Paths;
	StringSet Known(true);
	for(uint uUsed = 0; uUsed < Used.Count(); uUsed++)
	{
		if(Known.Add(Used[uUsed].Text()))
		{
			Paths.Add(Used[uUsed]);
		}
	}
	for(uint uUsed = 0; uUsed < Used.Count(); uUsed++)
	{
		const List<String> Found = FindEarlier(Searched, Used[uUsed]);
		for(uint uFound = 0; uFound < Found.Count(); uFound++)
		{
			if(Known.Add(Found[uFound].Text()))
			{
				Paths.Add(Found[uFound]);
			}
		}
	}
	for(uint uPath = 0; uPath < Paths.Count(); uPath++)
	{
		ui64 uTime;
		const String FileStamp = Stamp(Paths[uPath], &uTime);
		if(FileStamp.IsEmpty() || uTime > pJob->uStartTime || (uTime == pJob->uStartTime && !bSavedBefore))
		{
			return; //Changed while it was compiled. Without a .state, it is compiled again next time.
		}
		Text += Paths[uPath] + "\r\n" + FileStamp + "\r\n";
	}
	Files::WriteText(StatePath(pJob), Text);
}

//The directories of the options -I, in the order in which the compiler searches them.
List<String> ObjectState::IncludeDirectories(const Job *pJob)
{
	List<String> Directories;
	const char *sNext = pJob->Arguments.Text();
	while(*sNext)
	{
		while(IsWhiteSpace(*sNext))
		{
			sNext++;
		}
		String Word;
		for(bool bQuoted = false; *sNext && (bQuoted || !IsWhiteSpace(*sNext)); sNext++)
		{
			if(*sNext == '"')
			{
				bQuoted = !bQuoted;
				continue;
			}
			if(sNext[0] == '\\' && sNext[1] == '"')
			{
				sNext++;
			}
			Word += *sNext;
		}
		if(Word.Length() > 2 && Word.Text()[0] == '-' && Word.Text()[1] == 'I')
		{
			Directories.Add(Files::Combine(pJob->Directory, Word.From(2)));
		}
	}
	return Directories;
}

//The files that are there with the name of a header, but in a directory that is searched before its own.
List<String> ObjectState::FindEarlier(const List<String> &Directories, const String &Header)
{
	List<String> Found;
	for(uint uDirectory = 1; uDirectory < Directories.Count(); uDirectory++)
	{
		const String Start = Directories[uDirectory] + "\\";
		if(!Header.Start((Header.Length() < Start.Length()) ? Header.Length() : Start.Length()).IsSameName(Start.Text()))
		{
			continue;
		}
		for(uint uEarlier = 0; uEarlier < uDirectory; uEarlier++)
		{
			const String Path = Directories[uEarlier] + "\\" + Header.From(Start.Length());
			if(Files::Exists(Path))
			{
				Found.Add(Path);
			}
		}
	}
	return Found;
}

//The compiler writes it for a makefile: "object: source header header", on several lines that end with \. A space in a name has a \ before
//	it, and a $ is $$. nasm has a space before the ":".
List<String> ObjectState::ReadList(const Job *pJob)
{
	List<String> Paths;
	const String Text = Files::ReadText(ListPath(pJob->Output));
	const char *sNext = Text.Text();
	bool bObject = true;
	for(;;)
	{
		while((*sNext && IsWhiteSpace(*sNext)) || (*sNext == '\\' && (sNext[1] == '\n' || sNext[1] == '\r')))
		{
			sNext++;
		}
		if(!*sNext)
		{
			return Paths;
		}
		String Name;
		while(*sNext && !IsWhiteSpace(*sNext))
		{
			if((sNext[0] == '\\' && sNext[1] == ' ') || (sNext[0] == '$' && sNext[1] == '$'))
			{
				sNext++;
			}
			Name += *sNext++;
		}
		if(!bObject)
		{
			Paths.Add(Files::Combine(pJob->Directory, Name));
		}
		bObject = bObject && Name.Text()[Name.Length() - 1] != ':';
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
