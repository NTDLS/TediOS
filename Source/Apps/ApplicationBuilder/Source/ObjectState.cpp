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
	const List<String> Paths = ReadList(pJob);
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
