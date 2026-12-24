////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_GITCONFIG_CPP_
#define _GIT_GITCONFIG_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The class of GitConfig.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "GitConfig.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

GitConfig::GitConfig(void)
{
	this->sRepository[0] = '\0';
	AppSettings::GetPath("Git", "config", this->sForAll);
}

GitConfig::~GitConfig(void)
{
	this->Clear();
}

void GitConfig::Clear(void)
{
	for(uint uValue = 0; uValue < this->Values.Count(); uValue++)
	{
		free(this->Values[uValue].sName);
		free(this->Values[uValue].sValue);
	}
	this->Values.Cut(0);
}

bool GitConfig::Load(const char *sRepositoryFile)
{
	snprintf(this->sRepository, sizeof(this->sRepository), "%s", sRepositoryFile);
	return this->Reload();
}

//Reads both files again.
bool GitConfig::Reload(void)
{
	this->Clear();
	this->ReadFrom(this->sForAll);
	if(this->sRepository[0])
	{
		this->ReadFrom(this->sRepository);
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The next line of a file, with the value of a setting in pValue. pLine->sSection stays from one line to the next. False at the end.
bool GitConfig::NextLine(const ByteBuffer *pText, size_t *pPosition, LINE *pLine, ByteBuffer *pValue)
{
	const char *sText = pText->Text();
	size_t uAt = *pPosition;
	const size_t uSize = pText->Size();
	if(uAt >= uSize)
	{
		return false;
	}
	pLine->uStart = uAt;
	pLine->bSection = false;
	pLine->sKey[0] = '\0';
	pValue->Clear();
	while(uAt < uSize && (sText[uAt] == ' ' || sText[uAt] == '\t'))
	{
		uAt++;
	}

	if(sText[uAt] == '[')
	{
		//[section] or [section "name"], which becomes "section.name".
		uint uOut = 0;
		bool bQuoted = false;
		for(uAt++; uAt < uSize && sText[uAt] != '\n' && (bQuoted || sText[uAt] != ']'); uAt++)
		{
			char c = sText[uAt];
			if(c == '"')
			{
				bQuoted = !bQuoted;
				if(bQuoted && uOut < sizeof(pLine->sSection) - 1)
				{
					pLine->sSection[uOut++] = '.';
				}
				continue;
			}
			if(bQuoted && c == '\\' && uAt + 1 < uSize)
			{
				c = sText[++uAt];
			}
			if((bQuoted || (c != ' ' && c != '\t')) && uOut < sizeof(pLine->sSection) - 1)
			{
				pLine->sSection[uOut++] = bQuoted ? c : ToLower(c);
			}
		}
		pLine->sSection[uOut] = '\0';
		pLine->bSection = true;
	}
	else if(IsLower(ToLower(sText[uAt])))
	{
		uint uOut = 0;
		while(uAt < uSize && IndexOf("=#;\r\n\t ", sText[uAt]) < 0)
		{
			if(uOut < sizeof(pLine->sKey) - 1)
			{
				pLine->sKey[uOut++] = ToLower(sText[uAt]);
			}
			uAt++;
		}
		pLine->sKey[uOut] = '\0';
		while(uAt < uSize && (sText[uAt] == ' ' || sText[uAt] == '\t'))
		{
			uAt++;
		}
		if(sText[uAt] != '=')
		{
			pValue->AddText("true");	//A name without a value means that.
		}
		else{
			bool bQuoted = false;
			size_t uKeep = 0;			//Spaces at the end do not count, unless they are in quotes.
			for(uAt++; uAt < uSize && sText[uAt] != '\n'; uAt++)
			{
				char c = sText[uAt];
				if(c == '"')
				{
					bQuoted = !bQuoted;
					uKeep = pValue->Size();
					continue;
				}
				if(!bQuoted && (c == '#' || c == ';'))
				{
					break;
				}
				if(c == '\r' || (!bQuoted && !pValue->Size() && (c == ' ' || c == '\t')))
				{
					continue;
				}
				if(c == '\\' && uAt + 1 < uSize)
				{
					c = sText[++uAt];
					if(c == '\r' && uAt + 1 < uSize)
					{
						c = sText[++uAt];
					}
					if(c == '\n')
					{
						continue;	//The value goes on in the next line.
					}
					c = (c == 'n') ? '\n' : (c == 't') ? '\t' : c;
					pValue->AddByte((byte)c);
					uKeep = pValue->Size();
					continue;
				}
				pValue->AddByte((byte)c);
				if(bQuoted || (c != ' ' && c != '\t'))
				{
					uKeep = pValue->Size();
				}
			}
			pValue->SetSize(uKeep);
		}
	}

	while(uAt < uSize && sText[uAt] != '\n')
	{
		uAt++;
	}
	pLine->uEnd = (uAt < uSize) ? uAt + 1 : uSize;
	*pPosition = pLine->uEnd;
	return true;
}

void GitConfig::ReadFrom(const char *sPath)
{
	ByteBuffer Text;
	ByteBuffer Value;
	LINE Line;
	size_t uPosition = 0;
	Line.sSection[0] = '\0';
	if(!ReadFile(sPath, &Text))
	{
		return;
	}
	while(NextLine(&Text, &uPosition, &Line, &Value))
	{
		if(Line.sKey[0])
		{
			char sName[sizeof(Line.sSection) + sizeof(Line.sKey) + 1];
			snprintf(sName, sizeof(sName), "%s.%s", Line.sSection, Line.sKey);
			VALUE Item;
			Item.sName = CopyOf(sName);
			Item.sValue = CopyOf(Value.Text());
			this->Values.Add(Item);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//"remote.origin.url" is the section "remote.origin" and the key "url". False if there is no dot.
bool GitConfig::Split(const char *sName, char *sSection, char *sKey)
{
	const int iFirst = IndexOf(sName, '.');
	const int iLast = LastIndexOf(sName, '.');
	if(iFirst <= 0 || !sName[iLast + 1] || iLast >= 255 || strlen(sName + iLast + 1) > 127)
	{
		return Fail("This is not the name of a setting: %s", sName);
	}
	for(int iChar = 0; iChar < iLast; iChar++)
	{
		sSection[iChar] = (iChar < iFirst) ? ToLower(sName[iChar]) : sName[iChar];
	}
	sSection[iLast] = '\0';
	strcpy(sKey, sName + iLast + 1);
	LCase(sKey);
	return true;
}

const char *GitConfig::Get(const char *sName, const char *sDefault) const
{
	char sSection[256], sKey[128], sFull[400];
	if(!Split(sName, sSection, sKey))
	{
		return sDefault;
	}
	snprintf(sFull, sizeof(sFull), "%s.%s", sSection, sKey);
	for(uint uValue = this->Values.Count(); uValue-- > 0; )
	{
		if(strcmp(this->Values[uValue].sName, sFull) == 0)
		{
			return this->Values[uValue].sValue;
		}
	}
	return sDefault;
}

bool GitConfig::GetBool(const char *sName, bool bDefault) const
{
	const char *sValue = this->Get(sName, NULL);
	if(!sValue)
	{
		return bDefault;
	}
	return strcmpi(sValue, "true") == 0 || strcmpi(sValue, "yes") == 0 || strcmpi(sValue, "on") == 0 || strcmp(sValue, "1") == 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Adds the text to a value, so that reading it gives the same again.
static void AddQuoted(ByteBuffer *pOut, const char *sValue)
{
	const uint uLength = strlen(sValue);
	const bool bQuote = uLength && (sValue[0] == ' ' || sValue[uLength - 1] == ' ' || IndexOf(sValue, '#') >= 0 || IndexOf(sValue, ';') >= 0);
	pOut->AddText(bQuote ? "\"" : "");
	for(; *sValue; sValue++)
	{
		if(*sValue == '\n' || *sValue == '\t')
		{
			pOut->AddText(*sValue == '\n' ? "\\n" : "\\t");
			continue;
		}
		if(*sValue == '"' || *sValue == '\\')
		{
			pOut->AddByte('\\');
		}
		pOut->AddByte((byte)*sValue);
	}
	pOut->AddText(bQuote ? "\"" : "");
}

bool GitConfig::Set(const char *sName, const char *sValue, bool bForAll)
{
	char sSection[256], sKey[128];
	if(!Split(sName, sSection, sKey))
	{
		return false;
	}
	const char *sPath = bForAll ? this->sForAll : this->sRepository;
	if(!sPath[0])
	{
		return Fail("There is no repository here. Use --global for a setting for all repositories.");
	}

	ByteBuffer Text;
	ByteBuffer Value;
	LINE Line;
	size_t uPosition = 0;
	size_t uSectionEnd = 0;
	size_t uFoundStart = 0;
	size_t uFoundEnd = 0;
	Line.sSection[0] = '\0';
	ReadFile(sPath, &Text);
	if(Text.Size() && Text.Data()[Text.Size() - 1] != '\n')
	{
		Text.AddByte('\n');
	}
	while(NextLine(&Text, &uPosition, &Line, &Value))
	{
		if(strcmp(Line.sSection, sSection) != 0)
		{
			continue;
		}
		if(Line.bSection || Line.sKey[0])
		{
			uSectionEnd = Line.uEnd;
		}
		if(strcmp(Line.sKey, sKey) == 0)
		{
			uFoundStart = Line.uStart;
			uFoundEnd = Line.uEnd;
		}
	}

	if(uFoundEnd)
	{
		Text.Remove(uFoundStart, uFoundEnd - uFoundStart);
		uSectionEnd = uFoundStart;
	}
	else if(!sValue)
	{
		return Fail("There is no setting %s.", sName);
	}
	if(sValue)
	{
		ByteBuffer New;
		if(!uSectionEnd)
		{
			const int iDot = IndexOf(sSection, '.');
			if(iDot < 0)
			{
				New.AddFormat("[%s]\n", sSection);
			}
			else{
				New.Add("[", 1);
				New.Add(sSection, iDot);
				New.AddText(" \"");
				for(const char *sChar = sSection + iDot + 1; *sChar; sChar++)
				{
					if(*sChar == '"' || *sChar == '\\')
					{
						New.AddByte('\\');
					}
					New.AddByte((byte)*sChar);
				}
				New.AddText("\"]\n");
			}
			uSectionEnd = Text.Size();
		}
		New.AddFormat("\t%s = ", sName + LastIndexOf(sName, '.') + 1);
		AddQuoted(&New, sValue);
		New.AddByte('\n');
		Text.Insert(uSectionEnd, New.Text());
	}
	return SaveFile(sPath, Text.Data(), Text.Size()) && this->Reload();
}

bool GitConfig::RemoveSection(const char *sSection)
{
	ByteBuffer Text;
	ByteBuffer Value;
	ByteBuffer New;
	LINE Line;
	size_t uPosition = 0;
	Line.sSection[0] = '\0';
	ReadFile(this->sRepository, &Text);
	while(NextLine(&Text, &uPosition, &Line, &Value))
	{
		if(strcmp(Line.sSection, sSection) != 0)
		{
			New.Add(Text.Data() + Line.uStart, Line.uEnd - Line.uStart);
		}
	}
	return SaveFile(this->sRepository, New.Data(), New.Size()) && this->Reload();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
