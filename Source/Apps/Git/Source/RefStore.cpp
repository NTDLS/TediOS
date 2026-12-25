////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_REFSTORE_CPP_
#define _GIT_REFSTORE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The classes of RefStore.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "RefStore.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PACKED_FILE		"packed-refs"
#define PACKED_HEADER	"# pack-refs with: sorted \n"
#define SYMBOLIC		"ref: "

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

RefList::~RefList(void)
{
	for(uint uRef = 0; uRef < this->List.Count(); uRef++)
	{
		free(this->List[uRef].sName);
	}
}

REF *RefList::Add(const char *sName, const OBJECTID *pId)
{
	REF Ref;
	memset(&Ref, 0, sizeof(Ref));
	Ref.sName = CopyOf(sName);
	Ref.Id = *pId;
	this->List.Add(Ref);
	return &this->List[this->List.Count() - 1];
}

const REF *RefList::Find(const char *sName) const
{
	for(uint uRef = 0; uRef < this->List.Count(); uRef++)
	{
		if(strcmp(this->List[uRef].sName, sName) == 0)
		{
			return &this->List[uRef];
		}
	}
	return NULL;
}

void RefList::Remove(uint uIndex)
{
	free(this->List[uIndex].sName);
	this->List.Remove(uIndex);
}

static int CompareRefs(const REF *pFirst, const REF *pSecond)
{
	return ComparePaths(pFirst->sName, pSecond->sName);
}

void RefList::Sort(void)
{
	this->List.Sort(CompareRefs);
	uint uTo = 0;
	for(uint uRef = 0; uRef < this->List.Count(); uRef++)
	{
		if(uRef + 1 < this->List.Count() && strcmp(this->List[uRef].sName, this->List[uRef + 1].sName) == 0)
		{
			free(this->List[uRef].sName);
			continue;
		}
		this->List[uTo++] = this->List[uRef];
	}
	this->List.Cut(uTo);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

RefStore::RefStore(void)
{
	this->sDirectory[0] = '\0';
}

void RefStore::Open(const char *sGitDirectory)
{
	snprintf(this->sDirectory, sizeof(this->sDirectory), "%s", sGitDirectory);
}

bool RefStore::PathOf(const char *sName, char *sOut) const
{
	return JoinPath(sOut, this->sDirectory, sName);
}

//The rules of Git, which also keep a name inside of the directory.
bool RefStore::IsValidName(const char *sName)
{
	const uint uLength = strlen(sName);
	if(!uLength || uLength >= REF_MAX_NAME || sName[0] == '-' || sName[uLength - 1] == '.' || strcmp(sName, "@") == 0)
	{
		return false;
	}
	char cLast = '/';
	for(uint uChar = 0; uChar < uLength; uChar++)
	{
		const char c = sName[uChar];
		if((byte)c <= ' ' || c == 127 || IndexOf("~^:?*[\\\"<>|", c) >= 0 || (c == '/' && cLast == '/') || (c == '.' && (cLast == '.' || cLast == '/'))
			|| (c == '{' && cLast == '@'))
		{
			return false;
		}
		if(c == '.' && strncmp(sName + uChar, ".lock", 5) == 0 && (!sName[uChar + 5] || sName[uChar + 5] == '/'))
		{
			return false;
		}
		cLast = c;
	}
	return cLast != '/';
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void RefStore::ReadPacked(RefList *pOut)
{
	char sPath[APPLICATION_MAX_PATH], sName[REF_MAX_NAME];
	ByteBuffer Text;
	if(!this->PathOf(PACKED_FILE, sPath) || !ReadFile(sPath, &Text))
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
		uint uName = (uLength && sLine[uLength - 1] == '\r') ? uLength - 1 : uLength;
		OBJECTID Id;
		if(sLine[0] != '#' && sLine[0] != '^' && uName > ID_BYTES * 2 + 1 && uName - ID_BYTES * 2 - 1 < sizeof(sName) && ParseId(sLine, &Id))
		{
			uName -= ID_BYTES * 2 + 1;
			memcpy(sName, sLine + ID_BYTES * 2 + 1, uName);
			sName[uName] = '\0';
			pOut->Add(sName, &Id);
		}
		sLine += uLength + (sLine[uLength] ? 1 : 0);
	}
}

bool RefStore::WritePacked(RefList *pRefs)
{
	char sPath[APPLICATION_MAX_PATH], sId[ID_TEXT_SIZE];
	ByteBuffer Text;
	pRefs->Sort();
	Text.AddText(PACKED_HEADER);
	for(uint uRef = 0; uRef < pRefs->Count(); uRef++)
	{
		Text.AddFormat("%s %s\n", FormatId(&(*pRefs)[uRef].Id, sId), (*pRefs)[uRef].sName);
	}
	return this->PathOf(PACKED_FILE, sPath) && SaveFile(sPath, Text.Data(), Text.Size());
}

//All files in this directory of refs, and in those below it.
void RefStore::AddLoose(const char *sName, RefList *pOut)
{
	char sPath[APPLICATION_MAX_PATH], sChild[REF_MAX_NAME];
	SYSFILEINFO Info;
	uint uPosition = 0;
	if(!this->PathOf(sName, sPath))
	{
		return;
	}
	while(FileSystem::ReadDirectory(sPath, &uPosition, &Info, 1) == 1)
	{
		OBJECTID Id;
		if((uint)snprintf(sChild, sizeof(sChild), "%s/%s", sName, Info.sName) >= sizeof(sChild))
		{
			continue;
		}
		if(Info.uAttributes & FILEATTRIB_DIRECTORY)
		{
			this->AddLoose(sChild, pOut);
		}
		else if(this->Read(sChild, &Id))
		{
			pOut->Add(sChild, &Id);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool RefStore::ReadSymbolic(const char *sName, char *sOut)
{
	char sPath[APPLICATION_MAX_PATH];
	ByteBuffer Text;
	if(!this->PathOf(sName, sPath) || !ReadFile(sPath, &Text) || strncmp(Text.Text(), SYMBOLIC, sizeof(SYMBOLIC) - 1) != 0)
	{
		return false;
	}
	snprintf(sOut, REF_MAX_NAME, "%s", Text.Text() + sizeof(SYMBOLIC) - 1);
	for(char *sChar = sOut; *sChar; sChar++)
	{
		if((byte)*sChar < ' ')
		{
			*sChar = '\0';
			break;
		}
	}
	Trim(sOut);
	return IsValidName(sOut);
}

bool RefStore::Read(const char *sName, OBJECTID *pOut)
{
	char sPath[APPLICATION_MAX_PATH], sCurrent[REF_MAX_NAME], sNext[REF_MAX_NAME];
	snprintf(sCurrent, sizeof(sCurrent), "%s", sName);
	for(uint uStep = 0; uStep < 5; uStep++)
	{
		if(!IsValidName(sCurrent) || !this->PathOf(sCurrent, sPath))
		{
			return false;
		}
		if(this->ReadSymbolic(sCurrent, sNext))
		{
			strcpy(sCurrent, sNext);
			continue;
		}
		ByteBuffer Text;
		if(FileExists(sPath) && ReadFile(sPath, &Text) && Text.Size() >= ID_BYTES * 2 && ParseId(Text.Text(), pOut))
		{
			return true;
		}
		RefList Packed;
		this->ReadPacked(&Packed);
		const REF *pRef = Packed.Find(sCurrent);
		if(pRef)
		{
			*pOut = pRef->Id;
		}
		return pRef != NULL;
	}
	return false;
}

bool RefStore::Write(const char *sName, const OBJECTID *pId)
{
	char sPath[APPLICATION_MAX_PATH], sId[ID_TEXT_SIZE + 1];
	if(!IsValidName(sName))
	{
		return Fail("This is not a valid name: %s", sName);
	}
	//"fix" and "fix/one" can not both be files, and Git does not allow it for those in packed-refs either.
	RefList All;
	const uint uLength = strlen(sName);
	this->List("refs/", &All);
	for(uint uRef = 0; uRef < All.Count(); uRef++)
	{
		const char *sOther = All[uRef].sName;
		const uint uOther = strlen(sOther);
		if((uOther > uLength && sOther[uLength] == '/' && strnicmp(sOther, sName, uLength) == 0)
			|| (uLength > uOther && sName[uOther] == '/' && strnicmp(sOther, sName, uOther) == 0))
		{
			return Fail("%s can not be made, because %s exists.", sName, sOther);
		}
	}
	FormatId(pId, sId);
	strcat(sId, "\n");
	//A directory that branches were in before is in the way of a file with its name.
	return this->PathOf(sName, sPath) && (!FileExists(sPath) || !DirectoryExists(sPath) || FileSystem::DeleteDirectory(sPath)
		|| FailFile("Could not write", sPath)) && SaveFile(sPath, sId, strlen(sId));
}

bool RefStore::WriteSymbolic(const char *sName, const char *sTarget)
{
	char sPath[APPLICATION_MAX_PATH];
	ByteBuffer Text;
	Text.AddFormat(SYMBOLIC "%s\n", sTarget);
	return this->PathOf(sName, sPath) && SaveFile(sPath, Text.Data(), Text.Size());
}

bool RefStore::Delete(const char *sName)
{
	char sPath[APPLICATION_MAX_PATH];
	RefList Packed;
	this->ReadPacked(&Packed);
	for(uint uRef = 0; uRef < Packed.Count(); uRef++)
	{
		if(strcmp(Packed[uRef].sName, sName) == 0)
		{
			Packed.Remove(uRef);
			if(!this->WritePacked(&Packed))
			{
				return false;
			}
			break;
		}
	}
	if(!this->PathOf(sName, sPath))
	{
		return false;
	}
	return !FileExists(sPath) || DirectoryExists(sPath) || FileSystem::DeleteFile(sPath) || FailFile("Could not delete", sPath);
}

void RefStore::List(const char *sPrefix, RefList *pOut)
{
	RefList All;
	this->ReadPacked(&All);
	this->AddLoose("refs", &All);	//After those of packed-refs: Sort() keeps the last one.
	All.Sort();
	const uint uLength = strlen(sPrefix);
	for(uint uRef = 0; uRef < All.Count(); uRef++)
	{
		if(strncmp(All[uRef].sName, sPrefix, uLength) == 0)
		{
			pOut->Add(All[uRef].sName, &All[uRef].Id);
		}
	}
}

bool RefStore::Update(const RefList *pNew, const TextList *pRemove)
{
	RefList Packed;
	char sPath[APPLICATION_MAX_PATH];
	this->ReadPacked(&Packed);
	for(uint uRef = Packed.Count(); uRef-- > 0; )
	{
		if(pRemove && pRemove->Has(Packed[uRef].sName))
		{
			Packed.Remove(uRef);
		}
	}
	for(uint uRef = 0; uRef < pNew->Count(); uRef++)
	{
		Packed.Add((*pNew)[uRef].sName, &(*pNew)[uRef].Id);
	}
	if(!this->WritePacked(&Packed))
	{
		return false;
	}
	//A file with an older value would have precedence.
	for(uint uRef = 0; uRef < pNew->Count() + (pRemove ? pRemove->Count() : 0); uRef++)
	{
		const char *sName = (uRef < pNew->Count()) ? (*pNew)[uRef].sName : (*pRemove)[uRef - pNew->Count()];
		if(this->PathOf(sName, sPath) && FileExists(sPath) && !DirectoryExists(sPath) && !FileSystem::DeleteFile(sPath))
		{
			return FailFile("Could not delete", sPath);
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
