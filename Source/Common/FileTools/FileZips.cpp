////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILETOOLS_FILEZIPS_CPP_
#define _FILETOOLS_FILEZIPS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Making and extracting zip files for FileCommands. All questions come first, then a FileJob does the work.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"
#include "../Zip/ZipReader.h"
#include "../Zip/ZipWriter.h"

#include "FileCommands.h"
#include "FileJob.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Zip_Work {
	FileJob *pJob;
	PathList Sources;			//The zip files to extract, or what goes into the new one.
	char sTarget[APPLICATION_MAX_PATH];	//The directory to extract to, or the new zip file.
	bool bReplace;				//Files that exist are replaced, otherwise skipped.
	ui64 uDone;					//Bytes of the files that are done, the current file not included.
	ui64 uFile;					//The size of the current file.
	ui64 uTotal;
	uint uFiles;				//How many were extracted, or added.
	uint uFailed;
	ui64 uSize;					//Of the new zip file.
	char sError[APPLICATION_MAX_PATH + 64];	//The first.
} ZIPWORK;

static bool OnZip(void *pUser, const char *sName, uint uDone, uint uTotal)
{
	ZIPWORK *pWork = (ZIPWORK *)pUser;
	if(uDone == 0) //The next file.
	{
		pWork->uDone += pWork->uFile;
		pWork->uFile = uTotal;
	}
	return pWork->pJob->Progress(FilePaths::NameOf(sName), pWork->uDone + uDone, pWork->uTotal);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void ZipFailed(ZIPWORK *pWork, const char *sName, const char *sError)
{
	if(pWork->uFailed++ == 0)
	{
		snprintf(pWork->sError, sizeof(pWork->sError), "%s: %s", sName, sError);
	}
}

static void ExtractWork(FileJob *pJob, void *pArgument)
{
	ZIPWORK *pWork = (ZIPWORK *)pArgument;
	char sTarget[APPLICATION_MAX_PATH];
	ZIPENTRY Entry;
	pWork->pJob = pJob;
	pJob->SetWhat("Extracting");
	for(uint uZip = 0; uZip < pWork->Sources.Count() && !pJob->Canceled(); uZip++)
	{
		const char *sZip = pWork->Sources.Get(uZip);
		ZipReader Zip;
		if(Zip.Open(sZip) != ZIP_OK)
		{
			ZipFailed(pWork, FilePaths::NameOf(sZip), Zip.ErrorText());
			continue;
		}
		for(uint uIndex = 0; uIndex < Zip.Count() && !pJob->Canceled(); uIndex++)
		{
			Zip.GetEntry(uIndex, &Entry);
			if(!pWork->bReplace && !Entry.bDirectory && Zip.GetTarget(&Entry, pWork->sTarget, sTarget) && FilePaths::Exists(sTarget))
			{
				pWork->uDone += Entry.uSize;
				continue;
			}
			const uint uError = Zip.Extract(uIndex, pWork->sTarget, OnZip, pWork);
			if(uError != ZIP_OK && uError != ZIP_CANCELLED)
			{
				ZipFailed(pWork, Entry.sName, Zip.ErrorText());
			}
			else if(uError == ZIP_OK && !Entry.bDirectory)
			{
				pWork->uFiles++;
			}
		}
	}
}

//The selected zip files, into the directory that they are in.
void FileCommands::ExtractHere(void)
{
	Form *pOwner = this->pView->OwnerForm();
	char sText[APPLICATION_MAX_PATH + 160] = "";
	char sTarget[APPLICATION_MAX_PATH];
	ZIPWORK *pWork = new ZIPWORK();
	this->pView->SelectedFiles(&pWork->Sources);
	if(!pWork->Sources.Count())
	{
		delete pWork;
		return;
	}
	FilePaths::ParentOf(pWork->Sources.Get(0), pWork->sTarget);

	//Ask once for all files that exist, not for each.
	uint uExisting = 0;
	pWork->bReplace = true;
	for(uint uZip = 0; uZip < pWork->Sources.Count(); uZip++)
	{
		ZipReader Zip;
		ZIPENTRY Entry;
		if(Zip.Open(pWork->Sources.Get(uZip)) != ZIP_OK)
		{
			continue; //The work says so.
		}
		for(uint uIndex = 0; uIndex < Zip.Count(); uIndex++)
		{
			Zip.GetEntry(uIndex, &Entry);
			pWork->uTotal += Entry.uSize;
			if(!Entry.bDirectory && Zip.GetTarget(&Entry, pWork->sTarget, sTarget) && FilePaths::Exists(sTarget)
				&& !FilePaths::IsDirectory(sTarget) && uExisting++ == 0)
			{
				snprintf(sText, sizeof(sText), "\"%s\" already exists. Replace it? No skips it.", Entry.sName);
			}
		}
	}
	if(uExisting)
	{
		if(uExisting > 1)
		{
			snprintf(sText, sizeof(sText), "%u of the files already exist. Replace them? No skips them.", uExisting);
		}
		const int iAnswer = MessageBox::Show(pOwner, sText, "Extract here", MB_YESNOCANCEL, ICON_QUESTION);
		if(iAnswer != DIALOG_YES && iAnswer != DIALOG_NO)
		{
			delete pWork;
			return;
		}
		pWork->bReplace = (iAnswer == DIALOG_YES);
	}

	bool bCanceled = false;
	(void)FileJob::Run(pOwner, "Extract here", ExtractWork, pWork, &bCanceled);
	this->pView->FilesChanged(NULL);
	snprintf(sText, sizeof(sText), "%s%u %s extracted.", bCanceled ? "Canceled, " : "", pWork->uFiles, (pWork->uFiles == 1) ? "file" : "files");
	this->pView->ShowStatus(sText);
	if(pWork->uFailed)
	{
		snprintf(sText, sizeof(sText), "%u could not be extracted%s\n%s.", pWork->uFailed, (pWork->uFailed == 1) ? ":" : ". The first:",
			pWork->sError);
		MessageBox::Show(pOwner, sText, "Extract here", MB_OK, ICON_ERROR);
	}
	delete pWork;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void ZipWork(FileJob *pJob, void *pArgument)
{
	ZIPWORK *pWork = (ZIPWORK *)pArgument;
	pWork->pJob = pJob;
	pJob->SetWhat("Counting the files");
	FILEOPERATION Count;
	memset(&Count, 0, sizeof(Count));
	Count.OnProgress = FileJob::OnFile;
	Count.pUserData = pJob;
	for(uint uSource = 0; uSource < pWork->Sources.Count(); uSource++)
	{
		(void)FileSystem::CountTree(pWork->Sources.Get(uSource), &Count);
	}
	pWork->uTotal = Count.uTotal;

	pJob->SetWhat("Zipping");
	ZipWriter Zip;
	uint uError = Zip.Create(pWork->sTarget);
	for(uint uSource = 0; uSource < pWork->Sources.Count() && uError == ZIP_OK; uSource++)
	{
		uError = Zip.Add(pWork->Sources.Get(uSource), OnZip, pWork);
	}
	if(uError == ZIP_OK)
	{
		uError = Zip.Finish();
	}
	if(uError == ZIP_OK)
	{
		pWork->uFiles = Zip.Count();
		pWork->uSize = Zip.Size();
	}
	else if(uError != ZIP_CANCELLED)
	{
		char sText[APPLICATION_MAX_PATH + 128];
		snprintf(sText, sizeof(sText), "Could not make %s:\n%s.", FilePaths::NameOf(pWork->sTarget), Zip.ErrorText());
		pJob->Fail(sText);
	}
}

//What is selected, into a new zip file in the same directory.
void FileCommands::AddToZip(void)
{
	Form *pOwner = this->pView->OwnerForm();
	ZIPWORK *pWork = new ZIPWORK();
	this->pView->SelectedFiles(&pWork->Sources);
	if(!pWork->Sources.Count())
	{
		delete pWork;
		return;
	}

	//Named after the file or directory, or after the directory that several are in. A number if there is one already.
	const char *sFirst = pWork->Sources.Get(0);
	const bool bOne = pWork->Sources.Count() == 1;
	char sParent[APPLICATION_MAX_PATH];
	char sBase[FILE_MAX_NAME];
	char sName[FILE_MAX_NAME];
	FilePaths::ParentOf(sFirst, sParent);
	strncpy(sBase, FilePaths::NameOf(bOne ? sFirst : sParent), sizeof(sBase) - 1);
	sBase[sizeof(sBase) - 1] = '\0';
	const int iDot = LastIndexOf(sBase, '.');
	if(bOne && iDot > 0 && !FilePaths::IsDirectory(sFirst))
	{
		sBase[iDot] = '\0';
	}
	if(!sBase[0])
	{
		strcpy(sBase, "Files"); //In the root directory.
	}
	sBase[FILE_MAX_NAME - 12] = '\0'; //Room for the number and the extension.
	snprintf(sName, sizeof(sName), "%s" ZIP_EXTENSION, sBase);
	FilePaths::Join(pWork->sTarget, sParent, sName);
	for(int iNumber = 2; FilePaths::Exists(pWork->sTarget) && iNumber < 100; iNumber++)
	{
		snprintf(sName, sizeof(sName), "%s (%d)" ZIP_EXTENSION, sBase, iNumber);
		FilePaths::Join(pWork->sTarget, sParent, sName);
	}

	while(true)
	{
		if(!this->InputName("Add to zip", "The name of the zip file:", sName, sizeof(sName)))
		{
			delete pWork;
			return;
		}
		if(!FilePaths::HasExtension(sName, ZIP_EXTENSION) && strlen(sName) + strlen(ZIP_EXTENSION) < sizeof(sName))
		{
			strcat(sName, ZIP_EXTENSION);
		}
		FilePaths::Join(pWork->sTarget, sParent, sName);
		if(!FilePaths::Exists(pWork->sTarget))
		{
			break;
		}
		if(FilePaths::IsDirectory(pWork->sTarget))
		{
			MessageBox::Show(pOwner, "There is a directory with that name.", "Add to zip", MB_OK, ICON_WARNING);
			continue;
		}
		char sQuestion[FILE_MAX_NAME + 64];
		snprintf(sQuestion, sizeof(sQuestion), "\"%s\" already exists. Replace it?", sName);
		if(MessageBox::Show(pOwner, sQuestion, "Add to zip", MB_YESNO, ICON_QUESTION) == DIALOG_YES)
		{
			break;
		}
	}

	bool bCanceled = false;
	const bool bMade = FileJob::Run(pOwner, "Add to zip", ZipWork, pWork, &bCanceled);
	this->pView->FilesChanged(bMade ? sName : NULL);
	char sText[FILE_MAX_NAME + 64];
	if(bMade)
	{
		char sSize[24];
		FileSizeText(sSize, sizeof(sSize), pWork->uSize);
		snprintf(sText, sizeof(sText), "%s has %u %s, %s.", sName, pWork->uFiles, (pWork->uFiles == 1) ? "file" : "files", sSize);
		this->pView->ShowStatus(sText);
	}
	else if(bCanceled)
	{
		snprintf(sText, sizeof(sText), "Canceled, %s was not made.", sName);
		this->pView->ShowStatus(sText);
	}
	delete pWork;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
