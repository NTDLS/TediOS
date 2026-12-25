////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_CLONECOMMANDS_CPP_
#define _GIT_CLONECOMMANDS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Commands that make a repository, or that use another one: init, clone, fetch, pull, push, remote, ls-remote and config.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Commands.h"
#include "Merge.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define DEFAULT_BRANCH	"main"
#define UNSHALLOW		0x7FFFFFFF

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int CommandInit(Arguments *pArguments)
{
	char sPath[APPLICATION_MAX_PATH], sGit[APPLICATION_MAX_PATH];
	const char *sBranch = pArguments->Value("-b", "--initial-branch");
	const bool bBare = pArguments->Option(NULL, "--bare");
	Repository Old;
	if(!pArguments->Check(0, 1))
	{
		return COMMAND_FAILED;
	}
	if(!sBranch)
	{
		Old.Config.Load("");
		sBranch = Old.Config.Get("init.defaultbranch", DEFAULT_BRANCH);
	}
	if(!RefStore::IsValidName(sBranch))
	{
		Fail("This is not a valid name: %s", sBranch);
		return COMMAND_FAILED;
	}
	if(!FullPath(pArguments->Count() ? (*pArguments)[0] : ".", sPath))
	{
		Fail("The path is too long.");
		return COMMAND_FAILED;
	}
	if(JoinPath(sGit, sPath, bBare ? "HEAD" : ".git\\HEAD") && FileExists(sGit))
	{
		Fail("There is a repository in %s already.", sPath);
		return COMMAND_FAILED;
	}
	if(!MakeDirectories(sPath) || !Repository::Create(sPath, sBranch, bBare))
	{
		return COMMAND_FAILED;
	}
	Output::Print("Made an empty repository in %s\n", sPath);
	return COMMAND_OK;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//"https://github.com/ted/stuff.git" is cloned into "stuff".
static bool NameFromAddress(const char *sAddress, char *sOut, uint uSize)
{
	uint uEnd = strlen(sAddress);
	while(uEnd && (sAddress[uEnd - 1] == '/' || sAddress[uEnd - 1] == '\\'))
	{
		uEnd--;
	}
	if(uEnd > 4 && strnicmp(sAddress + uEnd - 4, ".git", 4) == 0)
	{
		uEnd -= 4;
	}
	uint uStart = uEnd;
	while(uStart && sAddress[uStart - 1] != '/' && sAddress[uStart - 1] != '\\' && sAddress[uStart - 1] != ':')
	{
		uStart--;
	}
	if(uStart == uEnd || uEnd - uStart >= uSize)
	{
		return Fail("Say in which directory it should be: git clone <address> <directory>");
	}
	memcpy(sOut, sAddress + uStart, uEnd - uStart);
	sOut[uEnd - uStart] = '\0';
	return true;
}

static bool IsEmptyDirectory(const char *sPath)
{
	SYSFILEINFO Info;
	uint uPosition = 0;
	return FileSystem::ReadDirectory(sPath, &uPosition, &Info, 1) == 0;
}

//The address for the settings: without a password, and a path is complete.
static bool CleanAddress(const char *sAddress, char *sOut, uint uSize)
{
	if(!IsUrl(sAddress))
	{
		return FullPath(sAddress, sOut) || Fail("The path is too long: %s", sAddress);
	}
	URL Url;
	if(!ParseUrl(sAddress, &Url))
	{
		return false;
	}
	FormatUrl(&Url, sOut, uSize);
	return true;
}

//Everything after the empty repository was made.
static bool FillClone(Repository *pRepository, const char *sAddress, const char *sClean, const char *sBranch, uint uDepth, bool bQuiet)
{
	char sHead[REF_MAX_NAME], sLocal[REF_MAX_NAME + 32], sRule[REF_MAX_NAME * 2 + 64], sName[REF_MAX_NAME + 32];
	OBJECTID Id, Commit;
	FETCHOPTIONS Options;
	bool bTag = false;
	memset(&Id, 0, sizeof(Id));
	memset(&Options, 0, sizeof(Options));
	Options.bQuiet = bQuiet;
	Options.bNoNames = true;
	Options.uDepth = uDepth;
	Options.bAllTags = !uDepth;

	//The user and password of the address are only used now, and not saved.
	if(!pRepository->Config.Set("remote.origin.url", sAddress, false) || (!uDepth && !pRepository->Config.Set("remote.origin.fetch",
		"+refs/heads/*:refs/remotes/origin/*", false)))
	{
		return false;
	}
	sHead[0] = '\0';
	if(uDepth || sBranch)
	{
		//Which branch it is has to be known first.
		RefList Theirs;
		Transport *pTransport = OpenTransport(pRepository, sAddress);
		const bool bOk = pTransport && pTransport->Connect(false, &Theirs, sHead);
		delete pTransport;
		if(!bOk)
		{
			return false;
		}
		if(sBranch)
		{
			snprintf(sHead, sizeof(sHead), REF_HEADS "%s", sBranch);
			if(!Theirs.Find(sHead))
			{
				snprintf(sHead, sizeof(sHead), REF_TAGS "%s", sBranch);
				bTag = true;
			}
			if(!Theirs.Find(sHead))
			{
				return Fail("There is no branch or tag %s there.", sBranch);
			}
		}
		if(uDepth && !bTag && sHead[0])
		{
			snprintf(sRule, sizeof(sRule), "+%s:refs/remotes/origin/%s", sHead, sHead + sizeof(REF_HEADS) - 1);
			if(!pRepository->Config.Set("remote.origin.fetch", sRule, false))
			{
				return false;
			}
		}
		if(sHead[0] && Theirs.Count() && (uDepth || bTag))
		{
			Options.sBranch = sHead;
		}
	}
	char sTheirHead[REF_MAX_NAME];
	if(bTag && !uDepth)
	{
		//Everything, and then the tag is here too.
		Options.sBranch = NULL;
	}
	if(!FetchRemote(pRepository, "origin", &Options, &Id, sTheirHead) || !pRepository->Config.Set("remote.origin.url", sClean, false))
	{
		return false;
	}
	if(!sHead[0])
	{
		strcpy(sHead, sTheirHead);
	}
	else if(!pRepository->Refs.Read(sHead, &Id) && TrackingName(pRepository, "origin", sHead, sName))
	{
		pRepository->Refs.Read(sName, &Id);
	}

	if(IsZeroId(&Id))
	{
		RefList Branches;
		pRepository->Refs.List("refs/remotes/origin/", &Branches);
		if(Branches.Count() && strncmp(sHead, REF_HEADS, sizeof(REF_HEADS) - 1) == 0)
		{
			//Like a bare one that was made for "main", and got "master".
			Output::Print("Its HEAD is the branch %s, which it does not have. No files were written, \"git branch -r\" lists the branches and\n"
				"\"git switch <name>\" gets one.\n", sHead + sizeof(REF_HEADS) - 1);
		}
		else{
			Output::Print("This repository is empty.\n");
		}
		if(strncmp(sHead, REF_HEADS, sizeof(REF_HEADS) - 1) == 0)
		{
			return pRepository->Refs.WriteSymbolic("HEAD", sHead);
		}
		return true;
	}
	if(!pRepository->Peel(&Id, OBJECT_COMMIT, &Commit))
	{
		return false;
	}
	if(strncmp(sHead, REF_HEADS, sizeof(REF_HEADS) - 1) == 0)
	{
		const char *sShort = sHead + sizeof(REF_HEADS) - 1;
		snprintf(sLocal, sizeof(sLocal), "branch.%s.remote", sShort);
		snprintf(sName, sizeof(sName), "branch.%s.merge", sShort);
		if(!pRepository->Refs.Write(sHead, &Commit) || !pRepository->Refs.WriteSymbolic("HEAD", sHead) || !pRepository->Config.Set(sLocal, "origin", false)
			|| !pRepository->Config.Set(sName, sHead, false))
		{
			return false;
		}
	}
	else if(!pRepository->Refs.Write("ORIG_HEAD", &Commit) || !pRepository->Refs.Write("HEAD", &Commit))
	{
		return false;
	}
	OBJECTID Main;
	if(sTheirHead[0] && TrackingName(pRepository, "origin", sTheirHead, sName) && pRepository->Refs.Read(sName, &Main)
		&& !pRepository->Refs.WriteSymbolic("refs/remotes/origin/HEAD", sName))
	{
		return false;
	}

	char sPath[APPLICATION_MAX_PATH];
	GitIndex Index;
	FileList None, Files;
	if(!pRepository->GitPath("index", sPath) || !Index.Read(sPath) || !pRepository->ReadCommitFiles(&Commit, &Files))
	{
		return false;
	}
	WorkTree Work(pRepository, &Index);
	return Work.Checkout(&None, &Files, CHECKOUT_FORCE, bQuiet);
}

int CommandClone(Arguments *pArguments)
{
	char sPath[APPLICATION_MAX_PATH], sName[FILE_MAX_NAME], sClean[URL_MAX_PATH + URL_MAX_HOST + 32];
	const char *sBranch = pArguments->Value("-b", "--branch");
	const uint uDepth = pArguments->Number(NULL, "--depth", 0);
	const bool bQuiet = pArguments->Option("-q", "--quiet");
	if(!pArguments->Check(1, 2))
	{
		return COMMAND_FAILED;
	}
	const char *sAddress = (*pArguments)[0];
	if(!CleanAddress(sAddress, sClean, sizeof(sClean)) || (pArguments->Count() < 2 && !NameFromAddress(sAddress, sName, sizeof(sName))))
	{
		return COMMAND_FAILED;
	}
	if(!FullPath(pArguments->Count() > 1 ? (*pArguments)[1] : sName, sPath))
	{
		Fail("The path is too long.");
		return COMMAND_FAILED;
	}
	const bool bExists = FileExists(sPath);
	if(bExists && (!DirectoryExists(sPath) || !IsEmptyDirectory(sPath)))
	{
		Fail("%s exists already, and is not empty.", sPath);
		return COMMAND_FAILED;
	}
	Output::Print("Cloning into %s\n", sPath);
	Repository *pRepository = new Repository;
	const bool bOk = MakeDirectories(sPath) && Repository::Create(sPath, DEFAULT_BRANCH, false) && pRepository->Open(sPath)
		&& FillClone(pRepository, IsUrl(sAddress) ? sAddress : sClean, sClean, sBranch, uDepth, bQuiet);
	delete pRepository;		//It has files open.
	if(!bOk)
	{
		//Leaves nothing that was not there. Ctrl+C would also stop the deleting.
		char sReason[1024];
		snprintf(sReason, sizeof(sReason), "%s", FailText());
		const bool bKill = Keyboard::KillCommand(false);
		if(!FileSystem::DeleteTree(sPath))
		{
			Output::Print("%s could not be deleted.\n", sPath);
		}
		else if(bExists)
		{
			FileSystem::CreateDirectory(sPath);
		}
		Keyboard::KillCommand(bKill);
		Fail("%s", sReason);
		return COMMAND_FAILED;
	}
	return COMMAND_OK;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The remote of the current branch, or "origin".
static void DefaultRemote(Repository *pRepository, char *sOut)
{
	char sBranch[REF_MAX_NAME], sName[REF_MAX_NAME + 32];
	strcpy(sOut, "origin");
	if(pRepository->CurrentBranch(sBranch))
	{
		snprintf(sName, sizeof(sName), "branch.%s.remote", sBranch);
		snprintf(sOut, REF_MAX_NAME, "%s", pRepository->Config.Get(sName, "origin"));
	}
}

int CommandFetch(Arguments *pArguments)
{
	Repository Here;
	FETCHOPTIONS Options;
	char sRemote[REF_MAX_NAME];
	memset(&Options, 0, sizeof(Options));
	const uint uDepth = pArguments->Number(NULL, "--depth", 0);
	const bool bUnshallow = pArguments->Option(NULL, "--unshallow");
	Options.bPrune = pArguments->Option("-p", "--prune");
	Options.bAllTags = pArguments->Option("-t", "--tags");
	Options.bQuiet = pArguments->Option("-q", "--quiet");
	const bool bAll = pArguments->Option(NULL, "--all");
	if(!pArguments->Check(0, bAll ? 0 : 2) || !OpenHere(&Here, NULL))
	{
		return COMMAND_FAILED;
	}
	if(bUnshallow && !Here.ShallowCommits()->Count())
	{
		Fail("This repository has all commits already.");
		return COMMAND_FAILED;
	}
	Options.uDepth = bUnshallow ? UNSHALLOW : uDepth;
	Options.sBranch = (pArguments->Count() > 1) ? (*pArguments)[1] : NULL;
	Options.bPrune = Options.bPrune || Here.Config.GetBool("fetch.prune", false);
	if(!bAll)
	{
		OBJECTID Id;
		DefaultRemote(&Here, sRemote);
		if(!FetchRemote(&Here, pArguments->Count() ? (*pArguments)[0] : sRemote, &Options, &Id, NULL))
		{
			return COMMAND_FAILED;
		}
		return (!Options.sBranch || Here.Refs.Write("FETCH_HEAD", &Id)) ? COMMAND_OK : COMMAND_FAILED;
	}
	for(uint uValue = 0; uValue < Here.Config.Count(); uValue++)
	{
		const char *sName = Here.Config.NameAt(uValue);
		const uint uLength = strlen(sName);
		if(strncmp(sName, "remote.", 7) == 0 && uLength > 11 && strcmp(sName + uLength - 4, ".url") == 0 && uLength - 11 < sizeof(sRemote))
		{
			memcpy(sRemote, sName + 7, uLength - 11);
			sRemote[uLength - 11] = '\0';
			if(!FetchRemote(&Here, sRemote, &Options, NULL, NULL))
			{
				return COMMAND_FAILED;
			}
		}
	}
	return COMMAND_OK;
}

int CommandPull(Arguments *pArguments)
{
	Repository Here;
	GitIndex Index;
	FETCHOPTIONS Options;
	OBJECTID Theirs;
	char sRemote[REF_MAX_NAME], sBranch[REF_MAX_NAME], sMerge[REF_MAX_NAME], sTracking[REF_MAX_NAME], sMessage[REF_MAX_NAME * 2 + 64];
	memset(&Options, 0, sizeof(Options));
	const bool bOnlyForward = pArguments->Option(NULL, "--ff-only");
	const bool bNoCommit = pArguments->Option(NULL, "--no-commit");
	pArguments->Option(NULL, "--no-rebase");	//It never does that.
	Options.bPrune = pArguments->Option("-p", "--prune");
	Options.bQuiet = pArguments->Option("-q", "--quiet");
	if(!pArguments->Check(0, 2) || !OpenHere(&Here, &Index))
	{
		return COMMAND_FAILED;
	}
	const bool bBranch = Here.CurrentBranch(sBranch);
	const bool bUpstream = bBranch && FindUpstream(&Here, sBranch, sRemote, sMerge, sTracking);
	if(pArguments->Count() < 2 && !bUpstream)
	{
		Fail("Git does not know what to pull for this branch. Say it once, like \"git branch -u origin/%s\", or each time: git pull origin %s",
			bBranch ? sBranch : DEFAULT_BRANCH, bBranch ? sBranch : DEFAULT_BRANCH);
		return COMMAND_FAILED;
	}
	if(pArguments->Count())
	{
		snprintf(sRemote, sizeof(sRemote), "%s", (*pArguments)[0]);
	}
	if(pArguments->Count() > 1)
	{
		snprintf(sMerge, sizeof(sMerge), "%s", (*pArguments)[1]);
		Options.sBranch = sMerge;
	}
	if(!FetchRemote(&Here, sRemote, &Options, &Theirs, NULL))
	{
		return COMMAND_FAILED;
	}
	if(!Options.sBranch && !Here.Refs.Read(sTracking, &Theirs))
	{
		Fail("There is no branch %s in %s anymore.", sMerge, sRemote);
		return COMMAND_FAILED;
	}
	if(!Here.Peel(&Theirs, OBJECT_COMMIT, &Theirs))
	{
		return COMMAND_FAILED;
	}
	const char *sShort = strncmp(sMerge, REF_HEADS, sizeof(REF_HEADS) - 1) == 0 ? sMerge + sizeof(REF_HEADS) - 1 : sMerge;
	snprintf(sMessage, sizeof(sMessage), "Merge branch '%s' of %s", sShort, sRemote);
	const uint uResult = MergeCommit(&Here, &Theirs, sShort, sMessage, bOnlyForward, !bNoCommit);
	return (uResult == MERGE_DONE) ? COMMAND_OK : (uResult == MERGE_CONFLICT) ? COMMAND_NO : COMMAND_FAILED;
}

int CommandPush(Arguments *pArguments)
{
	Repository Here;
	PUSHOPTIONS Options;
	TextList What;
	char sRemote[REF_MAX_NAME], sBranch[REF_MAX_NAME], sTheirRemote[REF_MAX_NAME], sMerge[REF_MAX_NAME], sTracking[REF_MAX_NAME];
	memset(&Options, 0, sizeof(Options));
	Options.bForce = pArguments->Option("-f", "--force");
	Options.bTags = pArguments->Option(NULL, "--tags");
	Options.bUpstream = pArguments->Option("-u", "--set-upstream");
	Options.bQuiet = pArguments->Option("-q", "--quiet");
	const bool bDelete = pArguments->Option("-d", "--delete");
	if(!pArguments->Check(bDelete ? 2 : 0, 1000) || !OpenHere(&Here, NULL))
	{
		return COMMAND_FAILED;
	}
	DefaultRemote(&Here, sRemote);
	for(uint uIndex = 1; uIndex < pArguments->Count(); uIndex++)
	{
		char sWhat[REF_MAX_NAME * 2];
		snprintf(sWhat, sizeof(sWhat), "%s%s", bDelete ? ":" : "", (*pArguments)[uIndex]);
		What.Add(sWhat);
	}
	if(!What.Count() && !Options.bTags)
	{
		if(!Here.CurrentBranch(sBranch))
		{
			Fail("No branch is checked out. Say what to push: git push origin HEAD:branch");
			return COMMAND_FAILED;
		}
		//A branch that is called differently there: better ask than make a new one.
		if(FindUpstream(&Here, sBranch, sTheirRemote, sMerge, sTracking) && strcmp(sMerge + (strncmp(sMerge, REF_HEADS, 11) == 0 ? 11 : 0), sBranch) != 0
			&& (!pArguments->Count() || strcmp((*pArguments)[0], sTheirRemote) == 0))
		{
			Fail("This branch is called %s there. Say what to push: git push %s %s:%s", sMerge, sTheirRemote, sBranch, sMerge);
			return COMMAND_FAILED;
		}
		What.Add(sBranch);
	}
	return PushRemote(&Here, pArguments->Count() ? (*pArguments)[0] : sRemote, &What, &Options) ? COMMAND_OK : COMMAND_FAILED;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int CommandLsRemote(Arguments *pArguments)
{
	Repository Here;
	RefList Refs;
	char sHead[REF_MAX_NAME], sRemote[REF_MAX_NAME], sSetting[REF_MAX_NAME + 32], sId[ID_TEXT_SIZE];
	if(!pArguments->Check(0, 1))
	{
		return COMMAND_FAILED;
	}
	//With an address it also works outside of a repository.
	const bool bHere = Here.Find();
	if(!bHere)
	{
		if(!pArguments->Count())
		{
			return COMMAND_FAILED;
		}
		Here.Config.Load("");
	}
	DefaultRemote(&Here, sRemote);
	const char *sAddress = pArguments->Count() ? (*pArguments)[0] : sRemote;
	snprintf(sSetting, sizeof(sSetting), "remote.%s.url", sAddress);
	Transport *pTransport = OpenTransport(&Here, Here.Config.Get(sSetting, sAddress));
	const bool bOk = pTransport && pTransport->Connect(false, &Refs, sHead);
	delete pTransport;
	Output::StartPager();
	for(uint uRef = 0; bOk && uRef < Refs.Count(); uRef++)
	{
		Output::Print("%s  ", FormatId(&Refs[uRef].Id, sId));
		Output::PrintText(Refs[uRef].sName);
		Output::Print("\n");
	}
	return bOk ? COMMAND_OK : COMMAND_FAILED;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static int ListRemotes(Repository *pRepository, bool bAddress)
{
	for(uint uValue = 0; uValue < pRepository->Config.Count(); uValue++)
	{
		const char *sName = pRepository->Config.NameAt(uValue);
		const uint uLength = strlen(sName);
		if(strncmp(sName, "remote.", 7) == 0 && uLength > 11 && strcmp(sName + uLength - 4, ".url") == 0)
		{
			Output::PrintText(sName + 7, uLength - 11);
			if(bAddress)
			{
				Output::Print("  ");
				Output::PrintText(pRepository->Config.ValueAt(uValue));
			}
			Output::Print("\n");
		}
	}
	return COMMAND_OK;
}

//Deletes the settings and our copies of its branches.
static bool RemoveRemote(Repository *pRepository, const char *sRemote)
{
	char sText[REF_MAX_NAME + 32];
	RefList Refs, None;
	TextList Removed, Settings;
	snprintf(sText, sizeof(sText), REF_REMOTES "%s/", sRemote);
	pRepository->Refs.List(sText, &Refs);
	for(uint uRef = 0; uRef < Refs.Count(); uRef++)
	{
		Removed.Add(Refs[uRef].sName);
	}
	for(uint uValue = 0; uValue < pRepository->Config.Count(); uValue++)
	{
		const char *sName = pRepository->Config.NameAt(uValue);
		const uint uLength = strlen(sName);
		if(strncmp(sName, "branch.", 7) == 0 && uLength > 7 && strcmp(sName + uLength - 7, ".remote") == 0
			&& strcmp(pRepository->Config.ValueAt(uValue), sRemote) == 0)
		{
			char *sSection = CopyOf(sName, uLength - 7);
			Settings.Add(sSection);
			free(sSection);
		}
	}
	snprintf(sText, sizeof(sText), "remote.%s", sRemote);
	Settings.Add(sText);
	for(uint uSection = 0; uSection < Settings.Count(); uSection++)
	{
		if(!pRepository->Config.RemoveSection(Settings[uSection]))
		{
			return false;
		}
	}
	return pRepository->Refs.Update(&None, &Removed);
}

int CommandRemote(Arguments *pArguments)
{
	Repository Here;
	char sName[REF_MAX_NAME + 32], sClean[URL_MAX_PATH + URL_MAX_HOST + 32], sRule[REF_MAX_NAME + 64];
	const bool bAddress = pArguments->Option("-v", "--verbose");
	if(!pArguments->Check(0, 3) || !OpenHere(&Here, NULL))
	{
		return COMMAND_FAILED;
	}
	if(!pArguments->Count())
	{
		return ListRemotes(&Here, bAddress);
	}
	const char *sWhat = (*pArguments)[0];
	const char *sRemote = (pArguments->Count() > 1) ? (*pArguments)[1] : "";
	const char *sAddress = (pArguments->Count() > 2) ? (*pArguments)[2] : "";
	snprintf(sName, sizeof(sName), "remote.%s.url", sRemote);
	const char *sOld = sRemote[0] ? Here.Config.Get(sName, NULL) : NULL;
	const bool bAdd = strcmp(sWhat, "add") == 0;
	if(!sRemote[0] || (!sAddress[0] && (bAdd || strcmp(sWhat, "set-url") == 0)))
	{
		Fail("It is: git remote add <name> <address>, set-url <name> <address>, get-url <name>, or remove <name>");
		return COMMAND_FAILED;
	}
	if(bAdd ? (sOld != NULL) : (sOld == NULL))
	{
		Fail(bAdd ? "There is a remote %s already." : "There is no remote %s.", sRemote);
		return COMMAND_FAILED;
	}
	bool bOk = false;
	if(bAdd || strcmp(sWhat, "set-url") == 0)
	{
		bOk = (RefStore::IsValidName(sRemote) || Fail("This is not a valid name: %s", sRemote)) && CleanAddress(sAddress, sClean, sizeof(sClean))
			&& Here.Config.Set(sName, sClean, false);
		if(bOk && bAdd)
		{
			snprintf(sName, sizeof(sName), "remote.%s.fetch", sRemote);
			snprintf(sRule, sizeof(sRule), "+refs/heads/*:refs/remotes/%s/*", sRemote);
			bOk = Here.Config.Set(sName, sRule, false);
		}
	}
	else if(strcmp(sWhat, "get-url") == 0)
	{
		Output::PrintText(sOld);
		Output::Print("\n");
		bOk = true;
	}
	else if(strcmp(sWhat, "remove") == 0 || strcmp(sWhat, "rm") == 0)
	{
		bOk = RemoveRemote(&Here, sRemote);
	}
	else{
		Fail("git remote has no %s.", sWhat);
	}
	return bOk ? COMMAND_OK : COMMAND_FAILED;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int CommandConfig(Arguments *pArguments)
{
	Repository Here;
	const bool bForAll = pArguments->Option(NULL, "--global");
	const bool bList = pArguments->Option("-l", "--list");
	const bool bRemove = pArguments->Option(NULL, "--unset");
	pArguments->Option(NULL, "--local");
	pArguments->Option(NULL, "--get");
	if(!pArguments->Check(bList ? 0 : 1, bList ? 0 : bRemove ? 1 : 2))
	{
		return COMMAND_FAILED;
	}
	if(bForAll || !Here.Find())
	{
		Here.Config.Load("");		//Outside of a repository there are only the settings for all.
	}
	if(bList)
	{
		for(uint uValue = 0; uValue < Here.Config.Count(); uValue++)
		{
			Output::PrintText(Here.Config.NameAt(uValue));
			Output::Print("=");
			Output::PrintText(Here.Config.ValueAt(uValue));
			Output::Print("\n");
		}
		return COMMAND_OK;
	}
	if(bRemove || pArguments->Count() > 1)
	{
		return Here.Config.Set((*pArguments)[0], bRemove ? NULL : (*pArguments)[1], bForAll) ? COMMAND_OK : COMMAND_FAILED;
	}
	const char *sValue = Here.Config.Get((*pArguments)[0], NULL);
	if(!sValue)
	{
		Fail("There is no setting %s.", (*pArguments)[0]);
		return COMMAND_FAILED;
	}
	Output::PrintText(sValue);
	Output::Print("\n");
	return COMMAND_OK;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
