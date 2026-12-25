////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SCP_COPIER_CPP_
#define _SCP_COPIER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Copier.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"
#include "Copier.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PROGRESS_INTERVAL	200		//Milliseconds
#define MAX_DEPTH			64		//Of directories.
#define NAMES_STEP			64

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Paths:

static const char *LastPart(const char *sPath)
{
	const char *sLast = sPath;
	for(; *sPath; sPath++)
	{
		if((*sPath == '/' || *sPath == '\\') && sPath[1])
		{
			sLast = sPath + 1;
		}
	}
	return sLast;
}

//"directory/name", or with a backslash on this system. False if it is too long.
static bool Join(const char *sDirectory, char cSeparator, const char *sName, char *sOut, uint uSize)
{
	const uint uLength = strlen(sDirectory);
	const bool bHas = uLength && (sDirectory[uLength - 1] == '/' || sDirectory[uLength - 1] == '\\');
	const char sBetween[2] = { bHas ? '\0' : cSeparator, '\0' };
	return uLength + strlen(sName) + 2 <= uSize && snprintf(sOut, uSize, "%s%s%s", sDirectory, sBetween, sName) >= 0;
}

//A name that a server sends may not lead to another directory, or be something else on this system.
static bool IsGoodName(const char *sName)
{
	if(!*sName || strlen(sName) >= FILE_MAX_NAME || strcmp(sName, ".") == 0 || strcmp(sName, "..") == 0)
	{
		return false;
	}
	for(; *sName; sName++)
	{
		if((uchar)*sName < ' ' || IndexOf("\\/:*?\"<>|", *sName) >= 0)
		{
			return false;
		}
	}
	return true;
}

//With capitals, as most servers have it: that is not what FileSystem::MatchesPattern() does.
static bool Matches(const char *sName, const char *sPattern)
{
	const char *sStar = NULL;
	const char *sFrom = NULL;
	while(*sName)
	{
		if(*sPattern == '*')
		{
			sStar = ++sPattern;
			sFrom = sName;
		}
		else if(*sPattern == '?' || *sPattern == *sName)
		{
			sPattern++;
			sName++;
		}
		else if(sStar)
		{
			sPattern = sStar;
			sName = ++sFrom;
		}
		else{
			return false;
		}
	}
	while(*sPattern == '*')
	{
		sPattern++;
	}
	return !*sPattern;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Copier::Copier(SftpClient *pFiles, SshClient *pClient, bool bTree, bool bTimes)
{
	this->pFiles = pFiles;
	this->pClient = pClient;
	this->bTree = bTree;
	this->bTimes = bTimes;
	this->sName[0] = '\0';
	this->uSize = 0;
	this->uStart = 0;
	this->uLast = 0;
	this->bScreen = !IsOutputPiped();
}

bool Copier::Failed(const char *sPath, const char *sWhy)
{
	if(!Keyboard::KillCommand())
	{
		printf("%s: %s.\n", sPath, sWhy);
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Progress: one line for each file, which is written again and again.

void Copier::StartProgress(const char *sPath, ui64 uSize)
{
	strncpy(this->sName, LastPart(sPath), sizeof(this->sName) - 1);
	this->sName[sizeof(this->sName) - 1] = '\0';
	this->uSize = uSize;
	this->uStart = GetTickCount();
	this->uLast = this->uStart;
}

void Copier::ShowProgress(ui64 uDone, bool bLast)
{
	char sDone[32], sSpeed[32], sLine[256];
	const uint uTime = GetTickCount() - this->uStart;
	const uint uPercent = this->uSize ? (uint)(uDone * 100 / this->uSize) : 100;
	FileSizeText(sDone, sizeof(sDone), uDone);
	FileSizeText(sSpeed, sizeof(sSpeed), uDone * 1000 / (uTime ? uTime : 1));
	const uint uWidth = (Console::Width() > 45) ? Console::Width() - 45 : 1;
	snprintf(sLine, sizeof(sLine), "%-*.*s %3u%%  %10s  %10s/s  %3u:%02u", (int)uWidth, (int)uWidth, this->sName, (uPercent < 100) ? uPercent : 100,
		sDone, sSpeed, uTime / 60000, uTime / 1000 % 60);
	printf("%s%s%s", this->bScreen ? "\r" : "", sLine, bLast ? "\n" : "");
}

bool Copier::OnProgress(void *pCopier, ui64 uDone)
{
	Copier *pThis = (Copier *)pCopier;
	const uint uNow = GetTickCount();
	if(pThis->bScreen && uNow - pThis->uLast >= PROGRESS_INTERVAL)
	{
		pThis->uLast = uNow;
		pThis->ShowProgress(uDone, false);
	}
	return !Keyboard::KillCommand();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Names of a directory of the server. All of them are read before anything else is asked.

bool Copier::OnEntry(void *pNames, const char *sName, const SFTPINFO *pInfo)
{
	NAMES *pList = (NAMES *)pNames;
	if(pList->sPattern && (!Matches(sName, pList->sPattern) || (sName[0] == '.' && pList->sPattern[0] != '.')))
	{
		return true;
	}
	if(pList->uCount == pList->uSize)
	{
		NAME *pMore = (NAME *)realloc(pList->pNames, (pList->uSize + NAMES_STEP) * sizeof(NAME));
		if(!pMore)
		{
			pList->bFull = true;
			return false;
		}
		pList->pNames = pMore;
		pList->uSize += NAMES_STEP;
	}
	NAME *pNew = &pList->pNames[pList->uCount];
	pNew->sName = (char *)malloc(strlen(sName) + 1);
	if(pNew->sName)
	{
		strcpy(pNew->sName, sName);
	}
	pNew->Info = *pInfo;
	pList->bFull = !pNew->sName;
	pList->uCount += pNew->sName ? 1 : 0;
	return !pList->bFull;
}

bool Copier::ListNames(const char *sPath, const char *sPattern, NAMES *pOut)
{
	memset(pOut, 0, sizeof(NAMES));
	pOut->sPattern = sPattern;
	if(!this->pFiles->ListDirectory(sPath, OnEntry, pOut))
	{
		return this->Failed(sPath, this->pFiles->Error());
	}
	return !pOut->bFull || this->Failed(sPath, "There is not enough memory");
}

void Copier::FreeNames(NAMES *pNames)
{
	for(uint uName = 0; uName < pNames->uCount; uName++)
	{
		free(pNames->pNames[uName].sName);
	}
	free(pNames->pNames);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//From the server:

bool Copier::GetOne(const char *sFrom, const SFTPINFO *pInfo, const char *sTo)
{
	char sTemporary[APPLICATION_MAX_PATH];
	SYSFILEINFO Old;
	if(FileSystem::GetFileInfo(sTo, &Old) && (Old.uAttributes & FILEATTRIB_DIRECTORY))
	{
		return this->Failed(sTo, "This is a directory");
	}
	File Output;
	if(!FileSystem::MakeTemporary(sTo, sTemporary) || !Output.Open(sTemporary, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE))
	{
		return this->Failed(sTo, FileSystem::LastErrorText());
	}
	this->StartProgress(sFrom, pInfo->uSize);
	const bool bGot = this->pFiles->Download(sFrom, &Output, OnProgress, this);
	Output.Close();
	if(bGot)
	{
		SYSFILEINFO Now;
		const ui64 uGot = FileSystem::GetFileInfo(sTemporary, &Now) ? Now.uSize : pInfo->uSize;
		if(FileSystem::Replace(sTemporary, sTo))
		{
			this->uSize = uGot;
			this->ShowProgress(uGot, true);
			if(this->bTimes && pInfo->uModified)
			{
				SYSFILETIME Modified;
				SftpTime::FromUnix(&this->Prefs, pInfo->uModified, &Modified);
				FileSystem::SetFileTime(sTo, &Modified);
			}
			return true;
		}
	}
	if(this->bScreen && this->uLast != this->uStart)
	{
		printf("\n");
	}
	(void)this->Failed(bGot ? sTo : sFrom, bGot ? FileSystem::LastErrorText() : this->pFiles->Error());
	FileSystem::DeleteFile(sTemporary);
	return false;
}

bool Copier::GetTree(const char *sFrom, const SFTPINFO *pInfo, const char *sTo, uint uDepth)
{
	if(!IsSftpDirectory(pInfo))
	{
		return this->GetOne(sFrom, pInfo, sTo);
	}
	if(!this->bTree)
	{
		return this->Failed(sFrom, "This is a directory, which needs -r");
	}
	SYSFILEINFO Info;
	NAMES Names;
	if(!FileSystem::GetFileInfo(sTo, &Info) && !FileSystem::CreateDirectory(sTo))
	{
		return this->Failed(sTo, FileSystem::LastErrorText());
	}
	bool bGood = this->ListNames(sFrom, NULL, &Names);
	char *sPath = (char *)malloc(SFTP_PATH_SIZE);
	for(uint uName = 0; sPath && uName < Names.uCount && !this->Stopped(); uName++)
	{
		char sLocal[APPLICATION_MAX_PATH];
		NAME *pName = &Names.pNames[uName];
		if(!Join(sFrom, '/', pName->sName, sPath, SFTP_PATH_SIZE) || uDepth == MAX_DEPTH)
		{
			bGood = this->Failed(sFrom, "The path is too long");
			continue;
		}
		if(!IsGoodName(pName->sName) || !Join(sTo, '\\', pName->sName, sLocal, sizeof(sLocal)))
		{
			char sPrintable[SFTP_HANDLE_SIZE * 2];
			strcpy(sPrintable, pName->sName);
			SshTransport::MakePrintable(sPrintable);
			bGood = this->Failed(sPrintable, "TediOS can not have a file with this name");
			continue;
		}
		if((pName->Info.uMode & SFTP_MODE_KIND) == SFTP_MODE_LINK)
		{
			//A link to a directory can lead back to where it is in.
			if(!this->pFiles->GetInfo(sPath, &pName->Info) || IsSftpDirectory(&pName->Info))
			{
				bGood = this->Failed(sPath, "This is a link to a directory or to nothing, it was left out");
				continue;
			}
		}
		if(pName->Info.uMode && !IsSftpDirectory(&pName->Info) && (pName->Info.uMode & SFTP_MODE_KIND) != SFTP_MODE_FILE)
		{
			bGood = this->Failed(sPath, "This is no file, it was left out");
			continue;
		}
		bGood = this->GetTree(sPath, &pName->Info, sLocal, uDepth + 1) && bGood;
	}
	free(sPath);
	FreeNames(&Names);
	if(this->bTimes && pInfo->uModified)
	{
		SYSFILETIME Modified;
		SftpTime::FromUnix(&this->Prefs, pInfo->uModified, &Modified);
		FileSystem::SetFileTime(sTo, &Modified);
	}
	return bGood && sPath && !this->Stopped();
}

bool Copier::FromServer(const char *sFrom, const char *sTo, bool bDirectory)
{
	SYSFILEINFO Info;
	const bool bInside = FileSystem::GetFileInfo(sTo, &Info) ? (Info.uAttributes & FILEATTRIB_DIRECTORY) != 0 : strlen(sTo) <= 3;
	if(bDirectory && !bInside)
	{
		return this->Failed(sTo, "This is no directory");
	}

	NAMES Names;
	memset(&Names, 0, sizeof(Names));
	char sLocal[APPLICATION_MAX_PATH];
	char *sPath = (char *)malloc(SFTP_PATH_SIZE);
	const char *sPattern = LastPart(sFrom);
	const uint uDirectory = (uint)(sPattern - sFrom);
	bool bGood = sPath != NULL;
	if(sPath && uDirectory < SFTP_PATH_SIZE && (IndexOf(sPattern, '*') >= 0 || IndexOf(sPattern, '?') >= 0))
	{
		memcpy(sPath, sFrom, uDirectory);
		strcpy(sPath + uDirectory, uDirectory ? "" : ".");
		bGood = this->ListNames(sPath, sPattern, &Names);
		if(bGood && Names.uCount == 0)
		{
			bGood = this->Failed(sFrom, "There is none");
		}
		if(Names.uCount > 1 && !bInside)
		{
			bGood = this->Failed(sTo, "This is no directory, and there are several files");
			FreeNames(&Names);
			Names.uCount = 0;
			Names.pNames = NULL;
		}
		for(uint uName = 0; uName < Names.uCount && !this->Stopped(); uName++)
		{
			const char *sName = Names.pNames[uName].sName;
			SFTPINFO Found;
			bool bCopied = uDirectory + strlen(sName) < SFTP_PATH_SIZE && IsGoodName(sName);
			if(bCopied)
			{
				strcpy(sPath + uDirectory, sName);
			}
			bCopied = bCopied && (!bInside || Join(sTo, '\\', sName, sLocal, sizeof(sLocal)));
			if(!bCopied)
			{
				bGood = this->Failed(sFrom, "TediOS can not have a file with this name");
			}
			else if(!this->pFiles->GetInfo(sPath, &Found))
			{
				bGood = this->Failed(sPath, this->pFiles->Error());
			}
			else{
				bGood = this->GetTree(sPath, &Found, bInside ? sLocal : sTo, 0) && bGood;
			}
		}
		FreeNames(&Names);
	}
	else if(sPath)
	{
		SFTPINFO Found;
		const char *sName = sPattern;
		bGood = this->pFiles->GetInfo(sFrom, &Found) || this->Failed(sFrom, this->pFiles->Error());
		if(bGood && bInside)
		{
			//The name of "." or "../" is only known by the server, and one can have a slash at its end.
			if(this->pFiles->GetRealPath(sFrom, sPath))
			{
				sName = LastPart(sPath);
			}
			//The disk of a TediOS, or the root, has none: then its files go into the directory itself.
			if(!IsGoodName(sName))
			{
				strcpy(sLocal, sTo);
			}
			else if(!Join(sTo, '\\', sName, sLocal, sizeof(sLocal)))
			{
				bGood = this->Failed(sTo, "The path is too long");
			}
		}
		bGood = bGood && this->GetTree(sFrom, &Found, bInside ? sLocal : sTo, 0);
	}
	free(sPath);
	return bGood && !this->Stopped();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//To the server:

bool Copier::PutOne(const char *sFrom, const char *sTo)
{
	SYSFILEINFO Info;
	File Input;
	if(!FileSystem::GetFileInfo(sFrom, &Info) || !Input.Open(sFrom, FILE_READ))
	{
		return this->Failed(sFrom, FileSystem::LastErrorText());
	}
	this->StartProgress(sFrom, Info.uSize);
	if(!this->pFiles->Upload(&Input, sTo, OnProgress, this))
	{
		if(this->bScreen && this->uLast != this->uStart)
		{
			printf("\n");
		}
		return this->Failed(sTo, this->pFiles->Error());
	}
	this->ShowProgress(Info.uSize, true);
	const uint uModified = SftpTime::ToUnix(&this->Prefs, &Info.Modified);
	return !this->bTimes || !uModified || this->pFiles->SetTime(sTo, uModified) || this->Failed(sTo, this->pFiles->Error());
}

bool Copier::PutTree(const char *sFrom, const char *sTo, uint uDepth)
{
	SYSFILEINFO Info;
	const bool bRoot = strlen(sFrom) <= 3; //A disk is no entry of a directory.
	if(!bRoot && !FileSystem::GetFileInfo(sFrom, &Info))
	{
		return this->Failed(sFrom, FileSystem::LastErrorText());
	}
	if(!bRoot && !(Info.uAttributes & FILEATTRIB_DIRECTORY))
	{
		return this->PutOne(sFrom, sTo);
	}
	if(!this->bTree)
	{
		return this->Failed(sFrom, "This is a directory, which needs -r");
	}
	SFTPINFO There;
	if(!this->pFiles->GetInfo(sTo, &There))
	{
		if(!this->pFiles->MakeDirectory(sTo))
		{
			return this->Failed(sTo, this->pFiles->Error());
		}
	}
	else if(!IsSftpDirectory(&There))
	{
		return this->Failed(sTo, "This is no directory");
	}

	char sAll[APPLICATION_MAX_PATH];
	uint uCount = 0;
	SYSFILEINFO *pFiles = Join(sFrom, '\\', "*", sAll, sizeof(sAll)) ? FileSystem::ListMatches(sAll, &uCount) : NULL;
	char *sPath = (char *)malloc(SFTP_PATH_SIZE);
	bool bGood = pFiles || this->Failed(sFrom, FileSystem::LastErrorText());
	for(uint uFile = 0; pFiles && sPath && uFile < uCount && !this->Stopped(); uFile++)
	{
		if(uDepth == MAX_DEPTH || !Join(sFrom, '\\', pFiles[uFile].sName, sAll, sizeof(sAll))
			|| !Join(sTo, '/', pFiles[uFile].sName, sPath, SFTP_PATH_SIZE))
		{
			bGood = this->Failed(sFrom, "The path is too long");
			break;
		}
		bGood = this->PutTree(sAll, sPath, uDepth + 1) && bGood;
	}
	free(sPath);
	free(pFiles);
	if(this->bTimes && !bRoot && !this->Stopped())
	{
		const uint uModified = SftpTime::ToUnix(&this->Prefs, &Info.Modified);
		(void)(uModified && this->pFiles->SetTime(sTo, uModified)); //Not every server does that for a directory.
	}
	return bGood && sPath && !this->Stopped();
}

bool Copier::PutOneOf(const char *sFrom, const char *sTo, bool bInside)
{
	const char *sName = LastPart(sFrom);
	if(!bInside || strlen(sFrom) <= 3) //The files of a whole disk go into the directory itself.
	{
		return this->PutTree(sFrom, sTo, 0);
	}
	char *sPath = (char *)malloc(SFTP_PATH_SIZE);
	const bool bGood = sPath && (Join(sTo, '/', sName, sPath, SFTP_PATH_SIZE) ? this->PutTree(sFrom, sPath, 0) : this->Failed(sTo, "The path is too long"));
	free(sPath);
	return bGood;
}

bool Copier::ToServer(const char *sFrom, const char *sTo, bool bDirectory)
{
	SFTPINFO There;
	const bool bInside = this->pFiles->GetInfo(sTo, &There) && IsSftpDirectory(&There);
	const uint uLength = strlen(sTo);
	if(this->pClient->HasEnded())
	{
		return this->Failed(sTo, this->pFiles->Error());
	}
	if(!bInside && (bDirectory || (uLength && sTo[uLength - 1] == '/' && !this->bTree)))
	{
		return this->Failed(sTo, "This is no directory");
	}
	if(!FileSystem::HasPattern(sFrom))
	{
		return this->PutOneOf(sFrom, sTo, bInside);
	}

	uint uCount = 0;
	SYSFILEINFO *pFiles = FileSystem::ListMatches(sFrom, &uCount);
	if(!pFiles || uCount == 0)
	{
		free(pFiles);
		return this->Failed(sFrom, "There is none");
	}
	bool bGood = bInside || uCount == 1 || this->Failed(sTo, "This is no directory, and there are several files");
	const uint uDirectory = (uint)(LastPart(sFrom) - sFrom);
	for(uint uFile = 0; bGood && uFile < uCount && !this->Stopped(); uFile++)
	{
		char sPath[APPLICATION_MAX_PATH];
		if(uDirectory + strlen(pFiles[uFile].sName) >= sizeof(sPath))
		{
			bGood = this->Failed(sFrom, "The path is too long");
			break;
		}
		memcpy(sPath, sFrom, uDirectory);
		strcpy(sPath + uDirectory, pFiles[uFile].sName);
		bGood = this->PutOneOf(sPath, sTo, bInside);
	}
	free(pFiles);
	return bGood && !this->Stopped();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
