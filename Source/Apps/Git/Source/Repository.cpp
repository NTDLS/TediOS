////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_REPOSITORY_CPP_
#define _GIT_REPOSITORY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The class Repository of Repository.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Repository.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_TREE_DEPTH	200

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Repository::Repository(void)
{
	this->sRoot[0] = '\0';
	this->sGit[0] = '\0';
	this->bBare = false;
}

//Is this what a .git directory looks like?
static bool IsGitDirectory(const char *sDirectory)
{
	char sPath[APPLICATION_MAX_PATH];
	return JoinPath(sPath, sDirectory, "HEAD") && FileExists(sPath) && JoinPath(sPath, sDirectory, "objects") && DirectoryExists(sPath)
		&& JoinPath(sPath, sDirectory, "refs") && DirectoryExists(sPath);
}

bool Repository::Find(void)
{
	char sPath[APPLICATION_MAX_PATH], sTry[APPLICATION_MAX_PATH];
	snprintf(sPath, sizeof(sPath), "%s", GetCurrentDirectory());
	while(sPath[0])
	{
		if((JoinPath(sTry, sPath, ".git") && IsGitDirectory(sTry)) || IsGitDirectory(sPath))
		{
			return this->Open(sPath);
		}
		const int iEnd = LastIndexOf(sPath, '\\');
		if(iEnd < 0 || !sPath[iEnd + 1])
		{
			break;
		}
		sPath[iEnd <= 2 ? 3 : iEnd] = '\0';		//"C:\" keeps its "\".
	}
	return Fail("There is no Git repository in this directory, or in one that it is in.");
}

bool Repository::Open(const char *sDirectory)
{
	char sPath[APPLICATION_MAX_PATH];
	snprintf(this->sRoot, sizeof(this->sRoot), "%s", sDirectory);
	if(!JoinPath(this->sGit, sDirectory, ".git"))
	{
		return false;
	}
	this->bBare = !IsGitDirectory(this->sGit);
	if(this->bBare)
	{
		snprintf(this->sGit, sizeof(this->sGit), "%s", sDirectory);
		if(!IsGitDirectory(this->sGit))
		{
			return Fail("There is no Git repository in %s.", sDirectory);
		}
	}
	if(!this->GitPath("config", sPath) || !this->Config.Load(sPath))
	{
		return false;
	}
	if(strcmpi(this->Config.Get("extensions.objectformat", "sha1"), "sha1") != 0 || strcmpi(this->Config.Get("extensions.refstorage", "files"), "files") != 0)
	{
		return Fail("This repository uses a newer format than this Git knows.");
	}
	this->Refs.Open(this->sGit);
	this->LoadShallow();
	return this->GitPath("objects", sPath) && this->Objects.Open(sPath);
}

bool Repository::Create(const char *sRoot, const char *sBranch, bool bBare)
{
	static const char *const sDirectories[] = { "objects\\pack", "objects\\info", "refs\\heads", "refs\\tags", "info" };
	static const char sConfig[] = "[core]\n\trepositoryformatversion = 0\n\tfilemode = false\n\tsymlinks = false\n\tignorecase = true\n";
	static const char sExclude[] = "# Files that Git ignores, only in this repository. Like .gitignore.\n";
	char sGit[APPLICATION_MAX_PATH], sPath[APPLICATION_MAX_PATH], sHead[REF_MAX_NAME + 32];
	ByteBuffer Settings;
	if(!JoinPath(sGit, sRoot, bBare ? "" : ".git"))
	{
		return false;
	}
	Settings.AddText(sConfig);
	Settings.AddFormat("\tbare = %s\n", bBare ? "true" : "false");
	for(uint uIndex = 0; uIndex < sizeof(sDirectories) / sizeof(sDirectories[0]); uIndex++)
	{
		if(!JoinPath(sPath, sGit, sDirectories[uIndex]) || !MakeDirectories(sPath))
		{
			return false;
		}
	}
	snprintf(sHead, sizeof(sHead), "ref: " REF_HEADS "%s\n", sBranch);
	return JoinPath(sPath, sGit, "config") && SaveFile(sPath, Settings.Data(), Settings.Size())
		&& JoinPath(sPath, sGit, "info\\exclude") && SaveFile(sPath, sExclude, sizeof(sExclude) - 1)
		&& JoinPath(sPath, sGit, "HEAD") && SaveFile(sPath, sHead, strlen(sHead));	//Last: this makes it a repository.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Repository::LoadShallow(void)
{
	char sPath[APPLICATION_MAX_PATH];
	ByteBuffer Text;
	OBJECTID Id;
	if(!this->GitPath("shallow", sPath) || !ReadFile(sPath, &Text))
	{
		return;
	}
	for(const char *sLine = Text.Text(); ParseId(sLine, &Id); )
	{
		this->Shallow.Add(&Id);
		sLine += ID_BYTES * 2;
		while(*sLine == '\r' || *sLine == '\n')
		{
			sLine++;
		}
	}
}

bool Repository::SaveShallow(const IdTable *pNew)
{
	char sPath[APPLICATION_MAX_PATH], sId[ID_TEXT_SIZE];
	ByteBuffer Text;
	if(!this->GitPath("shallow", sPath))
	{
		return false;
	}
	for(uint uId = 0; uId < pNew->Count(); uId++)
	{
		Text.AddFormat("%s\n", FormatId((*pNew)[uId], sId));
	}
	this->Shallow.Clear();
	for(uint uId = 0; uId < pNew->Count(); uId++)
	{
		this->Shallow.Add((*pNew)[uId]);
	}
	if(!Text.Size())
	{
		return !FileExists(sPath) || FileSystem::DeleteFile(sPath) || FailFile("Could not delete", sPath);
	}
	return SaveFile(sPath, Text.Data(), Text.Size());
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Repository::CurrentBranch(char *sOut)
{
	char sName[REF_MAX_NAME];
	if(!this->Refs.ReadSymbolic("HEAD", sName) || strncmp(sName, REF_HEADS, sizeof(REF_HEADS) - 1) != 0)
	{
		sOut[0] = '\0';
		return false;
	}
	strcpy(sOut, sName + sizeof(REF_HEADS) - 1);
	return true;
}

bool Repository::MoveHead(const OBJECTID *pId)
{
	char sBranch[REF_MAX_NAME], sName[REF_MAX_NAME + 16];
	if(!this->CurrentBranch(sBranch))
	{
		return this->Refs.Write("HEAD", pId);
	}
	snprintf(sName, sizeof(sName), REF_HEADS "%s", sBranch);
	return this->Refs.Write(sName, pId);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A name or an id, without anything after it.
bool Repository::ResolveName(const char *sName, OBJECTID *pOut)
{
	static const char *const sPlaces[] = { "", "refs/", REF_TAGS, REF_HEADS, REF_REMOTES };
	char sFull[REF_MAX_NAME + 32];
	const uint uLength = strlen(sName);
	if(strcmp(sName, "@") == 0)
	{
		sName = "HEAD";
	}
	if(uLength == ID_BYTES * 2 && ParseId(sName, pOut))
	{
		return this->Objects.Has(pOut) || Fail("There is no object %s.", sName);
	}
	for(uint uPlace = 0; uPlace <= sizeof(sPlaces) / sizeof(sPlaces[0]); uPlace++)
	{
		const bool bRemoteHead = (uPlace == sizeof(sPlaces) / sizeof(sPlaces[0]));
		if((uint)snprintf(sFull, sizeof(sFull), "%s%s%s", bRemoteHead ? REF_REMOTES : sPlaces[uPlace], sName, bRemoteHead ? "/HEAD" : "") >= REF_MAX_NAME)
		{
			break;
		}
		//In .git itself only names like HEAD and MERGE_HEAD, not files like "config" or "index".
		if((uPlace == 0 && strncmp(sName, "refs/", 5) != 0 && !IsUpper(sName[0])) || !this->Refs.Read(sFull, pOut))
		{
			continue;
		}
		return true;
	}
	const uint uFound = this->Objects.FindShort(sName, pOut);
	if(uFound > 1)
	{
		return Fail("Several objects start with %s, give more digits.", sName);
	}
	return uFound == 1 || Fail("There is no branch, tag or commit %s.", sName);
}

bool Repository::Resolve(const char *sText, OBJECTID *pOut)
{
	char sName[REF_MAX_NAME];
	uint uName = 0;
	while(sText[uName] && sText[uName] != '~' && sText[uName] != '^' && uName < sizeof(sName) - 1)
	{
		sName[uName] = sText[uName];
		uName++;
	}
	sName[uName] = '\0';
	if(!this->ResolveName(uName ? sName : "HEAD", pOut))
	{
		return false;
	}
	for(sText += uName; *sText; )
	{
		const char cKind = *sText++;
		if(cKind != '~' && cKind != '^')
		{
			return Fail("This is not clear: %s", sText - 1);
		}
		if(cKind == '^' && *sText == '{')
		{
			//"^{tree}" and "^{commit}". "^{}" is what a tag is of.
			char sType[16];
			uint uType = 0;
			for(sText++; *sText && *sText != '}' && uType < sizeof(sType) - 1; sText++)
			{
				sType[uType++] = *sText;
			}
			sType[uType] = '\0';
			if(*sText != '}' || (uType && !TypeOf(sType)))
			{
				return Fail("This is not clear: %s", sType);
			}
			sText++;
			if(!this->Peel(pOut, TypeOf(sType), pOut))
			{
				return false;
			}
			continue;
		}
		uint uNumber = 0;
		bool bNumber = false;
		while(isdigit(*sText) && uNumber < 100000000)
		{
			uNumber = uNumber * 10 + (uint)(*sText++ - '0');
			bNumber = true;
		}
		uNumber = bNumber ? uNumber : 1;

		//"~3" is three times the first parent, "^3" is the third one.
		if(!this->Peel(pOut, OBJECT_COMMIT, pOut))
		{
			return false;
		}
		for(uint uStep = 0; uStep < (cKind == '~' ? uNumber : (uNumber ? 1 : 0)); uStep++)
		{
			Commit Here;
			const uint uParent = (cKind == '~') ? 1 : uNumber;
			if(!Here.Load(&this->Objects, pOut))
			{
				return false;
			}
			if(uParent > Here.Parents.Count() || this->IsShallow(pOut))
			{
				char sId[ID_TEXT_SIZE];
				return Fail("%s has no such parent%s.", FormatShortId(pOut, sId), this->IsShallow(pOut) ? " here, it was cloned with --depth" : "");
			}
			*pOut = Here.Parents[uParent - 1];
		}
	}
	return true;
}

bool Repository::ResolveCommit(const char *sText, OBJECTID *pOut)
{
	return this->Resolve(sText, pOut) && this->Peel(pOut, OBJECT_COMMIT, pOut);
}

bool Repository::Peel(const OBJECTID *pId, uint uType, OBJECTID *pOut)
{
	OBJECTID Id = *pId;
	for(uint uStep = 0; uStep < 20; uStep++)
	{
		ByteBuffer Data;
		uint uFound;
		if(!this->Objects.Read(&Id, OBJECT_NONE, &Data, &uFound))
		{
			return false;
		}
		if(uFound == uType || (uType == OBJECT_NONE && uFound != OBJECT_TAG))
		{
			*pOut = Id;
			return true;
		}
		const char *sNext = (uFound == OBJECT_TAG) ? "object " : (uFound == OBJECT_COMMIT && uType == OBJECT_TREE) ? "tree " : NULL;
		if(!sNext || strncmp(Data.Text(), sNext, strlen(sNext)) != 0 || !ParseId(Data.Text() + strlen(sNext), &Id))
		{
			char sId[ID_TEXT_SIZE];
			return Fail("%s is a %s, and not a %s.", FormatShortId(pId, sId), TypeName(uFound), TypeName(uType));
		}
	}
	return Fail("A tag has too many tags in it.");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool NextTreeEntry(const ByteBuffer *pTree, size_t *pPosition, uint *pMode, const char **psName, OBJECTID *pId)
{
	const byte *pData = pTree->Data();
	const size_t uSize = pTree->Size();
	size_t uAt = *pPosition;
	if(uAt >= uSize)
	{
		return false;
	}
	*pMode = 0;
	while(pData[uAt] >= '0' && pData[uAt] <= '7')
	{
		*pMode = *pMode * 8 + (pData[uAt++] - '0');
	}
	if(pData[uAt] != ' ')
	{
		return Fail("A directory in the repository is damaged.");
	}
	*psName = (const char *)pData + uAt + 1;
	uAt += (size_t)strlen(*psName) + 2;
	if(uAt + ID_BYTES > uSize)
	{
		return Fail("A directory in the repository is damaged.");
	}
	memcpy(pId, pData + uAt, ID_BYTES);
	*pPosition = uAt + ID_BYTES;
	return true;
}

//Names that would lead out of the directory, or change .git itself. Nobody makes these by accident.
static bool IsSafeName(const char *sName)
{
	return *sName && strcmp(sName, ".") != 0 && strcmp(sName, "..") != 0 && strcmpi(sName, ".git") != 0 && IndexOf(sName, '/') < 0;
}

bool Repository::ReadTreeInto(const OBJECTID *pTree, ByteBuffer *pPath, uint uDepth, FileList *pOut)
{
	ByteBuffer Tree;
	size_t uPosition = 0;
	uint uMode;
	const char *sName;
	OBJECTID Id;
	if(uDepth > MAX_TREE_DEPTH)
	{
		return Fail("The repository has too many directories in each other.");
	}
	if(!this->Objects.Read(pTree, OBJECT_TREE, &Tree))
	{
		return false;
	}
	const size_t uLength = pPath->Size();
	while(uPosition < Tree.Size())
	{
		if(!NextTreeEntry(&Tree, &uPosition, &uMode, &sName, &Id))
		{
			return false;
		}
		if(!IsSafeName(sName))
		{
			return Fail("The repository has a file with a name that is not allowed: %s%s", pPath->Text(), sName);
		}
		pPath->AddText(sName);
		if(IsTree(uMode))
		{
			pPath->AddByte('/');
			if(!this->ReadTreeInto(&Id, pPath, uDepth + 1, pOut))
			{
				return false;
			}
		}
		else{
			pOut->Append(pPath->Text(), uMode, &Id);
		}
		pPath->SetSize(uLength);
	}
	return true;
}

bool Repository::ReadTree(const OBJECTID *pTree, FileList *pOut)
{
	ByteBuffer Path;
	pOut->Clear();
	return this->ReadTreeInto(pTree, &Path, 0, pOut);
}

bool Repository::ReadCommitFiles(const OBJECTID *pCommit, FileList *pOut)
{
	OBJECTID Tree;
	return this->Peel(pCommit, OBJECT_TREE, &Tree) && this->ReadTree(&Tree, pOut);
}

bool Repository::FindInTree(const OBJECTID *pTree, const char *sPath, uint *pMode, OBJECTID *pOut)
{
	OBJECTID Id = *pTree;
	*pMode = MODE_TREE;
	while(*sPath)
	{
		uint uLength = 0;
		while(sPath[uLength] && sPath[uLength] != '/')
		{
			uLength++;
		}
		ByteBuffer Tree;
		size_t uPosition = 0;
		uint uMode;
		const char *sName;
		OBJECTID Here;
		bool bFound = false;
		if(!IsTree(*pMode) || !this->Objects.Read(&Id, OBJECT_TREE, &Tree))
		{
			return false;
		}
		while(!bFound && NextTreeEntry(&Tree, &uPosition, &uMode, &sName, &Here))
		{
			bFound = (strlen(sName) == uLength && strncmp(sName, sPath, uLength) == 0);
		}
		if(!bFound)
		{
			return false;
		}
		*pMode = uMode;
		Id = Here;
		sPath += uLength;
		while(*sPath == '/')
		{
			sPath++;
		}
	}
	*pOut = Id;
	return true;
}

//Writes the directory of the entry at *pIndex, whose path has uPrefix characters, and moves *pIndex past all that is in it.
bool Repository::WriteTreePart(const FileList *pFiles, uint *pIndex, uint uPrefix, OBJECTID *pOut)
{
	ByteBuffer Tree;
	const char *sPrefix = (*pIndex < pFiles->Count()) ? (*pFiles)[*pIndex].sPath : "";
	while(*pIndex < pFiles->Count() && strncmp((*pFiles)[*pIndex].sPath, sPrefix, uPrefix) == 0)
	{
		const FILEENTRY *pEntry = &(*pFiles)[*pIndex];
		const char *sName = pEntry->sPath + uPrefix;
		const int iSlash = IndexOf(sName, '/');
		OBJECTID Id = pEntry->Id;
		if(pEntry->uStage)
		{
			return Fail("%s still has a conflict.", pEntry->sPath);
		}
		if(iSlash >= 0)
		{
			char *sDirectory = CopyOf(sName, iSlash);
			const bool bOk = this->WriteTreePart(pFiles, pIndex, uPrefix + iSlash + 1, &Id);
			Tree.AddText("40000 ");
			Tree.Add(sDirectory, iSlash + 1);
			free(sDirectory);
			if(!bOk)
			{
				return false;
			}
		}
		else{
			Tree.AddText((pEntry->uMode & MODE_KIND) == MODE_LINK ? "120000 " : IsModule(pEntry->uMode) ? "160000 "
				: (pEntry->uMode & 0111) ? "100755 " : "100644 ");
			Tree.Add(sName, strlen(sName) + 1);
			(*pIndex)++;
		}
		Tree.Add(&Id, ID_BYTES);
	}
	return this->Objects.Write(OBJECT_TREE, Tree.Data(), Tree.Size(), pOut);
}

bool Repository::WriteTree(const FileList *pFiles, OBJECTID *pOut)
{
	uint uIndex = 0;
	return this->WriteTreePart(pFiles, &uIndex, 0, pOut);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Repository::GetIdentity(ByteBuffer *pOut)
{
	const char *sName = this->Config.Get("user.name", "");
	const char *sAddress = this->Config.Get("user.email", "");
	int iOffset;
	if(!sName[0] || !sAddress[0])
	{
		return Fail("Git does not know who you are. Tell it once, for all repositories:\n"
			"  git config --global user.name \"Your name\"\n  git config --global user.email you@example.com");
	}
	const uint uTime = CurrentTime(&iOffset);
	const uint uMinutes = (uint)(iOffset < 0 ? -iOffset : iOffset);
	const char *sParts[] = { sName, " <", sAddress, ">" };
	for(uint uPart = 0; uPart < 4; uPart++)
	{
		for(const char *sChar = sParts[uPart]; *sChar; sChar++)
		{
			//These would end the name or the address.
			if((uPart & 1) || ((byte)*sChar >= ' ' && *sChar != '<' && *sChar != '>'))
			{
				pOut->AddByte((byte)*sChar);
			}
		}
	}
	pOut->AddFormat(" %u %c%02u%02u", uTime, iOffset < 0 ? '-' : '+', uMinutes / 60, uMinutes % 60);
	return true;
}

bool Repository::WriteCommit(const OBJECTID *pTree, const PodList<OBJECTID> *pParents, const char *sMessage, const Commit *pAuthor,
	OBJECTID *pOut)
{
	ByteBuffer Text;
	ByteBuffer Identity;
	char sId[ID_TEXT_SIZE];
	if(!this->GetIdentity(&Identity))
	{
		return false;
	}
	Text.AddFormat("tree %s\n", FormatId(pTree, sId));
	for(uint uParent = 0; uParent < pParents->Count(); uParent++)
	{
		Text.AddFormat("parent %s\n", FormatId(&(*pParents)[uParent], sId));
	}
	Text.AddText("author ");
	if(pAuthor)
	{
		char sPerson[512], sZone[8];
		uint uTime;
		pAuthor->GetPerson("author", sPerson, sizeof(sPerson), &uTime, sZone);
		Text.AddFormat("%s %u %s", sPerson, uTime, sZone);
	}
	else{
		Text.AddText(Identity.Text());
	}
	Text.AddText("\ncommitter ");
	Text.AddText(Identity.Text());
	Text.AddText("\n\n");
	Text.AddText(sMessage);
	if(Text.Data()[Text.Size() - 1] != '\n')
	{
		Text.AddByte('\n');
	}
	return this->Objects.Write(OBJECT_COMMIT, Text.Data(), Text.Size(), pOut);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define BIT_FIRST	1
#define BIT_SECOND	2
#define BIT_BOTH	3

bool Repository::MergeBase(const OBJECTID *pFirst, const OBJECTID *pSecond, OBJECTID *pOut)
{
	History Walk(this);
	uint uBits;
	Walk.Add(pFirst, BIT_FIRST);
	Walk.Add(pSecond, BIT_SECOND);
	while(Walk.Next(pOut, &uBits))
	{
		if(uBits == BIT_BOTH)
		{
			return true;
		}
	}
	return Walk.Failed() ? false : Fail("They have no commit in common.");
}

bool Repository::IsAncestor(const OBJECTID *pOld, const OBJECTID *pNew)
{
	History Walk(this);
	OBJECTID Id;
	uint uBits;
	Walk.Add(pNew, BIT_FIRST);
	while(Walk.Next(&Id, &uBits))
	{
		if(SameId(&Id, pOld))
		{
			return true;
		}
	}
	return false;
}

bool Repository::CountDifference(const OBJECTID *pFirst, const OBJECTID *pSecond, uint *pOnlyFirst, uint *pOnlySecond)
{
	History Walk(this);
	OBJECTID Id;
	uint uBits;
	IdTable First;
	IdTable Second;
	IdTable Both;
	Walk.Add(pFirst, BIT_FIRST);
	Walk.Add(pSecond, BIT_SECOND);
	while(Walk.Next(&Id, &uBits, BIT_BOTH))
	{
		(uBits == BIT_BOTH ? &Both : uBits == BIT_FIRST ? &First : &Second)->Add(&Id);
	}
	//A commit can come again with more bits, when the clocks of people were wrong.
	*pOnlyFirst = 0;
	*pOnlySecond = 0;
	for(uint uId = 0; uId < First.Count(); uId++)
	{
		*pOnlyFirst += (Both.Has(First[uId]) || Second.Has(First[uId])) ? 0 : 1;
	}
	for(uint uId = 0; uId < Second.Count(); uId++)
	{
		*pOnlySecond += (Both.Has(Second[uId]) || First.Has(Second[uId])) ? 0 : 1;
	}
	return !Walk.Failed();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
