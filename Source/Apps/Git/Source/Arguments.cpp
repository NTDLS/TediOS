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
	}
}

bool Arguments::Option(const char *sShort, const char *sLong)
{
	for(uint uWord = 0; uWord < this->Words.Count(); uWord++)
	{
		if(!this->Used[uWord] && ((sShort && strcmp(this->Words[uWord], sShort) == 0) || (sLong && strcmp(this->Words[uWord], sLong) == 0)))
		{
			this->Used[uWord] = 1;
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
		if((sShort && strcmp(sWord, sShort) == 0) || (sLong && strcmp(sWord, sLong) == 0))
		{
			this->Used[uWord] = 1;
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

bool Arguments::WasUsed(const char *sOption) const
{
	for(uint uWord = 0; uWord < this->Words.Count(); uWord++)
	{
		if(this->Used[uWord] && strcmp(this->Words[uWord], sOption) == 0)
		{
			return true;
		}
	}
	return false;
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
