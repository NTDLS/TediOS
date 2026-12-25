////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_PATTERN_CPP_
#define _GIT_PATTERN_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions and the class of Pattern.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Pattern.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_STEPS	100000	//A pattern with many "*" could take forever.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Does the character fit in "[...]"? Moves *ppPattern past it. False without a "]" too.
static bool MatchSet(const char **ppPattern, char cChar)
{
	const char *sAt = *ppPattern + 1;
	const bool bNot = (*sAt == '!' || *sAt == '^');
	bool bFound = false;
	sAt += bNot ? 1 : 0;
	const char *sFirst = sAt;
	while(*sAt && (*sAt != ']' || sAt == sFirst))
	{
		if(*sAt == '\\' && sAt[1])
		{
			sAt++;
		}
		const byte uLow = (byte)ToLower(*sAt);
		byte uHigh = uLow;
		if(sAt[1] == '-' && sAt[2] && sAt[2] != ']')
		{
			uHigh = (byte)ToLower(sAt[2]);
			sAt += 2;
		}
		bFound = bFound || ((byte)cChar >= uLow && (byte)cChar <= uHigh);
		sAt++;
	}
	if(!*sAt)
	{
		return false;
	}
	*ppPattern = sAt + 1;
	return bFound != bNot;
}

static bool Match(const char *sPattern, const char *sText, bool bPath, bool bStart, uint *pSteps)
{
	while(*sPattern)
	{
		if(++*pSteps > MAX_STEPS)
		{
			return false;
		}
		if(*sPattern == '*')
		{
			const bool bAll = (sPattern[1] == '*');
			if(bPath && bAll && bStart && sPattern[2] == '/')
			{
				//"**/" is any number of directories, also none.
				if(Match(sPattern + 3, sText, bPath, true, pSteps))
				{
					return true;
				}
				for(; *sText; sText++)
				{
					if(*sText == '/' && Match(sPattern + 3, sText + 1, bPath, true, pSteps))
					{
						return true;
					}
				}
				return false;
			}
			while(*sPattern == '*')
			{
				sPattern++;
			}
			const bool bStop = bPath && !(bAll && bStart && !*sPattern);
			while(true)
			{
				if(Match(sPattern, sText, bPath, false, pSteps))
				{
					return true;
				}
				if(!*sText || (bStop && *sText == '/'))
				{
					return false;
				}
				sText++;
			}
		}
		if(!*sText)
		{
			return false;
		}
		const char cChar = ToLower(*sText);
		if(*sPattern == '[')
		{
			if((bPath && cChar == '/') || !MatchSet(&sPattern, cChar))
			{
				return false;
			}
			bStart = false;
			sText++;
			continue;
		}
		if(*sPattern == '?')
		{
			if(bPath && cChar == '/')
			{
				return false;
			}
		}
		else{
			if(*sPattern == '\\' && sPattern[1])
			{
				sPattern++;
			}
			if(ToLower(*sPattern) != cChar)
			{
				return false;
			}
		}
		bStart = (cChar == '/');
		sPattern++;
		sText++;
	}
	return !*sText;
}

bool MatchPattern(const char *sPattern, const char *sText, bool bPath)
{
	uint uSteps = 0;
	return Match(sPattern, sText, bPath, true, &uSteps);
}

bool HasWildcard(const char *sText)
{
	return IndexOf(sText, '*') >= 0 || IndexOf(sText, '?') >= 0 || IndexOf(sText, '[') >= 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void IgnoreRules::Load(const char *sFile, const char *sBase)
{
	ByteBuffer Text;
	if(!FileExists(sFile) || !ReadFile(sFile, &Text))
	{
		return;
	}
	const char *sLine = Text.Text();
	while(*sLine)
	{
		uint uLength = 0;
		while(sLine[uLength] && sLine[uLength] != '\n')
		{
			uLength++;
		}
		const char *sNext = sLine + uLength + (sLine[uLength] ? 1 : 0);
		if(uLength && sLine[uLength - 1] == '\r')
		{
			uLength--;
		}
		while(uLength && sLine[uLength - 1] == ' ' && !(uLength > 1 && sLine[uLength - 2] == '\\'))
		{
			uLength--;
		}

		RULE Rule;
		memset(&Rule, 0, sizeof(Rule));
		if(uLength && *sLine != '#')
		{
			if(*sLine == '!')
			{
				Rule.bNot = true;
				sLine++;
				uLength--;
			}
			if(uLength && sLine[uLength - 1] == '/')
			{
				Rule.bDirectory = true;
				uLength--;
			}
			char *sPattern = CopyOf(sLine, uLength);
			Rule.bPath = (IndexOf(sPattern, '/') >= 0);
			if(*sPattern == '/')
			{
				memmove(sPattern, sPattern + 1, uLength);
			}
			if(*sPattern)
			{
				Rule.sPattern = sPattern;
				Rule.sBase = CopyOf(sBase);
				Rule.uBase = strlen(sBase);
				this->Rules.Add(Rule);
			}
			else{
				free(sPattern);
			}
		}
		sLine = sNext;
	}
}

void IgnoreRules::Cut(uint uCount)
{
	for(uint uRule = uCount; uRule < this->Rules.Count(); uRule++)
	{
		free(this->Rules[uRule].sPattern);
		free(this->Rules[uRule].sBase);
	}
	this->Rules.Cut(uCount);
}

bool IgnoreRules::Ignores(const char *sPath, bool bDirectory) const
{
	const char *sName = sPath + LastIndexOf(sPath, '/') + 1;
	for(uint uIndex = this->Rules.Count(); uIndex-- > 0; )
	{
		const RULE *pRule = &this->Rules[uIndex];
		if((pRule->bDirectory && !bDirectory) || strncmp(sPath, pRule->sBase, pRule->uBase) != 0)
		{
			continue;
		}
		if(MatchPattern(pRule->sPattern, pRule->bPath ? sPath + pRule->uBase : sName, pRule->bPath))
		{
			return !pRule->bNot;
		}
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
