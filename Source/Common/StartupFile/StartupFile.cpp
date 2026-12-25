////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _STARTUPFILE_STARTUPFILE_CPP_
#define _STARTUPFILE_STARTUPFILE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of StartupFile.h.

    To keep the comments, Split() keeps the text of each entry next to its values. An entry that was changed loses its text, and MakeText() writes it
        again from the values. Before the file is replaced, IsRight() reads the new text: if that gives something else, like for a list in
        brackets, all entries are written again.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"

#include "StartupFile.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define LIST_NAME		"startup"
#define LIST_LINE		LIST_NAME ":\r\n"
#define MAX_FILE_SIZE	(1024 * 1024)

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//An entry:

StartupEntry::StartupEntry(void)
{
	this->sName[0] = '\0';
	this->sApplication[0] = '\0';
	this->sDirectory[0] = '\0';
	this->sArguments = NULL;
	this->bEnabled = true;
	this->bWait = false;
}

StartupEntry::~StartupEntry(void)
{
	free(this->sArguments);
}

bool StartupEntry::SetArguments(const char *sArguments)
{
	char *sNew = DuplicateText(sArguments);
	if(!sNew)
	{
		return false;
	}
	free(this->sArguments);
	this->sArguments = sNew;
	return true;
}

//Only the values. The text in the file stays with the entry that it belongs to.
bool StartupEntry::Copy(const StartupEntry *pFrom)
{
	if(!this->SetArguments(pFrom->Arguments()))
	{
		return false;
	}
	strcpy(this->sName, pFrom->sName);
	strcpy(this->sApplication, pFrom->sApplication);
	strcpy(this->sDirectory, pFrom->sDirectory);
	this->bEnabled = pFrom->bEnabled;
	this->bWait = pFrom->bWait;
	return true;
}

void StartupEntry::FillName(void)
{
	if(this->sName[0])
	{
		return;
	}
	CopyText(this->sName, sizeof(this->sName), this->sApplication + LastIndexOf(this->sApplication, '\\') + 1);
	const int iDot = LastIndexOf(this->sName, '.');
	if(iDot > 0)
	{
		this->sName[iDot] = '\0';
	}
}

bool StartupEntry::IsSame(const StartupEntry *pOther) const
{
	return strcmp(this->sName, pOther->sName) == 0 && strcmp(this->sApplication, pOther->sApplication) == 0
		&& strcmp(this->sDirectory, pOther->sDirectory) == 0 && strcmp(this->Arguments(), pOther->Arguments()) == 0
		&& this->bEnabled == pOther->bEnabled && this->bWait == pOther->bWait;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

StartupFile::StartupFile(void)
{
	this->sPath[0] = '\0';
	this->uCount = 0;
	this->uFileSize = 0;
	memset(&this->FileTime, 0, sizeof(this->FileTime));
}

StartupFile::~StartupFile(void)
{
	this->Clear();
}

void StartupFile::Clear(void)
{
	while(this->uCount)
	{
		delete this->pEntries[--this->uCount];
	}
	this->SearchText.Clear();
	this->Head.Clear();
	this->Tail.Clear();
}

bool StartupFile::FindFile(char *sOut)
{
	const char cBoot = FileSystem::GetBootDisk();
	const char cDisks[2] = { cBoot, 'C' };
	for(uint uTry = 0; uTry < 2; uTry++)
	{
		SYSFILEINFO Info;
		if(cDisks[uTry])
		{
			snprintf(sOut, APPLICATION_MAX_PATH, "%c:\\%s", cDisks[uTry], STARTUPFILE_NAME);
			if(FileSystem::GetFileInfo(sOut, &Info) && !(Info.uAttributes & FILEATTRIB_DIRECTORY))
			{
				return true;
			}
		}
	}
	snprintf(sOut, APPLICATION_MAX_PATH, "%c:\\%s", cBoot ? cBoot : 'C', STARTUPFILE_NAME);
	return false;
}

void StartupFile::Remember(void)
{
	SYSFILEINFO Info;
	if(FileSystem::GetFileInfo(this->sPath, &Info))
	{
		this->uFileSize = Info.uSize;
		this->FileTime = Info.Modified;
	}
}

bool StartupFile::Changed(void) const
{
	SYSFILEINFO Info;
	if(!FileSystem::GetFileInfo(this->sPath, &Info))
	{
		return false; //Just now an editor may be replacing it.
	}
	const SYSFILETIME *pNew = &Info.Modified;
	const SYSFILETIME *pOld = &this->FileTime;
	return Info.uSize != this->uFileSize || pNew->uSecond != pOld->uSecond || pNew->uMinute != pOld->uMinute || pNew->uHour != pOld->uHour
		|| pNew->uDay != pOld->uDay || pNew->uMonth != pOld->uMonth || pNew->uYear != pOld->uYear;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Changing the entries:

bool StartupFile::Add(const StartupEntry *pEntry)
{
	StartupEntry *pNew = (this->uCount < STARTUPFILE_MAX_ENTRIES) ? new StartupEntry() : NULL;
	if(!pNew || !pNew->Copy(pEntry))
	{
		delete pNew;
		return false;
	}
	pNew->Comments.Add(this->uCount ? "\r\n" : "");
	this->pEntries[this->uCount++] = pNew;
	return true;
}

bool StartupFile::Set(uint uIndex, const StartupEntry *pEntry)
{
	StartupEntry *pOld = this->pEntries[uIndex];
	if(pOld->IsSame(pEntry))
	{
		return true;
	}
	pOld->Lines.Clear();
	return pOld->Copy(pEntry);
}

void StartupFile::Remove(uint uIndex)
{
	delete this->pEntries[uIndex];
	this->uCount--;
	for(uint uEntry = uIndex; uEntry < this->uCount; uEntry++)
	{
		this->pEntries[uEntry] = this->pEntries[uEntry + 1];
	}
}

void StartupFile::Swap(uint uIndex, uint uOther)
{
	StartupEntry *pEntry = this->pEntries[uIndex];
	this->pEntries[uIndex] = this->pEntries[uOther];
	this->pEntries[uOther] = pEntry;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The lines of the file:

struct FILELINE {
	const char *pStart;
	const char *pText;			//After the spaces that indent it.
	const char *pEnd;			//Of the text, without the line break.
	const char *pNext;			//The next line, or the end of the text.
	bool bBlank;				//Only spaces, or a comment.
};

static void ReadLine(const char *pStart, FILELINE *pOut)
{
	pOut->pStart = pStart;
	pOut->pText = pStart;
	while(*pOut->pText == ' ')
	{
		pOut->pText++;
	}
	pOut->pEnd = pOut->pText;
	while(*pOut->pEnd && *pOut->pEnd != '\r' && *pOut->pEnd != '\n')
	{
		pOut->pEnd++;
	}
	pOut->pNext = pOut->pEnd;
	pOut->pNext += (*pOut->pNext == '\r') ? 1 : 0;
	pOut->pNext += (*pOut->pNext == '\n') ? 1 : 0;
	pOut->bBlank = pOut->pText == pOut->pEnd || *pOut->pText == '#';
}

//The line starts with "name:". Returns what follows, or NULL.
static const char *AfterName(const char *pText, const char *sName)
{
	const uint uLength = strlen(sName);
	return (strncmp(pText, sName, uLength) == 0 && pText[uLength] == ':') ? pText + uLength + 1 : NULL;
}

static bool IsDash(const FILELINE *pLine)
{
	return *pLine->pText == '-' && (pLine->pText + 1 == pLine->pEnd || pLine->pText[1] == ' ');
}

//Complete lines, also when the last one of the file has no line break.
static void AddLines(TextBuffer *pOut, const char *pStart, const char *pEnd)
{
	pOut->Add(pStart, pEnd - pStart);
	if(pEnd > pStart && pEnd[-1] != '\n')
	{
		pOut->Add("\r\n");
	}
}

//Divides the text over the entries, which were read from it already.
void StartupFile::Split(const char *sText)
{
	FILELINE Line;
	const char *pAt = sText;
	const char *pValue = NULL;
	while(*pAt && !pValue)
	{
		ReadLine(pAt, &Line);
		pValue = (Line.pText == Line.pStart) ? AfterName(Line.pText, LIST_NAME) : NULL;
		pAt = pValue ? pAt : Line.pNext;
	}
	AddLines(&this->Head, sText, pAt);
	if(!pValue)
	{
		this->Head.Add((this->Head.Length() ? "\r\n" LIST_LINE : LIST_LINE));
		return;
	}
	while(*pValue == ' ')
	{
		pValue++;
	}
	const bool bOneLine = pValue < Line.pEnd && *pValue != '#'; //Like "startup: []": the entries can not follow that.
	if(bOneLine)
	{
		this->Head.Add(LIST_LINE);
	}
	else{
		AddLines(&this->Head, Line.pStart, Line.pNext);
	}

	//The comments before an entry belong to it. Those after the last one are for what follows.
	pAt = Line.pNext;
	const char *pBlank = pAt;		//The end of the last line that has something.
	const char *pEntry = NULL;		//The entry that these lines are of.
	const char *pComments = pAt;	//And its comments.
	int iIndent = -1;
	uint uEntry = 0;
	bool bEnd = false;
	while(!bEnd)
	{
		bEnd = *pAt == '\0';
		bool bNew = false;
		if(!bEnd)
		{
			ReadLine(pAt, &Line);
			if(Line.bBlank)
			{
				pAt = Line.pNext;
				continue;
			}
			const int iLine = Line.pText - Line.pStart;
			iIndent = (iIndent < 0 && IsDash(&Line)) ? iLine : iIndent;
			bNew = iLine == iIndent && IsDash(&Line);
			bEnd = !bNew && (iIndent < 0 || iLine <= iIndent);
		}
		if((bNew || bEnd) && pEntry)
		{
			if(uEntry < this->uCount)
			{
				AddLines(&this->pEntries[uEntry]->Comments, pComments, pEntry);
				AddLines(&this->pEntries[uEntry]->Lines, pEntry, pBlank);
			}
			uEntry++;
			pEntry = NULL;
		}
		if(bNew)
		{
			pComments = pBlank;
			pEntry = pAt;
		}
		if(!bEnd)
		{
			pAt = Line.pNext;
			pBlank = pAt;
		}
	}
	AddLines(&this->Tail, pBlank, pBlank + strlen(pBlank));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Reading the values:

static bool IsYes(const char *sText)
{
	return strcmpi(sText, "true") == 0 || strcmpi(sText, "yes") == 0 || strcmpi(sText, "on") == 0 || strcmpi(sText, "1") == 0;
}

static bool IsNo(const char *sText)
{
	return strcmpi(sText, "false") == 0 || strcmpi(sText, "no") == 0 || strcmpi(sText, "off") == 0 || strcmpi(sText, "0") == 0;
}

static bool ReadFlag(const char *sText, bool *pOut)
{
	*pOut = IsYes(sText);
	return *pOut || IsNo(sText);
}

//False if it does not fit: a path that was cut off would be another one.
static bool ReadPart(const char *sText, char *sOut, uint uSize)
{
	CopyText(sOut, uSize, sText);
	return strlen(sText) < uSize;
}

//One text as it is, or a list of words.
static bool ReadArguments(const DataNode *pNode, StartupEntry *pOut)
{
	if(pNode->Kind() != DATA_LIST)
	{
		return pOut->SetArguments(pNode->Text() ? pNode->Text() : "");
	}
	const char **psWords = (const char **)malloc((pNode->Count() + 1) * sizeof(char *));
	if(!psWords)
	{
		return false;
	}
	uint uWord = 0;
	for(const DataNode *pItem = pNode->First(); pItem; pItem = pItem->Next())
	{
		psWords[uWord++] = pItem->Text() ? pItem->Text() : "";
	}
	char *sJoined = JoinArguments(uWord, psWords);
	free(psWords);
	const bool bRight = sJoined && pOut->SetArguments(sJoined);
	free(sJoined);
	return bRight;
}

//Fills in an entry, or says in sWhy what is wrong with it. A name that it does not know is an error: it is a typing mistake.
static bool ReadEntry(const DataNode *pNode, uint uNumber, StartupEntry *pOut, char *sWhy)
{
	if(pNode->Kind() != DATA_OBJECT)
	{
		snprintf(sWhy, STARTUPFILE_WHY_SIZE, "entry %u has no names with values", uNumber);
		return false;
	}
	for(const DataNode *pItem = pNode->First(); pItem; pItem = pItem->Next())
	{
		const char *sName = pItem->Name();
		const char *sText = pItem->Text() ? pItem->Text() : "";
		bool bRight = true;
		if(strcmp(sName, "name") == 0)
		{
			CopyText(pOut->sName, sizeof(pOut->sName), sText);
		}
		else if(strcmp(sName, "application") == 0)
		{
			bRight = ReadPart(sText, pOut->sApplication, sizeof(pOut->sApplication));
		}
		else if(strcmp(sName, "arguments") == 0)
		{
			bRight = ReadArguments(pItem, pOut);
		}
		else if(strcmp(sName, "directory") == 0)
		{
			bRight = ReadPart(sText, pOut->sDirectory, sizeof(pOut->sDirectory));
		}
		else if(strcmp(sName, "enabled") == 0)
		{
			bRight = ReadFlag(sText, &pOut->bEnabled);
		}
		else if(strcmp(sName, "wait") == 0)
		{
			bRight = ReadFlag(sText, &pOut->bWait);
		}
		else{
			snprintf(sWhy, STARTUPFILE_WHY_SIZE, "entry %u has \"%s\", which is not a setting of an entry", uNumber, sName);
			return false;
		}
		if(!bRight)
		{
			snprintf(sWhy, STARTUPFILE_WHY_SIZE, "entry %u: the value of %s is not right", uNumber, sName);
			return false;
		}
	}
	if(!pOut->sApplication[0])
	{
		snprintf(sWhy, STARTUPFILE_WHY_SIZE, "entry %u has no application", uNumber);
		return false;
	}
	pOut->FillName();
	return true;
}

//The entries and the directories for PATH.
bool StartupFile::Parse(const char *sText, char *sWhy)
{
	DataDocument Data;
	if(!Data.Parse(sText, strlen(sText), DATA_FORMAT_YAML))
	{
		snprintf(sWhy, STARTUPFILE_WHY_SIZE, "line %u: %s", Data.ErrorLine(), Data.ErrorText());
		return false;
	}
	for(const DataNode *pItem = Data.Root() ? Data.Root()->First() : NULL; pItem; pItem = pItem->Next())
	{
		if(strcmp(pItem->Name(), LIST_NAME) != 0 && strcmp(pItem->Name(), "path") != 0)
		{
			snprintf(sWhy, STARTUPFILE_WHY_SIZE, "\"%s\" is not a setting, it has path and " LIST_NAME, pItem->Name());
			return false;
		}
	}
	const DataNode *pPath = Data.Find("path");
	const bool bList = pPath && pPath->Kind() == DATA_LIST;
	for(const DataNode *pItem = bList ? pPath->First() : pPath; pItem; pItem = bList ? pItem->Next() : NULL)
	{
		if(pItem->Text())
		{
			this->SearchText.Add(this->SearchText.Length() ? ";" : "");
			this->SearchText.Add(pItem->Text());
		}
	}

	const DataNode *pList = Data.Find(LIST_NAME);
	if(pList && (pList->Kind() == DATA_OBJECT || pList->Text()))
	{
		snprintf(sWhy, STARTUPFILE_WHY_SIZE, LIST_NAME " is not a list");
		return false;
	}
	for(const DataNode *pNode = pList ? pList->First() : NULL; pNode; pNode = pNode->Next())
	{
		if(this->uCount == STARTUPFILE_MAX_ENTRIES)
		{
			snprintf(sWhy, STARTUPFILE_WHY_SIZE, "there are more than %u entries", STARTUPFILE_MAX_ENTRIES);
			return false;
		}
		StartupEntry *pEntry = new StartupEntry();
		if(!pEntry)
		{
			snprintf(sWhy, STARTUPFILE_WHY_SIZE, "there is not enough memory");
			return false;
		}
		this->pEntries[this->uCount++] = pEntry;
		if(!ReadEntry(pNode, this->uCount, pEntry, sWhy))
		{
			return false;
		}
	}
	return true;
}

bool StartupFile::ReadText(TextBuffer *pOut, char *sWhy)
{
	File Input(this->sPath, FILE_READ);
	if(!Input.IsOpen())
	{
		snprintf(sWhy, STARTUPFILE_WHY_SIZE, "%s", FileSystem::LastErrorText());
		return false;
	}
	const uint uBytes = (Input.Size() > MAX_FILE_SIZE) ? MAX_FILE_SIZE + 1 : (uint)Input.Size();
	if(uBytes > MAX_FILE_SIZE || !pOut->Reserve(uBytes))
	{
		snprintf(sWhy, STARTUPFILE_WHY_SIZE, "it is too large");
		return false;
	}
	if(Input.Read(pOut->Data(), uBytes) != uBytes)
	{
		snprintf(sWhy, STARTUPFILE_WHY_SIZE, "%s", FileSystem::LastErrorText());
		return false;
	}
	pOut->Data()[uBytes] = '\0';
	pOut->SetLength(uBytes);
	return true;
}

bool StartupFile::Load(char *sWhy)
{
	this->Clear();
	if(!FindFile(this->sPath))
	{
		this->Head.Add(LIST_LINE);
		return true;
	}
	this->Remember(); //Before it is read: when it changes meanwhile, Changed() sees that.
	TextBuffer Text;
	char sReason[STARTUPFILE_WHY_SIZE];
	if(!this->ReadText(&Text, sReason) || !this->Parse(Text.Text(), sReason))
	{
		snprintf(sWhy, STARTUPFILE_WHY_SIZE, "%s, %s.", this->sPath, sReason);
		this->Clear();
		return false;
	}
	this->Split(Text.Text());
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Writing it:

//In quotes when it could be read as something else than this text.
static void AddValue(TextBuffer *pOut, const char *sText)
{
	bool bQuotes = !(IsLetterOrDigit(sText[0]) || sText[0] == '/') || strcmpi(sText, "null") == 0 || sText[strlen(sText) - 1] == ' ' || sText[strlen(sText) - 1] == ':';
	bool bEscapes = false;
	for(const char *pChar = sText; *pChar; pChar++)
	{
		const char c = *pChar;
		bQuotes = bQuotes || !(IsLetterOrDigit(c) || c == ' ' || c == '_' || c == '-' || c == '.' || c == '\\' || c == '/' || c == ':')
			|| (c == ':' && pChar[1] == ' ');
		bEscapes = bEscapes || c == '\n' || c == '\r' || c == '\t';
	}
	if(!bQuotes)
	{
		pOut->Add(sText);
		return;
	}

	//Between ' only that one is special, which is easier to read for paths. Line breaks need ".
	const char cQuote = bEscapes ? '"' : '\'';
	pOut->Add(cQuote);
	for(const char *pChar = sText; *pChar; pChar++)
	{
		const char c = *pChar;
		if(bEscapes && (c == '\n' || c == '\r' || c == '\t'))
		{
			pOut->Add((c == '\n') ? "\\n" : (c == '\r') ? "\\r" : "\\t");
			continue;
		}
		if(bEscapes && (c == '"' || c == '\\'))
		{
			pOut->Add('\\');
		}
		else if(!bEscapes && c == '\'')
		{
			pOut->Add('\'');
		}
		pOut->Add(c);
	}
	pOut->Add(cQuote);
}

static void AddSetting(TextBuffer *pOut, const char *sName, const char *sText)
{
	if(sText[0])
	{
		pOut->Add("    ");
		pOut->Add(sName);
		pOut->Add(": ");
		AddValue(pOut, sText);
		pOut->Add("\r\n");
	}
}

static void AddEntry(TextBuffer *pOut, const StartupEntry *pEntry)
{
	pOut->Add("  - name: ");
	AddValue(pOut, pEntry->sName);
	pOut->Add("\r\n");
	AddSetting(pOut, "application", pEntry->sApplication);
	AddSetting(pOut, "arguments", pEntry->Arguments());
	AddSetting(pOut, "directory", pEntry->sDirectory);
	AddSetting(pOut, "wait", pEntry->bWait ? "true" : "");
	AddSetting(pOut, "enabled", pEntry->bEnabled ? "true" : "false");
}

//The most frequent change, so that one leaves the rest of the entry as it was written.
void StartupFile::SetEnabled(uint uIndex, bool bEnabled)
{
	StartupEntry *pEntry = this->pEntries[uIndex];
	if(pEntry->bEnabled == bEnabled)
	{
		return;
	}
	pEntry->bEnabled = bEnabled;
	const char *sNew = bEnabled ? "true" : "false";
	TextBuffer New;
	bool bFound = false;
	uint uIndent = 0;				//Of the names: the first one is after the "- ".
	FILELINE Line;
	for(const char *pAt = pEntry->Lines.Text(); *pAt; pAt = Line.pNext)
	{
		ReadLine(pAt, &Line);
		const char *pName = Line.pText;
		if(pAt == pEntry->Lines.Text())
		{
			pName++;
			while(*pName == ' ')
			{
				pName++;
			}
			uIndent = pName - Line.pStart;
		}
		const char *pValue = (!bFound && (uint)(pName - Line.pStart) == uIndent) ? AfterName(pName, "enabled") : NULL;
		if(!pValue)
		{
			New.Add(Line.pStart, Line.pNext - Line.pStart);
			continue;
		}
		bFound = true;
		while(pValue < Line.pEnd && *pValue == ' ')
		{
			pValue++;
		}
		const char *pRest = pValue;
		while(pRest < Line.pEnd && *pRest != ' ')
		{
			pRest++;
		}
		New.Add(Line.pStart, pValue - Line.pStart);
		New.Add(sNew);
		New.Add(pRest, Line.pNext - pRest);
	}
	if(!bFound && New.Length())
	{
		for(uint uSpace = 0; uSpace < uIndent; uSpace++)
		{
			New.Add(' ');
		}
		New.Add("enabled: ");
		New.Add(sNew);
		New.Add("\r\n");
	}
	pEntry->Lines.Clear();
	pEntry->Lines.Add(New.Text());
}

//The whole file. With bAll, no entry keeps its text.
void StartupFile::MakeText(TextBuffer *pOut, bool bAll) const
{
	pOut->Add(this->Head.Text());
	for(uint uEntry = 0; uEntry < this->uCount; uEntry++)
	{
		const StartupEntry *pEntry = this->pEntries[uEntry];
		pOut->Add(pEntry->Comments.Text());
		if(bAll || !pEntry->Lines.Length())
		{
			AddEntry(pOut, pEntry);
		}
		else{
			pOut->Add(pEntry->Lines.Text());
		}
	}
	pOut->Add(this->Tail.Text());
}

//Reading this text gives the same as there is in memory.
bool StartupFile::IsRight(const TextBuffer *pText) const
{
	StartupFile *pRead = new StartupFile(); //Too large for the stack.
	char sWhy[STARTUPFILE_WHY_SIZE];
	bool bRight = pRead && pRead->Parse(pText->Text(), sWhy) && pRead->uCount == this->uCount
		&& strcmp(pRead->SearchPath(), this->SearchPath()) == 0;
	for(uint uEntry = 0; bRight && uEntry < this->uCount; uEntry++)
	{
		bRight = pRead->pEntries[uEntry]->IsSame(this->pEntries[uEntry]);
	}
	delete pRead;
	return bRight;
}

bool StartupFile::Save(char *sWhy)
{
	TextBuffer Text;
	this->MakeText(&Text, false);
	if(!this->IsRight(&Text))
	{
		Text.Clear();
		this->MakeText(&Text, true);
		if(!this->IsRight(&Text))
		{
			snprintf(sWhy, STARTUPFILE_WHY_SIZE, "%s could not be changed, edit it as a text.", this->sPath);
			return false;
		}
	}

	//To a temporary file first, so the old one stays when the disk is full.
	char sTemporary[APPLICATION_MAX_PATH];
	bool bWritten = FileSystem::MakeTemporary(this->sPath, sTemporary);
	if(bWritten)
	{
		File Output(sTemporary, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE);
		const bool bOpen = Output.IsOpen();
		bWritten = bOpen && Output.Write(Text.Text(), Text.Length()) == Text.Length();
		Output.Close();
		bWritten = bWritten && FileSystem::Replace(sTemporary, this->sPath);
		if(!bWritten)
		{
			snprintf(sWhy, STARTUPFILE_WHY_SIZE, "%s could not be written: %s.", this->sPath, FileSystem::LastErrorText());
			if(bOpen)
			{
				FileSystem::DeleteFile(sTemporary);
			}
			return false;
		}
	}
	else{
		snprintf(sWhy, STARTUPFILE_WHY_SIZE, "%s could not be written: the path is too long.", this->sPath);
		return false;
	}
	this->Remember();
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
