////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _IMAGEFILES_CPP_
#define _IMAGEFILES_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See ImageFiles.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"

#include "../../ApplicationBuilder/Source/Files.h"
#include "ImageFiles.h"

#define CD_MAX_NAME		95	//FILE_MAX_NAME without the 0.

const char *const BootFiles[BOOT_FILES] = { "apps\\shell.bxe", "system\\libraries\\tedios.bxl" };

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ImageItem::ImageItem(void)
{
	this->bDirectory = false;
	this->uStart = 0;
	this->uSize = 0;
	this->pParent = NULL;
	this->uNumber = 0;
}

byte *ImageItem::Load(void) const
{
	uint uBytes;
	byte *pData = Files::ReadAll(this->Source, &uBytes);
	if(uBytes != this->uSize)
	{
		FailBuild("%s was changed while the image was made.", this->Source.Text());
	}
	return pData;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ImageFiles::ImageFiles(const List<String> &Sources, bool bForCd)
{
	ImageItem *pRoot = new ImageItem();
	pRoot->bDirectory = true;
	pRoot->uNumber = 1;
	pRoot->Sources = Sources;
	this->Directories.Add(pRoot);

	//The list grows while this reads the directories.
	for(uint uDirectory = 0; uDirectory < this->Directories.Count(); uDirectory++)
	{
		ImageItem *pDirectory = this->Directories[uDirectory];
		this->ReadDirectory(pDirectory, bForCd);
		for(uint uItem = 0; uItem < pDirectory->Items.Count(); uItem++)
		{
			ImageItem *pItem = pDirectory->Items[uItem];
			if(pItem->bDirectory)
			{
				this->Directories.Add(pItem);
				pItem->uNumber = this->Directories.Count();
			}
			else{
				this->AllFiles.Add(pItem);
			}
		}
	}
}

ImageItem *ImageFiles::GetFile(const char *sPath)
{
	for(uint uFile = 0; uFile < this->AllFiles.Count(); uFile++)
	{
		if(this->AllFiles[uFile]->Path.Is(sPath))
		{
			return this->AllFiles[uFile];
		}
	}
	FailBuild("The boot loader needs %s, which is not there.", sPath);
}

static int CompareItems(ImageItem *const &pFirst, ImageItem *const &pSecond)
{
	return strcmp(pFirst->Name.Text(), pSecond->Name.Text());
}

void ImageFiles::ReadDirectory(ImageItem *pDirectory, bool bForCd)
{
	for(uint uSource = 0; uSource < pDirectory->Sources.Count(); uSource++)
	{
		if(!Files::DirectoryExists(pDirectory->Sources[uSource]))
		{
			FailBuild("There is no directory %s", pDirectory->Sources[uSource].Text());
		}
		for(uint uKind = 0; uKind < 2; uKind++)
		{
			const List<String> Found = Files::InDirectory(pDirectory->Sources[uSource], uKind == 1);
			for(uint uItem = 0; uItem < Found.Count(); uItem++)
			{
				this->AddItem(pDirectory, Found[uItem], uKind == 1, bForCd);
			}
		}
	}
	pDirectory->Items.Sort(CompareItems);
}

//Letters, digits, "_", "-", "+" and dots. ISO 9660 has none of the last three and only 30 characters, but the CD driver of TediOS and other systems
//	read them.
static bool IsCdName(const String &Name)
{
	for(const char *sChar = Name.Text(); *sChar; sChar++)
	{
		const char cChar = *sChar;
		if(!((cChar >= 'a' && cChar <= 'z') || (cChar >= '0' && cChar <= '9') || cChar == '_' || cChar == '-' || cChar == '+' || cChar == '.'))
		{
			return false;
		}
	}
	return Name.Length() <= CD_MAX_NAME;
}

void ImageFiles::AddItem(ImageItem *pDirectory, const String &Source, bool bDirectory, bool bForCd)
{
	const String DisplayName = Files::Name(Source);
	String Name;
	for(const char *sChar = DisplayName.Text(); *sChar; sChar++)
	{
		Name += (char)((*sChar >= 'A' && *sChar <= 'Z') ? *sChar + ('a' - 'A') : *sChar);
	}
	const String Path = pDirectory->pParent ? pDirectory->Path + "\\" + Name : Name;
	if(bForCd && !IsCdName(Name))
	{
		printf("  Warning: the CD does not have this %s, the name is not valid on it: %s\n", bDirectory ? "directory and everything in it" : "file",
			Path.Text());
		return;
	}

	//The same directory in two places becomes one directory.
	for(uint uItem = 0; uItem < pDirectory->Items.Count(); uItem++)
	{
		ImageItem *pItem = pDirectory->Items[uItem];
		if(pItem->Name.Is(Name.Text()))
		{
			if(!bDirectory || !pItem->bDirectory)
			{
				FailBuild("There are two files with this name: %s", Path.Text());
			}
			pItem->Sources.Add(Source);
			return;
		}
	}

	ImageItem *pItem = new ImageItem();
	pItem->Name = Name;
	pItem->DisplayName = DisplayName;
	pItem->Path = Path;
	pItem->bDirectory = bDirectory;
	if(bDirectory)
	{
		pItem->pParent = pDirectory;
		pItem->Sources.Add(Source);
	}
	else{
		SYSFILEINFO Info;
		if(!Files::GetInfo(Source, &Info) || Info.uSize >= 0xFFFFFFFFu)
		{
			FailBuild("%s can not be on an image.", Source.Text());
		}
		pItem->uSize = (uint)Info.uSize;
		pItem->Source = Source;
	}
	pDirectory->Items.Add(pItem);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
