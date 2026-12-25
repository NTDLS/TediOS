////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILES_CPP_
#define _FILES_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See Files.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"

#include "Files.h"

#define FILES_PER_CALL	32

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

String Files::Full(const char *sPath)
{
	char sFull[APPLICATION_MAX_PATH];
	if(!::FullPath(sPath, sFull))
	{
		FailBuild("The path is too long: %s", sPath);
	}
	return String(sFull);
}

String Files::Combine(const String &Directory, const String &Path)
{
	if(Path.IsEmpty())
	{
		return Directory;
	}
	const char *sPath = Path.Text();
	if(sPath[1] == ':')
	{
		return Full(sPath);
	}
	if(sPath[0] == '\\' || sPath[0] == '/') //On the same disk.
	{
		return Full((Directory.Start(2) + Path).Text());
	}
	return Full((Directory + "\\" + Path).Text());
}

String Files::Relative(const String &Directory, const String &Path)
{
	//The directories that both are in.
	const char *sFrom = Directory.Text();
	const char *sTo = Path.Text();
	uint uSame = 0;
	uint uAt = 0;
	for(;; uAt++)
	{
		const bool bFromEnd = sFrom[uAt] == '\0' || sFrom[uAt] == '\\';
		const bool bToEnd = sTo[uAt] == '\0' || sTo[uAt] == '\\';
		if(bFromEnd && bToEnd)
		{
			uSame = uAt;
		}
		if(sFrom[uAt] == '\0' || sTo[uAt] == '\0' || ToUpper(sFrom[uAt]) != ToUpper(sTo[uAt]))
		{
			break;
		}
	}
	if(!uSame)
	{
		return Path; //On another disk.
	}
	String Result;
	for(const char *sChar = sFrom + uSame; *sChar; sChar++)
	{
		if(*sChar == '\\')
		{
			Result += Result.IsEmpty() ? ".." : "\\..";
		}
	}
	if(sTo[uSame])
	{
		Result += Result.IsEmpty() ? "" : "\\";
		Result += sTo + uSame + 1;
	}
	return Result.IsEmpty() ? String(".") : Result;
}

String Files::Directory(const String &Path)
{
	const int iSlash = LastIndexOf(Path.Text(), '\\');
	return (iSlash < 0) ? String() : Path.Start(iSlash);
}

String Files::Name(const String &Path)
{
	return Path.From(LastIndexOf(Path.Text(), '\\') + 1);
}

String Files::Extension(const String &Path)
{
	const int iDot = LastIndexOf(Path.Text(), '.');
	return (iDot > LastIndexOf(Path.Text(), '\\')) ? Path.From(iDot) : String();
}

String Files::WithoutExtension(const String &Path)
{
	return Path.Start(Path.Length() - Extension(Path).Length());
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Files::GetInfo(const String &Path, SYSFILEINFO *pOut)
{
	return FileSystem::GetFileInfo(Path.Text(), pOut);
}

bool Files::Exists(const String &Path)
{
	SYSFILEINFO Info;
	return GetInfo(Path, &Info) && !(Info.uAttributes & FILEATTRIB_DIRECTORY);
}

bool Files::DirectoryExists(const String &Path)
{
	SYSFILEINFO Info;
	return GetInfo(Path, &Info) && (Info.uAttributes & FILEATTRIB_DIRECTORY);
}

static int ComparePaths(const String &First, const String &Second)
{
	return CompareNames(First.Text(), Second.Text());
}

List<String> Files::InDirectory(const String &Path, bool bDirectories)
{
	List<String> Found;
	SYSFILEINFO Infos[FILES_PER_CALL];
	uint uPosition = 0;
	uint uCount;
	while((uCount = FileSystem::ReadDirectory(Path.Text(), &uPosition, Infos, FILES_PER_CALL)) != 0)
	{
		if(uCount == FILE_ERROR)
		{
			FailBuild("%s: %s", FileSystem::LastErrorText(), Path.Text());
		}
		for(uint uFile = 0; uFile < uCount; uFile++)
		{
			const char *sName = Infos[uFile].sName;
			if(((Infos[uFile].uAttributes & FILEATTRIB_DIRECTORY) != 0) == bDirectories && strcmp(sName, ".") != 0 && strcmp(sName, "..") != 0)
			{
				Found.Add(Path + "\\" + sName);
			}
		}
	}
	Found.Sort(ComparePaths);
	return Found;
}

List<String> Files::InTree(const String &Path, bool bDirectories)
{
	List<String> Found = InDirectory(Path, bDirectories);
	const List<String> Inner = InDirectory(Path, true);
	for(uint uDirectory = 0; uDirectory < Inner.Count(); uDirectory++)
	{
		Found.Add(InTree(Inner[uDirectory], bDirectories));
	}
	return Found;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Files::MakeDirectory(const String &Path)
{
	if(DirectoryExists(Path))
	{
		return;
	}
	const String Outer = Directory(Path);
	if(Outer.Length() > 2)
	{
		MakeDirectory(Outer);
	}
	if(!FileSystem::CreateDirectory(Path.Text()) && !DirectoryExists(Path)) //Another thread can have made it.
	{
		FailBuild("%s: %s", FileSystem::LastErrorText(), Path.Text());
	}
}

void Files::Delete(const String &Path)
{
	if(Exists(Path) && !FileSystem::DeleteFile(Path.Text()))
	{
		FailBuild("%s: %s", FileSystem::LastErrorText(), Path.Text());
	}
}

void Files::Copy(const String &From, const String &To)
{
	FILEOPERATION Operation;
	memset(&Operation, 0, sizeof(Operation));
	if(!FileSystem::CopyFile(From.Text(), To.Text(), &Operation))
	{
		FailBuild("%s: %s", FileSystem::ErrorText(Operation.uError), Operation.sPath);
	}
}

void Files::CopyIfChanged(const String &From, const String &To)
{
	SYSFILEINFO Source, Target;
	if(GetInfo(From, &Source) && GetInfo(To, &Target) && Source.uSize == Target.uSize && TimeNumber(&Source.Modified) == TimeNumber(&Target.Modified))
	{
		return;
	}
	Copy(From, To);
	if(GetInfo(From, &Source))
	{
		(void)FileSystem::SetFileTime(To.Text(), &Source.Modified);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

byte *Files::ReadAll(const String &Path, uint *pBytes)
{
	File Input;
	if(!Input.Open(Path.Text(), FILE_READ))
	{
		FailBuild("%s: %s", FileSystem::LastErrorText(), Path.Text());
	}
	const uint uSize = (uint)Input.Size();
	byte *pData = (byte *)malloc(uSize + 1);
	if(!pData)
	{
		FailBuild("There is not enough memory for %s.", Path.Text());
	}
	if(Input.Read(pData, uSize) != uSize)
	{
		FailBuild("%s: %s", FileSystem::LastErrorText(), Path.Text());
	}
	pData[uSize] = '\0';
	*pBytes = uSize;
	return pData;
}

String Files::ReadText(const String &Path)
{
	uint uBytes;
	char *pData = (char *)ReadAll(Path, &uBytes);
	const String Text(pData, uBytes);
	free(pData);
	return Text;
}

List<String> Files::ReadLines(const String &Path)
{
	List<String> Lines;
	uint uBytes;
	char *pData = (char *)ReadAll(Path, &uBytes);
	const char *pLine = pData;
	const char *pEnd = pData + uBytes;
	while(pLine < pEnd)
	{
		const char *pNext = pLine;
		while(pNext < pEnd && *pNext != '\n')
		{
			pNext++;
		}
		Lines.Add(String(pLine, pNext - pLine - ((pNext > pLine && pNext[-1] == '\r') ? 1 : 0)));
		pLine = pNext + 1;
	}
	free(pData);
	return Lines;
}

void Files::WriteText(const String &Path, const String &Text)
{
	File Output;
	if(!Output.Open(Path.Text(), FILE_WRITE | FILE_CREATE | FILE_TRUNCATE) || Output.Write(Text.Text(), Text.Length()) != Text.Length())
	{
		FailBuild("%s: %s", FileSystem::LastErrorText(), Path.Text());
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ui64 Files::TimeNumber(const SYSFILETIME *pTime)
{
	return ((ui64)pTime->uYear << 40) | ((ui64)pTime->uMonth << 32) | ((ui64)pTime->uDay << 24) | ((ui64)pTime->uHour << 16)
		| ((ui64)pTime->uMinute << 8) | pTime->uSecond;
}

ui64 Files::CurrentTime(void)
{
	//The date can change between the two.
	SystemDate Date, After;
	SystemTime Time;
	do
	{
		GetDate(&Date);
		GetTime(&Time);
		GetDate(&After);
	} while(Date.Date != After.Date);
	SYSFILETIME Now;
	memset(&Now, 0, sizeof(Now));
	Now.uYear = (ushort)Date.Year;
	Now.uMonth = (byte)Date.Month;
	Now.uDay = (byte)Date.Date;
	Now.uHour = (byte)Time.Hour;
	Now.uMinute = (byte)Time.Minute;
	Now.uSecond = (byte)Time.Second;
	return TimeNumber(&Now);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
