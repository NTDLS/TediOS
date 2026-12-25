////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _LIBRARY_CPP_
#define _LIBRARY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See Library.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"

#include "Files.h"
#include "Library.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

BuildTarget::BuildTarget(const String &Line)
	: OutputDirectory("Apps")
{
	const int iQuote = LastIndexOf(Line.Text(), '"');
	if(iQuote >= 2 && Line.Text()[0] == '"')
	{
		this->Directory = Files::Full(String(Line.Text() + 1, iQuote - 1).Text());
		String Word;
		for(const char *sChar = Line.Text() + iQuote + 1; ; sChar++)
		{
			if(*sChar && *sChar != ' ')
			{
				Word += *sChar;
				continue;
			}
			if(!Word.IsEmpty())
			{
				if(this->Name.IsEmpty())
				{
					for(const char *sName = Word.Text(); *sName; sName++)
					{
						this->Name += ToUpper(*sName);
					}
				}
				else{
					this->Libraries.Add(Word);
				}
				Word = String();
			}
			if(!*sChar)
			{
				break;
			}
		}
	}
	if(this->Name.IsEmpty())
	{
		FailBuild("This is not an application: %s", Line.Text());
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
