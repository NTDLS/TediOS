////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_HISTORYCOMMANDS_CPP_
#define _GIT_HISTORYCOMMANDS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Commands that make a commit or look at them: commit, log, show, diff, rev-parse and cat-file.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Commands.h"
#include "PatchPrinter.h"
#include "Diff.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define NO_LIMIT		0xFFFFFFFFu
#define BIT_WANTED		1
#define BIT_KNOWN		2

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//"Thu Dec 24 13:37:00 2026 +0100", from seconds since 1970 in UTC and the time zone of who made it.
static void FormatDate(uint uTime, const char *sZone, char *sOut, uint uSize)
{
	static const char *const sDays[] = { "Thu", "Fri", "Sat", "Sun", "Mon", "Tue", "Wed" };
	static const char *const sMonths[] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
	static const byte uDaysOf[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
	long long iTime = uTime;
	if(strlen(sZone) == 5)
	{
		const int iMinutes = ((sZone[1] - '0') * 10 + sZone[2] - '0') * 60 + (sZone[3] - '0') * 10 + sZone[4] - '0';
		iTime += (sZone[0] == '-' ? -iMinutes : iMinutes) * 60;
	}
	iTime = (iTime < 0) ? 0 : iTime;
	uint uDay = (uint)(iTime / 86400);
	const uint uSecond = (uint)(iTime % 86400);
	const char *sDay = sDays[uDay % 7];
	uint uYear = 1970;
	uint uMonth = 0;
	while(true)
	{
		const uint uInYear = (uYear % 4 == 0 && (uYear % 100 != 0 || uYear % 400 == 0)) ? 366 : 365;
		if(uDay < uInYear)
		{
			while(true)
			{
				const uint uInMonth = uDaysOf[uMonth] + ((uMonth == 1 && uInYear == 366) ? 1u : 0u);
				if(uDay < uInMonth)
				{
					break;
				}
				uDay -= uInMonth;
				uMonth++;
			}
			break;
		}
		uDay -= uInYear;
		uYear++;
	}
	snprintf(sOut, uSize, "%s %s %u %02u:%02u:%02u %u %s", sDay, sMonths[uMonth], uDay + 1, uSecond / 3600, uSecond / 60 % 60, uSecond % 60, uYear, sZone);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Lines that start with "#" go away, also spaces at the end of lines and empty lines around the text.
static void CleanMessage(ByteBuffer *pMessage, bool bComments)
{
	ByteBuffer Clean;
	uint uEmpty = 0;
	for(const char *sLine = pMessage->Text(); *sLine; )
	{
		uint uLength = 0;
		while(sLine[uLength] && sLine[uLength] != '\n')
		{
			uLength++;
		}
		uint uKeep = uLength;
		while(uKeep && (sLine[uKeep - 1] == ' ' || sLine[uKeep - 1] == '\t' || sLine[uKeep - 1] == '\r'))
		{
			uKeep--;
		}
		if(!bComments || *sLine != '#')
		{
			if(!uKeep)
			{
				uEmpty++;
			}
			else{
				if(Clean.Size() && uEmpty)
				{
					Clean.AddByte('\n');
				}
				uEmpty = 0;
				Clean.Add(sLine, uKeep);
				Clean.AddByte('\n');
			}
		}
		sLine += uLength + (sLine[uLength] ? 1 : 0);
	}
	pMessage->Swap(&Clean);
}

//Lets the user write the message in an editor: that of core.editor, or the one of TediOS.
static bool EditMessage(Repository *pRepository, ByteBuffer *pMessage)
{
	static const char sHelp[] = "\n# Write what this commit changes, save the file and close the editor.\n# Lines that start with # are left out."
		" Without any text there is no commit.\n";
	char sPath[APPLICATION_MAX_PATH], sName[APPLICATION_MAX_PATH], sEditor[APPLICATION_MAX_PATH], sArguments[APPLICATION_MAX_PATH + 8];
	const char *sWanted = pRepository->Config.Get("core.editor", "edit");
	ByteBuffer Text;
	int iExit = 0;
	Text.AddText(pMessage->Text());
	Text.AddText(sHelp);
	if(!pRepository->GitPath("COMMIT_EDITMSG", sPath) || !SaveFile(sPath, Text.Data(), Text.Size()))
	{
		return false;
	}
	if(!NextArgument(&sWanted, sName, sizeof(sName)) || !FindInstalledApplication(sName, sEditor))
	{
		return Fail("There is no editor %s. Use -m \"text\" for the message, or git config --global core.editor <application>.", sName);
	}
	while(*sWanted == ' ')
	{
		sWanted++;
	}
	if((uint)snprintf(sArguments, sizeof(sArguments), "%s%s\"%s\"", sWanted, *sWanted ? " " : "", sPath) >= sizeof(sArguments))
	{
		return Fail("The path is too long.");
	}
	const uint uResult = RunApplication(sEditor, sArguments, &iExit);
	if(uResult != PROCESS_EXITED)
	{
		return Fail("The editor %s %s.", sEditor, StartErrorText(uResult));
	}
	if(!ReadFile(sPath, &Text))
	{
		return false;
	}
	pMessage->Swap(&Text);
	return true;
}

int CommandCommit(Arguments *pArguments)
{
	Repository Here;
	GitIndex Index;
	ByteBuffer Message, Identity;
	PodList<OBJECTID> Parents;
	FileList Old;
	OBJECTID Head, Theirs, Tree, New;
	Commit Last;
	char sPath[APPLICATION_MAX_PATH], sBranch[REF_MAX_NAME], sId[ID_TEXT_SIZE], sSubject[128];
	const char *sPart;
	bool bMessage = false;
	while((sPart = pArguments->Value("-am", NULL)) != NULL || (sPart = pArguments->Value("-m", "--message")) != NULL)
	{
		//Each -m is a paragraph.
		Message.AddText(bMessage ? "\n\n" : "");
		Message.AddText(sPart);
		bMessage = true;
	}
	const bool bAll = pArguments->WasUsed("-am") || pArguments->Option("-a", "--all");
	const bool bAmend = pArguments->Option(NULL, "--amend");
	const bool bEmpty = pArguments->Option(NULL, "--allow-empty");
	const bool bKeep = pArguments->Option(NULL, "--no-edit");
	const bool bQuiet = pArguments->Option("-q", "--quiet");
	if(!pArguments->Check(0, 0) || !OpenHere(&Here, &Index) || !Here.GetIdentity(&Identity))
	{
		return COMMAND_FAILED;
	}
	const bool bHead = Here.Head(&Head);
	const bool bMerging = IsMerging(&Here, &Theirs);
	if(bHead && (!Last.Load(&Here.Objects, &Head) || !Here.ReadCommitFiles(&Head, &Old)))
	{
		return COMMAND_FAILED;
	}
	if(bAmend && (!bHead || bMerging))
	{
		Fail(bMerging ? "A merge can not change the last commit." : "There is no commit to change yet.");
		return COMMAND_FAILED;
	}
	if(bAll && !Index.HasConflicts() && !AddChanges(&Here, &Index, NULL, false))
	{
		return COMMAND_FAILED;
	}
	for(uint uEntry = 0; uEntry < Index.Count(); uEntry++)
	{
		if(Index[uEntry].uStage)
		{
			Fail("%s has a conflict. Edit it, and then use \"git add\".", Index[uEntry].sPath);
			return COMMAND_FAILED;
		}
	}
	if(!bEmpty && !bAmend && !bMerging && !HasChanges(&Old, &Index, NULL))
	{
		Index.WriteIfChanged();
		Fail("Nothing was added for this commit. Use \"git add <file>\", or \"git commit -a\" for all changes.");
		return COMMAND_FAILED;
	}
	if(!Here.WriteTree(&Index, &Tree) || !Index.WriteIfChanged())
	{
		return COMMAND_FAILED;
	}

	if(!bMessage)
	{
		if(bAmend)
		{
			Message.AddText(Last.Message());
		}
		else if(bMerging && Here.GitPath("MERGE_MSG", sPath) && FileExists(sPath) && !ReadFile(sPath, &Message))
		{
			return COMMAND_FAILED;
		}
		//A merge has its message already.
		if(!bKeep && !(bMerging && Message.Size()) && !EditMessage(&Here, &Message))
		{
			return COMMAND_FAILED;
		}
	}
	CleanMessage(&Message, !bMessage && !bKeep);
	if(!Message.Size())
	{
		Fail("There is no commit without a message.");
		return COMMAND_FAILED;
	}
	if(bAmend)
	{
		for(uint uParent = 0; uParent < Last.Parents.Count(); uParent++)
		{
			Parents.Add(Last.Parents[uParent]);
		}
	}
	else if(bHead)
	{
		Parents.Add(Head);
	}
	if(bMerging)
	{
		Parents.Add(Theirs);
	}
	if(!Here.WriteCommit(&Tree, &Parents, Message.Text(), bAmend ? &Last : NULL, &New) || (bAmend && !Here.Refs.Write("ORIG_HEAD", &Head))
		|| !Here.MoveHead(&New) || !ForgetMerge(&Here))
	{
		return COMMAND_FAILED;
	}
	if(!bQuiet)
	{
		Commit Now;
		if(!Now.Load(&Here.Objects, &New))
		{
			return COMMAND_FAILED;
		}
		Now.GetSubject(sSubject, sizeof(sSubject));
		Output::Print("[%s%s %s] ", Here.CurrentBranch(sBranch) ? sBranch : "no branch", bHead ? "" : ", first commit", FormatShortId(&New, sId));
		Output::PrintText(sSubject);
		Output::Print("\n");
		if(bAmend)
		{
			Old.Clear();
			if(Last.Parents.Count() && !Here.IsShallow(&Head) && !Here.ReadCommitFiles(&Last.Parents[0], &Old))
			{
				return COMMAND_FAILED;
			}
		}
		PrintChangeSummary(&Here, &Old, &Index);
	}
	return COMMAND_OK;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Log_Options {
	bool bOneLine;
	uint uStyle;			//CHANGES_*, 0 for only the message.
	PathFilter *pFilter;
	RefList Refs;			//The names that are displayed after a commit.
	char sBranch[REF_MAX_NAME];
	OBJECTID Head;
	bool bHead;
} LOGOPTIONS;

static void ReadLogOptions(Arguments *pArguments, LOGOPTIONS *pOut)
{
	pOut->bOneLine = pArguments->Option(NULL, "--oneline");
	pOut->uStyle = pArguments->Option(NULL, "--stat") ? CHANGES_STAT : 0;
	pOut->uStyle |= pArguments->Option(NULL, "--name-only") ? CHANGES_NAMES : 0;
	pOut->uStyle |= pArguments->Option(NULL, "--name-status") ? CHANGES_STATUS : 0;
	pOut->uStyle |= pArguments->Option("-p", "--patch") ? CHANGES_PATCH : 0;
	pOut->pFilter = NULL;
	pOut->sBranch[0] = '\0';
	pOut->bHead = false;
}

static void ReadLogRefs(Repository *pRepository, LOGOPTIONS *pOut)
{
	RefList Refs;
	OBJECTID Id;
	pRepository->CurrentBranch(pOut->sBranch);
	pOut->bHead = pRepository->Head(&pOut->Head);
	pRepository->Refs.List("refs/", &Refs);
	for(uint uRef = 0; uRef < Refs.Count(); uRef++)
	{
		if(pRepository->Objects.Has(&Refs[uRef].Id) && pRepository->Peel(&Refs[uRef].Id, OBJECT_NONE, &Id))
		{
			pOut->Refs.Add(Refs[uRef].sName, &Id);
		}
	}
}

//"(HEAD -> main, origin/main, tag: v1.0)"
static void PrintNames(const LOGOPTIONS *pOptions, const OBJECTID *pId)
{
	uint uCount = 0;
	const bool bHead = pOptions->bHead && SameId(&pOptions->Head, pId);
	Output::SetColor(LIGHTCYAN);
	if(bHead)
	{
		Output::Print(" (HEAD%s", pOptions->sBranch[0] ? " -> " : "");
		Output::PrintText(pOptions->sBranch);
		uCount++;
	}
	for(uint uRef = 0; uRef < pOptions->Refs.Count(); uRef++)
	{
		const char *sName = pOptions->Refs[uRef].sName;
		if(!SameId(&pOptions->Refs[uRef].Id, pId))
		{
			continue;
		}
		const char *sKind = "";
		if(strncmp(sName, REF_HEADS, sizeof(REF_HEADS) - 1) == 0)
		{
			sName += sizeof(REF_HEADS) - 1;
			if(bHead && strcmp(sName, pOptions->sBranch) == 0)
			{
				continue;
			}
		}
		else if(strncmp(sName, REF_TAGS, sizeof(REF_TAGS) - 1) == 0)
		{
			sName += sizeof(REF_TAGS) - 1;
			sKind = "tag: ";
		}
		else if(strncmp(sName, REF_REMOTES, sizeof(REF_REMOTES) - 1) == 0)
		{
			sName += sizeof(REF_REMOTES) - 1;
		}
		Output::Print("%s%s", uCount++ ? ", " : " (", sKind);
		Output::PrintText(sName);
	}
	Output::Print(uCount ? ")" : "");
	Output::SetColor(BLACK);
}

//The message with four spaces in front of each line.
static void PrintMessage(const char *sText)
{
	while(*sText && !Output::Stopped())
	{
		uint uLength = 0;
		while(sText[uLength] && sText[uLength] != '\n')
		{
			uLength++;
		}
		const char *sNext = sText + uLength + (sText[uLength] ? 1 : 0);
		if(!uLength && !*sNext)
		{
			break;
		}
		Output::Print(uLength ? "    " : "");
		Output::PrintText(sText, uLength);
		Output::Print("\n");
		sText = sNext;
	}
}

static bool PrintCommit(Repository *pRepository, const Commit *pCommit, const LOGOPTIONS *pOptions, const FileList *pOld, const FileList *pNew)
{
	char sId[ID_TEXT_SIZE], sParent[ID_TEXT_SIZE], sPerson[512], sZone[8], sDate[64];
	uint uTime;
	Output::SetColor(YELLOW);
	if(pOptions->bOneLine)
	{
		Output::Print("%s", FormatShortId(&pCommit->Id, sId));
		PrintNames(pOptions, &pCommit->Id);
		pCommit->GetSubject(sPerson, sizeof(sPerson));
		Output::Print(" ");
		Output::PrintText(sPerson);
		Output::Print("\n");
	}
	else{
		Output::Print("commit %s", FormatId(&pCommit->Id, sId));
		PrintNames(pOptions, &pCommit->Id);
		if(pCommit->Parents.Count() > 1)
		{
			Output::Print("\nMerge:");
			for(uint uParent = 0; uParent < pCommit->Parents.Count(); uParent++)
			{
				Output::Print(" %s", FormatShortId(&pCommit->Parents[uParent], sParent));
			}
		}
		pCommit->GetPerson("author", sPerson, sizeof(sPerson), &uTime, sZone);
		FormatDate(uTime, sZone, sDate, sizeof(sDate));
		Output::Print("\nAuthor: ");
		Output::PrintText(sPerson);
		Output::Print("\nDate:   %s\n\n", sDate);
		PrintMessage(pCommit->Message());
	}
	if(!pOptions->uStyle || !pOld)
	{
		return true;
	}
	Output::Print(pOptions->bOneLine ? "" : "\n");
	CHANGEVIEW View;
	View.uStyle = pOptions->uStyle;
	View.pFilter = pOptions->pFilter;
	View.bWorkTree = false;
	return PrintChanges(pRepository, pOld, pNew, &View, NULL);
}

//The files of a commit, and those before it. The first one has none before it, and one after which --depth cut has all its files as new.
static bool ReadBothFiles(Repository *pRepository, const Commit *pCommit, FileList *pOld, FileList *pNew)
{
	pOld->Clear();
	return pRepository->ReadTree(&pCommit->Tree, pNew)
		&& (!pCommit->Parents.Count() || pRepository->IsShallow(&pCommit->Id) || pRepository->ReadCommitFiles(&pCommit->Parents[0], pOld));
}

//A start of the log, or "a..b": b without what a has.
static bool AddRange(Repository *pRepository, const char *sText, History *pWalk, bool *pLimited)
{
	OBJECTID From, To;
	const int iDots = InStr("..", sText);
	if(iDots < 0)
	{
		const bool bNot = (*sText == '^');
		if(!pRepository->ResolveCommit(sText + (bNot ? 1 : 0), &To))
		{
			return false;
		}
		*pLimited = *pLimited || bNot;
		pWalk->Add(&To, bNot ? BIT_KNOWN : BIT_WANTED);
		return !pWalk->Failed();
	}
	char *sFrom = CopyOf(sText, (uint)iDots);
	const char *sTo = sText + iDots + 2;
	const bool bOk = pRepository->ResolveCommit(*sFrom ? sFrom : "HEAD", &From) && pRepository->ResolveCommit(*sTo ? sTo : "HEAD", &To);
	free(sFrom);
	if(!bOk)
	{
		return false;
	}
	pWalk->Add(&From, BIT_KNOWN);
	pWalk->Add(&To, BIT_WANTED);
	*pLimited = true;
	return !pWalk->Failed();
}

int CommandLog(Arguments *pArguments)
{
	Repository Here;
	LOGOPTIONS Options;
	PathFilter Filter;
	OBJECTID Id;
	uint uBits;
	ReadLogOptions(pArguments, &Options);
	const char *sNumber = pArguments->Dashed();
	const uint uMost = pArguments->Number("-n", "--max-count", sNumber ? ParseNumber(sNumber, NO_LIMIT) : NO_LIMIT);
	const bool bAll = pArguments->Option(NULL, "--all");
	if(!pArguments->Check(0, 1000) || !OpenHere(&Here, NULL))
	{
		return COMMAND_FAILED;
	}
	ReadLogRefs(&Here, &Options);
	History Walk(&Here);
	bool bLimited = false;
	uint uStart = 0;
	//Words are commits as long as they are some, and then files.
	while(uStart < pArguments->Count() && AddRange(&Here, (*pArguments)[uStart], &Walk, &bLimited))
	{
		uStart++;
	}
	if(uStart < pArguments->Count())
	{
		char sPath[APPLICATION_MAX_PATH];
		if(Walk.Failed() || pArguments->HasDashes() || !FullPath((*pArguments)[uStart], sPath) || !FileExists(sPath))
		{
			return COMMAND_FAILED;		//AddRange() said why.
		}
	}
	if(!AddPaths(&Here, pArguments, uStart, &Filter))
	{
		return COMMAND_FAILED;
	}
	Options.pFilter = Filter.Count() ? &Filter : NULL;
	for(uint uRef = 0; bAll && uRef < Options.Refs.Count(); uRef++)
	{
		if(Here.Peel(&Options.Refs[uRef].Id, OBJECT_COMMIT, &Id))
		{
			Walk.Add(&Id, BIT_WANTED);
		}
	}
	if(!uStart || bAll)
	{
		if(!Options.bHead)
		{
			Fail("There are no commits yet.");
			return COMMAND_FAILED;
		}
		Walk.Add(&Options.Head, BIT_WANTED);
	}

	//For a range all commits have to be known before the first one is displayed: it can turn out later that the other side has it.
	IdTable Known;
	PodList<OBJECTID> List;
	while(bLimited && Walk.Next(&Id, &uBits, BIT_KNOWN))
	{
		if(uBits & BIT_KNOWN)
		{
			Known.Add(&Id);
		}
		else{
			List.Add(Id);
		}
	}
	Output::StartPager();
	uint uShown = 0;
	uint uNext = 0;
	while(uShown < uMost && !Output::Stopped())
	{
		if(bLimited)
		{
			if(uNext >= List.Count())
			{
				break;
			}
			Id = List[uNext++];
			if(Known.Has(&Id))
			{
				continue;
			}
		}
		else if(!Walk.Next(&Id, &uBits))
		{
			break;
		}
		Commit Now;
		if(!Now.Load(&Here.Objects, &Id))
		{
			return COMMAND_FAILED;
		}
		//The changes of a merge are those of its commits, so they are not displayed again.
		FileList Old, New;
		const bool bFiles = (Options.uStyle || Options.pFilter) && (Now.Parents.Count() < 2 || Here.IsShallow(&Id));
		if(bFiles && !ReadBothFiles(&Here, &Now, &Old, &New))
		{
			return COMMAND_FAILED;
		}
		if(Options.pFilter && (!bFiles || !HasChanges(&Old, &New, Options.pFilter)))
		{
			continue;
		}
		if(uShown++ && !Options.bOneLine)
		{
			Output::Print("\n");
		}
		if(!PrintCommit(&Here, &Now, &Options, bFiles ? &Old : NULL, bFiles ? &New : NULL))
		{
			return COMMAND_FAILED;
		}
	}
	return (Walk.Failed() && !Output::Stopped()) ? COMMAND_FAILED : COMMAND_OK;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool ShowObject(Repository *pRepository, LOGOPTIONS *pOptions, const OBJECTID *pId)
{
	ByteBuffer Data;
	uint uType;
	OBJECTID Id = *pId;
	if(!pRepository->Objects.Read(&Id, OBJECT_NONE, &Data, &uType))
	{
		return false;
	}
	if(uType == OBJECT_BLOB)
	{
		if(IsBinary(&Data))
		{
			return Fail("This is no text, but a file with %u bytes.", (uint)Data.Size());
		}
		Output::PrintText(Data.Text(), (uint)Data.Size());
		if(Data.Size() && Data.Text()[Data.Size() - 1] != '\n')
		{
			Output::Print("\n");
		}
		return true;
	}
	if(uType == OBJECT_TREE)
	{
		size_t uPosition = 0;
		uint uMode;
		const char *sName;
		OBJECTID Entry;
		while(uPosition < Data.Size() && !Output::Stopped())
		{
			if(!NextTreeEntry(&Data, &uPosition, &uMode, &sName, &Entry))
			{
				return false;
			}
			Output::PrintText(sName);
			Output::Print(IsTree(uMode) ? "/\n" : "\n");
		}
		return true;
	}
	if(uType == OBJECT_TAG)
	{
		Output::SetColor(YELLOW);
		Output::Print("tag\n");
		Output::SetColor(BLACK);
		Output::PrintText(Data.Text(), (uint)Data.Size());
		Output::Print("\n");
		return pRepository->Peel(&Id, OBJECT_NONE, &Id) && ShowObject(pRepository, pOptions, &Id);
	}
	Commit Here;
	FileList Old, New;
	if(!Here.Load(&pRepository->Objects, &Id) || !ReadBothFiles(pRepository, &Here, &Old, &New))
	{
		return false;
	}
	return PrintCommit(pRepository, &Here, pOptions, &Old, &New);
}

//"HEAD:Source/Main.cpp" is a file of a commit. ":Source/Main.cpp" is the one in the index.
static bool ResolveObject(Repository *pRepository, const char *sText, OBJECTID *pOut)
{
	const int iColon = IndexOf(sText, ':');
	uint uMode;
	if(iColon < 0)
	{
		return pRepository->Resolve(sText, pOut);
	}
	const char *sName = sText + iColon + 1;
	if(!iColon)
	{
		GitIndex Index;
		char sPath[APPLICATION_MAX_PATH];
		if(!pRepository->GitPath("index", sPath) || !Index.Read(sPath))
		{
			return false;
		}
		const int iEntry = Index.Find(sName);
		if(iEntry < 0)
		{
			return Fail("There is no %s in the index.", sName);
		}
		*pOut = Index[iEntry].Id;
		return true;
	}
	char *sCommit = CopyOf(sText, (uint)iColon);
	OBJECTID Tree;
	const bool bOk = pRepository->Resolve(sCommit, &Tree) && pRepository->Peel(&Tree, OBJECT_TREE, &Tree);
	free(sCommit);
	return bOk && (pRepository->FindInTree(&Tree, sName, &uMode, pOut) || Fail("There is no file %s in this commit.", sName));
}

int CommandShow(Arguments *pArguments)
{
	Repository Here;
	LOGOPTIONS Options;
	PathFilter Filter;
	OBJECTID Id;
	ReadLogOptions(pArguments, &Options);
	const bool bNoPatch = pArguments->Option("-s", "--no-patch");
	Options.uStyle = (Options.uStyle || bNoPatch) ? Options.uStyle : CHANGES_PATCH;
	if(!pArguments->Check(0, 1000) || !OpenHere(&Here, NULL))
	{
		return COMMAND_FAILED;
	}
	ReadLogRefs(&Here, &Options);
	if(!AddPaths(&Here, pArguments, pArguments->Count(), &Filter))
	{
		return COMMAND_FAILED;
	}
	Options.pFilter = Filter.Count() ? &Filter : NULL;
	Output::StartPager();
	for(uint uIndex = 0; uIndex < (pArguments->Count() ? pArguments->Count() : 1); uIndex++)
	{
		if(!ResolveObject(&Here, pArguments->Count() ? (*pArguments)[uIndex] : "HEAD", &Id) || !ShowObject(&Here, &Options, &Id))
		{
			return COMMAND_FAILED;
		}
	}
	return COMMAND_OK;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The files as they are on the disk, of all that are in the index.
static bool ReadWorkFiles(Repository *pRepository, GitIndex *pIndex, FileList *pOut)
{
	WorkTree Work(pRepository, pIndex);
	char sPath[APPLICATION_MAX_PATH];
	if(!Work.Scan(false))
	{
		return false;
	}
	for(uint uEntry = 0; uEntry < pIndex->Count(); uEntry++)
	{
		const FILEENTRY *pEntry = &(*pIndex)[uEntry];
		if((uEntry && strcmp((*pIndex)[uEntry - 1].sPath, pEntry->sPath) == 0) || Work.State(uEntry) == FILE_MISSING)
		{
			continue;
		}
		OBJECTID Id = pEntry->Id;
		if(Work.State(uEntry) == FILE_CHANGED && (!JoinPath(sPath, pRepository->Root(), pEntry->sPath) || !HashFile(sPath, &Id)))
		{
			return false;
		}
		pOut->Append(pEntry->sPath, pEntry->uMode, &Id);
	}
	return true;
}

int CommandDiff(Arguments *pArguments)
{
	Repository Here;
	GitIndex Index;
	PathFilter Filter;
	FileList Old, New;
	OBJECTID First, Second;
	CHANGEVIEW View;
	uint uChanges;
	memset(&View, 0, sizeof(View));
	View.uStyle = pArguments->Option(NULL, "--stat") ? CHANGES_STAT : 0;
	View.uStyle |= pArguments->Option(NULL, "--name-only") ? CHANGES_NAMES : 0;
	View.uStyle |= pArguments->Option(NULL, "--name-status") ? CHANGES_STATUS : 0;
	View.uStyle |= pArguments->Option("-p", "--patch") ? CHANGES_PATCH : 0;
	View.uStyle = View.uStyle ? View.uStyle : CHANGES_PATCH;
	const bool bIndex = pArguments->Option(NULL, "--cached") || pArguments->Option(NULL, "--staged");
	const bool bExitCode = pArguments->Option(NULL, "--exit-code");
	if(!pArguments->Check(0, 1000) || !OpenHere(&Here, NULL))
	{
		return COMMAND_FAILED;
	}

	//Up to two commits, also as "a..b" and "a...b", and then files.
	uint uCommits = 0;
	uint uStart = 0;
	while(uStart < pArguments->Count() && uCommits < 2)
	{
		const char *sWord = (*pArguments)[uStart];
		const int iDots = InStr("..", sWord);
		if(iDots >= 0 && !uCommits)
		{
			const bool bThree = sWord[iDots + 2] == '.';
			const char *sSecond = sWord + iDots + (bThree ? 3 : 2);
			char *sFirst = CopyOf(sWord, (uint)iDots);
			const bool bFirst = Here.ResolveCommit(*sFirst ? sFirst : "HEAD", &First);
			free(sFirst);
			if(bFirst && Here.ResolveCommit(*sSecond ? sSecond : "HEAD", &Second))
			{
				if(bThree && !Here.MergeBase(&First, &Second, &First))
				{
					return COMMAND_FAILED;
				}
				uCommits = 2;
				uStart++;
			}
			break;
		}
		if(!Here.Resolve(sWord, uCommits ? &Second : &First))
		{
			break;
		}
		uCommits++;
		uStart++;
	}
	if(uStart < pArguments->Count())
	{
		//What is left has to be files, to not take a wrong name of a branch for one.
		char sPath[APPLICATION_MAX_PATH];
		if(!FullPath((*pArguments)[uStart], sPath) || (!FileExists(sPath) && !HasWildcard((*pArguments)[uStart])))
		{
			Fail("There is no commit and no file %s.", (*pArguments)[uStart]);
			return COMMAND_FAILED;
		}
	}
	if(!AddPaths(&Here, pArguments, uStart, &Filter))
	{
		return COMMAND_FAILED;
	}
	View.pFilter = Filter.Count() ? &Filter : NULL;
	if(uCommits == 2)
	{
		if(!Here.ReadCommitFiles(&First, &Old) || !Here.ReadCommitFiles(&Second, &New))
		{
			return COMMAND_FAILED;
		}
	}
	else{
		char sPath[APPLICATION_MAX_PATH];
		if(Here.IsBare())
		{
			Fail("This repository has no files to work on.");
			return COMMAND_FAILED;
		}
		if(!Here.GitPath("index", sPath) || !Index.Read(sPath))
		{
			return COMMAND_FAILED;
		}
		//The index, with our version of a file that has a conflict.
		FileList Ours;
		for(uint uEntry = 0; uEntry < Index.Count(); uEntry++)
		{
			if(!Index[uEntry].uStage || Index[uEntry].uStage == 2)
			{
				Ours.Append(Index[uEntry].sPath, Index[uEntry].uMode, &Index[uEntry].Id);
			}
		}
		if(uCommits || bIndex)
		{
			const bool bHead = uCommits || Here.Head(&First);
			if(bHead && !Here.ReadCommitFiles(&First, &Old))
			{
				return COMMAND_FAILED;
			}
		}
		else{
			Old.Swap(&Ours);
		}
		if(bIndex)
		{
			New.Swap(&Ours);
		}
		else{
			View.bWorkTree = true;
			if(!ReadWorkFiles(&Here, &Index, &New))
			{
				return COMMAND_FAILED;
			}
			Index.WriteIfChanged();
		}
	}
	Output::StartPager();
	if(!PrintChanges(&Here, &Old, &New, &View, &uChanges))
	{
		return COMMAND_FAILED;
	}
	return (bExitCode && uChanges) ? COMMAND_NO : COMMAND_OK;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int CommandRevParse(Arguments *pArguments)
{
	Repository Here;
	OBJECTID Id;
	char sId[ID_TEXT_SIZE], sBranch[REF_MAX_NAME];
	const bool bShort = pArguments->Option(NULL, "--short");
	const bool bRoot = pArguments->Option(NULL, "--show-toplevel");
	const bool bName = pArguments->Option(NULL, "--abbrev-ref");
	if(!pArguments->Check(bRoot ? 0 : 1, 1000) || !OpenHere(&Here, NULL))
	{
		return COMMAND_FAILED;
	}
	if(bRoot)
	{
		Output::Print("%s\n", Here.Root());
	}
	for(uint uIndex = 0; uIndex < pArguments->Count(); uIndex++)
	{
		if(bName)
		{
			Output::PrintText(strcmp((*pArguments)[uIndex], "HEAD") != 0 ? (*pArguments)[uIndex] : Here.CurrentBranch(sBranch) ? sBranch : "HEAD");
			Output::Print("\n");
			continue;
		}
		if(!ResolveObject(&Here, (*pArguments)[uIndex], &Id))
		{
			return COMMAND_FAILED;
		}
		Output::Print("%s\n", bShort ? FormatShortId(&Id, sId) : FormatId(&Id, sId));
	}
	return COMMAND_OK;
}

int CommandCatFile(Arguments *pArguments)
{
	Repository Here;
	OBJECTID Id;
	ByteBuffer Data;
	uint uType;
	const bool bType = pArguments->Option("-t", NULL);
	const bool bSize = pArguments->Option("-s", NULL);
	pArguments->Option("-p", NULL);
	if(!pArguments->Check(1, 1) || !OpenHere(&Here, NULL) || !ResolveObject(&Here, (*pArguments)[0], &Id)
		|| !Here.Objects.Read(&Id, OBJECT_NONE, &Data, &uType))
	{
		return COMMAND_FAILED;
	}
	Output::StartPager();
	if(bType)
	{
		Output::Print("%s\n", TypeName(uType));
	}
	else if(bSize)
	{
		Output::Print("%u\n", (uint)Data.Size());
	}
	else if(uType == OBJECT_TREE)
	{
		size_t uPosition = 0;
		uint uMode;
		const char *sName;
		char sId[ID_TEXT_SIZE], sMode[8];
		OBJECTID Entry;
		while(uPosition < Data.Size() && !Output::Stopped())
		{
			if(!NextTreeEntry(&Data, &uPosition, &uMode, &sName, &Entry))
			{
				return COMMAND_FAILED;
			}
			Output::Print("%s %s %s\t", FormatMode(uMode, sMode), IsTree(uMode) ? "tree" : IsModule(uMode) ? "commit" : "blob", FormatId(&Entry, sId));
			Output::PrintText(sName);
			Output::Print("\n");
		}
	}
	else{
		Output::PrintText(Data.Text(), (uint)Data.Size());
	}
	return COMMAND_OK;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
