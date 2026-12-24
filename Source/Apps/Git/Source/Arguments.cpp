////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_ARGUMENTS_CPP_
#define _GIT_ARGUMENTS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The class Arguments of Commands.h, and what several commands need.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Commands.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Arguments::Arguments(void)
{
	this->iDashes = -1;
	this->bMissing = false;
	this->sMissing = "";
}

void Arguments::Parse(const char *sText)
{
	char sWord[APPLICATION_MAX_PATH];
	while(NextArgument(&sText, sWord, sizeof(sWord)))
	{
		if(this->iDashes >= 0)
		{
			this->After.Add(sWord);
			continue;
		}
		if(strcmp(sWord, "--") == 0)
		{
			this->iDashes = (int)this->Words.Count();
			continue;
		}
		this->Words.Add(sWord);
		this->Used.Add(0);
		this->Letters.Add(0);
	}
}

//The bits of an option like "-am" that has several letters, one for each of them. 0 for all other words.
static uint AllLetters(const char *sWord)
{
	uint uLength = 0;
	if(sWord[0] != '-')
	{
		return 0;
	}
	for(sWord++; IsLower(ToLower(sWord[uLength])); uLength++) { }
	return (sWord[uLength] || !uLength || uLength > 16) ? 0 : (1u << uLength) - 1;
}

//Takes a letter out of such an option, like the "-a" of "-am". The one with a value must be the last letter.
bool Arguments::TakeLetter(uint uWord, const char *sShort, bool bLast)
{
	const char *sWord = this->Words[uWord];
	const uint uAll = AllLetters(sWord);
	bool bFound = false;
	for(uint uLetter = 0; sShort && !sShort[2] && (uAll >> uLetter) != 0; uLetter++)
	{
		if(sWord[uLetter + 1] == sShort[1] && !(this->Letters[uWord] & (1u << uLetter)) && (!bLast || (uAll >> uLetter) == 1))
		{
			this->Letters[uWord] |= 1u << uLetter;
			bFound = true;
		}
	}
	if(bFound && this->Letters[uWord] == uAll)
	{
		this->Used[uWord] = 1;
	}
	return bFound;
}

bool Arguments::Option(const char *sShort, const char *sLong)
{
	for(uint uWord = 0; uWord < this->Words.Count(); uWord++)
	{
		if(this->Used[uWord])
		{
			continue;
		}
		if((sShort && strcmp(this->Words[uWord], sShort) == 0) || (sLong && strcmp(this->Words[uWord], sLong) == 0))
		{
			this->Used[uWord] = 1;
			return true;
		}
		if(this->TakeLetter(uWord, sShort, false))
		{
			return true;
		}
	}
	return false;
}

const char *Arguments::Value(const char *sShort, const char *sLong)
{
	const uint uLong = sLong ? strlen(sLong) : 0;
	for(uint uWord = 0; uWord < this->Words.Count(); uWord++)
	{
		const char *sWord = this->Words[uWord];
		if(this->Used[uWord])
		{
			continue;
		}
		if(uLong && strncmp(sWord, sLong, uLong) == 0 && sWord[uLong] == '=')
		{
			this->Used[uWord] = 1;
			return sWord + uLong + 1;
		}
		const bool bWhole = (sShort && strcmp(sWord, sShort) == 0) || (sLong && strcmp(sWord, sLong) == 0);
		if(bWhole || this->TakeLetter(uWord, sShort, true))
		{
			this->Used[uWord] = bWhole ? 1 : this->Used[uWord];
			if(uWord + 1 >= this->Words.Count() || this->Used[uWord + 1])
			{
				this->bMissing = true;
				this->sMissing = sWord;
				return NULL;
			}
			this->Used[uWord + 1] = 1;
			return this->Words[uWord + 1];
		}
	}
	return NULL;
}

uint Arguments::Number(const char *sShort, const char *sLong, uint uDefault)
{
	const char *sValue = this->Value(sShort, sLong);
	if(!sValue)
	{
		return uDefault;
	}
	const uint uValue = ParseNumber(sValue, 0xFFFFFFFFu);
	if(uValue == 0xFFFFFFFFu)
	{
		this->bMissing = true;
		this->sMissing = sShort ? sShort : sLong;
		return uDefault;
	}
	return uValue;
}

const char *Arguments::Dashed(void)
{
	for(uint uWord = 0; uWord < this->Words.Count(); uWord++)
	{
		if(!this->Used[uWord] && this->Words[uWord][0] == '-' && ParseNumber(this->Words[uWord] + 1, 0) != 0)
		{
			this->Used[uWord] = 1;
			return this->Words[uWord] + 1;
		}
	}
	return NULL;
}

bool Arguments::Check(uint uMin, uint uMax)
{
	if(this->bMissing)
	{
		return Fail("%s needs a value.", this->sMissing);
	}
	for(uint uWord = 0; uWord < this->Words.Count(); uWord++)
	{
		if(this->Used[uWord])
		{
			continue;
		}
		if(this->Words[uWord][0] == '-' && this->Words[uWord][1])
		{
			return Fail("This command has no option %s. \"git help\" lists all.", this->Words[uWord]);
		}
		this->Rest.Add(this->Words[uWord]);
	}
	if(this->Rest.Count() < uMin)
	{
		return Fail("Something is missing after this command. \"git help\" lists what it needs.");
	}
	if(this->Rest.Count() > uMax)
	{
		return Fail("This is too much after this command: %s", this->Rest[uMax]);
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool OpenHere(Repository *pRepository, GitIndex *pIndex)
{
	char sPath[APPLICATION_MAX_PATH];
	if(!pRepository->Find())
	{
		return false;
	}
	if(!pIndex)
	{
		return true;
	}
	if(pRepository->IsBare())
	{
		return Fail("This repository has no files to work on.");
	}
	return pRepository->GitPath("index", sPath) && pIndex->Read(sPath);
}

bool AddPaths(Repository *pRepository, const Arguments *pArguments, uint uFirst, PathFilter *pOut)
{
	for(uint uPath = uFirst; uPath < pArguments->Count(); uPath++)
	{
		if(!pOut->Add(pRepository, (*pArguments)[uPath]))
		{
			return false;
		}
	}
	for(uint uPath = 0; uPath < pArguments->Paths()->Count(); uPath++)
	{
		if(!pOut->Add(pRepository, (*pArguments->Paths())[uPath]))
		{
			return false;
		}
	}
	return true;
}

bool IsMerging(Repository *pRepository, OBJECTID *pTheirs)
{
	char sPath[APPLICATION_MAX_PATH];
	return pRepository->GitPath("MERGE_HEAD", sPath) && FileExists(sPath) && pRepository->Refs.Read("MERGE_HEAD", pTheirs);
}

bool ForgetMerge(Repository *pRepository)
{
	static const char *const sNames[] = { "MERGE_HEAD", "MERGE_MSG" };
	char sPath[APPLICATION_MAX_PATH];
	for(uint uName = 0; uName < sizeof(sNames) / sizeof(sNames[0]); uName++)
	{
		if(pRepository->GitPath(sNames[uName], sPath) && FileExists(sPath) && !FileSystem::DeleteFile(sPath))
		{
			return FailFile("Could not delete", sPath);
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
