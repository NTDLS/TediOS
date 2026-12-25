////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _STRINGS_CPP_
#define _STRINGS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See Strings.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"

#include "Strings.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

String::String(void)
{
	this->sText = NULL;
	this->uLength = 0;
	this->uSize = 0;
}

String::String(const char *sText)
{
	this->sText = NULL;
	this->uLength = 0;
	this->uSize = 0;
	this->Add(sText, strlen(sText));
}

String::String(const char *pText, uint uLength)
{
	this->sText = NULL;
	this->uLength = 0;
	this->uSize = 0;
	this->Add(pText, uLength);
}

String::String(const String &Other)
{
	this->sText = NULL;
	this->uLength = 0;
	this->uSize = 0;
	this->Add(Other.Text(), Other.uLength);
}

String::~String(void)
{
	free(this->sText);
}

String &String::operator=(const String &Other)
{
	if(this != &Other)
	{
		this->uLength = 0;
		if(this->sText)
		{
			this->sText[0] = '\0';
		}
		this->Add(Other.Text(), Other.uLength);
	}
	return *this;
}

String &String::operator+=(const char *sText)
{
	this->Add(sText, strlen(sText));
	return *this;
}

String &String::operator+=(char cChar)
{
	this->Add(&cChar, 1);
	return *this;
}

String &String::operator+=(const String &Other)
{
	const String Copy(Other); //It can be this one.
	this->Add(Copy.Text(), Copy.uLength);
	return *this;
}

void String::Add(const char *pText, uint uLength)
{
	if(!uLength)
	{
		return;
	}
	if(this->uLength + uLength + 1 > this->uSize)
	{
		//Exactly as much the first time: most do not change any more.
		const uint uNew = this->sText ? (this->uLength + uLength + 1) * 2 : uLength + 1;
		char *sNew = (char *)realloc(this->sText, uNew);
		if(!sNew)
		{
			FailBuild("There is not enough memory.");
		}
		this->sText = sNew;
		this->uSize = uNew;
	}
	memcpy(this->sText + this->uLength, pText, uLength);
	this->uLength += uLength;
	this->sText[this->uLength] = '\0';
}

bool String::Is(const char *sOther) const
{
	return strcmp(this->Text(), sOther) == 0;
}

bool String::IsSameName(const char *sOther) const
{
	return CompareNames(this->Text(), sOther) == 0;
}

int CompareNames(const char *sFirst, const char *sSecond)
{
	while(*sFirst && ToUpper(*sFirst) == ToUpper(*sSecond))
	{
		sFirst++;
		sSecond++;
	}
	return (int)(byte)ToUpper(*sFirst) - (int)(byte)ToUpper(*sSecond);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

StringSet::StringSet(bool bNames)
{
	this->bNames = bNames;
	this->pItems = NULL;
	this->uCount = 0;
	this->uSize = 0;
	this->pPlaces = NULL;
}

StringSet::~StringSet(void)
{
	for(uint uItem = 0; uItem < this->uCount; uItem++)
	{
		free(this->pItems[uItem].sText);
	}
	free(this->pItems);
	free(this->pPlaces);
}

uint StringSet::Hash(const char *sText) const
{
	uint uHash = 2166136261u; //FNV-1a
	for(; *sText; sText++)
	{
		uHash = (uHash ^ (byte)(this->bNames ? ToUpper(*sText) : *sText)) * 16777619u;
	}
	return uHash;
}

void StringSet::Grow(void)
{
	const uint uNewSize = this->uSize ? this->uSize * 2 : 256;
	SETITEM *pNew = (SETITEM *)realloc(this->pItems, uNewSize * sizeof(SETITEM));
	uint *pNewPlaces = (uint *)calloc(uNewSize, sizeof(uint));
	if(!pNew || !pNewPlaces)
	{
		FailBuild("There is not enough memory.");
	}
	free(this->pPlaces);
	this->pItems = pNew;
	this->pPlaces = pNewPlaces;
	this->uSize = uNewSize;
	for(uint uItem = 0; uItem < this->uCount; uItem++)
	{
		uint *pPlace = &this->pPlaces[this->pItems[uItem].uHash & (this->uSize - 1)];
		this->pItems[uItem].uNext = *pPlace;
		*pPlace = uItem + 1;
	}
}

const uint *StringSet::Find(const char *sText) const
{
	if(!this->uCount)
	{
		return NULL;
	}
	const uint uHash = this->Hash(sText);
	for(uint uItem = this->pPlaces[uHash & (this->uSize - 1)]; uItem; uItem = this->pItems[uItem - 1].uNext)
	{
		const SETITEM *pItem = &this->pItems[uItem - 1];
		if(pItem->uHash == uHash && (this->bNames ? CompareNames(pItem->sText, sText) : strcmp(pItem->sText, sText)) == 0)
		{
			return &pItem->uNumber;
		}
	}
	return NULL;
}

bool StringSet::Add(const char *sText, uint uNumber)
{
	if(this->Has(sText))
	{
		return false;
	}
	if(this->uCount == this->uSize)
	{
		this->Grow();
	}
	SETITEM *pItem = &this->pItems[this->uCount++];
	pItem->sText = DuplicateText(sText);
	if(!pItem->sText)
	{
		FailBuild("There is not enough memory.");
	}
	pItem->uHash = this->Hash(sText);
	pItem->uNumber = uNumber;
	uint *pPlace = &this->pPlaces[pItem->uHash & (this->uSize - 1)];
	pItem->uNext = *pPlace;
	*pPlace = this->uCount;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
