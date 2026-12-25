////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _VISUALDEV_FILETOOLS_CPP_
#define _VISUALDEV_FILETOOLS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    FileTools, see FileTools.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/String.H"
#include "../../../../Common/Application/API.h"

#include "../../../ApplicationBuilder/Source/Files.h"
#include "FileTools.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_TEXT	(16 * 1024 * 1024)
#define ENTRIES		32		//Of a directory, read at once.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool Fail(String *pWhy, const String &Path, const char *sWhat)
{
	*pWhy = Path + sWhat + FileSystem::LastErrorText() + ".";
	return false;
}

bool FileTools::ReadText(const String &Path, String *pOut, String *pWhy)
{
	SYSFILEINFO Info;
	File Input;
	if(!FileSystem::GetFileInfo(Path.Text(), &Info) || Info.uSize > MAX_TEXT || !Input.Open(Path.Text(), FILE_READ))
	{
		return Fail(pWhy, Path, " could not be opened: ");
	}
	char *pText = (char *)malloc((size_t)Info.uSize + 1);
	const uint uSize = (uint)Info.uSize;
	uint uRead = 0;
	while(pText && uRead < uSize)
	{
		const uint uBytes = Input.Read(pText + uRead, uSize - uRead);
		if(uBytes == 0 || uBytes == FILE_ERROR)
		{
			break;
		}
		uRead += uBytes;
	}
	const bool bOK = pText && uRead == uSize;
	if(bOK)
	{
		*pOut = String(pText, uSize);
	}
	free(pText);
	return bOK ? true : Fail(pWhy, Path, " could not be read: ");
}

bool FileTools::WriteText(const String &Path, const String &Text, String *pWhy)
{
	File Output;
	if(!Output.Open(Path.Text(), FILE_WRITE | FILE_CREATE | FILE_TRUNCATE) || Output.Write(Text.Text(), Text.Length()) != Text.Length())
	{
		return Fail(pWhy, Path, " could not be written: ");
	}
	return true;
}

bool FileTools::MakeDirectory(const String &Path, String *pWhy)
{
	SYSFILEINFO Info;
	if(Path.Length() <= 3 || FileSystem::GetFileInfo(Path.Text(), &Info))
	{
		return true;
	}
	if(!MakeDirectory(Files::Directory(Path), pWhy))
	{
		return false;
	}
	return FileSystem::CreateDirectory(Path.Text()) ? true : Fail(pWhy, Path, " could not be created: ");
}

static int CompareStrings(const String &First, const String &Second)
{
	return CompareNames(First.Text(), Second.Text());
}

void FileTools::ListDirectory(const String &Path, bool bDirectories, List<String> *pOut)
{
	SYSFILEINFO *pEntries = (SYSFILEINFO *)malloc(ENTRIES * sizeof(SYSFILEINFO));
	List<String> Names;
	uint uPosition = 0;
	uint uCount;
	while(pEntries && (uCount = FileSystem::ReadDirectory(Path.Text(), &uPosition, pEntries, ENTRIES)) != 0 && uCount <= ENTRIES)
	{
		for(uint uEntry = 0; uEntry < uCount; uEntry++)
		{
			const char *sName = pEntries[uEntry].sName;
			const bool bDirectory = (pEntries[uEntry].uAttributes & FILEATTRIB_DIRECTORY) != 0;
			if(bDirectory == bDirectories && strcmp(sName, ".") != 0 && strcmp(sName, "..") != 0)
			{
				Names.Add(String(sName));
			}
		}
	}
	free(pEntries);
	Names.Sort(CompareStrings);
	pOut->Add(Names);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
