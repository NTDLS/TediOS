////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_TEXTFILE_CPP_
#define _FORMS_TEXTFILE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of TextFile.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../sprintf.H"
#include "TextFile.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define WRITE_BUFFER_SIZE	32768

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool TextFile::Load(TextEditor *pEditor, const char *sPath, uint uMaxSize, char *sWhy)
{
	SYSFILEINFO Info;
	if(!FileSystem::GetFileInfo(sPath, &Info))
	{
		snprintf(sWhy, TEXTFILE_WHY_SIZE, "%s could not be opened: %s.", sPath, FileSystem::LastErrorText());
		return false;
	}
	if(Info.uAttributes & FILEATTRIB_DIRECTORY)
	{
		snprintf(sWhy, TEXTFILE_WHY_SIZE, "%s is a directory.", sPath);
		return false;
	}
	if(Info.uSize > uMaxSize)
	{
		snprintf(sWhy, TEXTFILE_WHY_SIZE, "%s is too large, it can be up to %d MB.", sPath, uMaxSize / (1024 * 1024));
		return false;
	}

	char *pBuffer = (char *)malloc(Info.uSize + 1);
	File Input;
	uint uRead = 0;
	if(pBuffer && Input.Open(sPath, FILE_READ))
	{
		while(uRead < Info.uSize)
		{
			const uint uBytes = Input.Read(pBuffer + uRead, (uint)(Info.uSize - uRead));
			if(uBytes == 0 || uBytes == FILE_ERROR)
			{
				break;
			}
			uRead += uBytes;
		}
	}

	bool bOK = false;
	if(pBuffer && (!Input.IsOpen() || uRead != Info.uSize))
	{
		snprintf(sWhy, TEXTFILE_WHY_SIZE, "%s could not be read: %s.", sPath, FileSystem::LastErrorText());
	}
	else if(!pBuffer || !pEditor->LoadText(pBuffer, (int)Info.uSize))
	{
		snprintf(sWhy, TEXTFILE_WHY_SIZE, "There is not enough memory for %s.", sPath);
	}
	else{
		bOK = true;
	}
	free(pBuffer);
	return bOK;
}

bool TextFile::Save(TextEditor *pEditor, const char *sPath, char *sWhy, uint *pBytes)
{
	TextDocument *pDoc = pEditor->Document();
	char *pBuffer = (char *)malloc(WRITE_BUFFER_SIZE);
	if(!pBuffer)
	{
		snprintf(sWhy, TEXTFILE_WHY_SIZE, "There is not enough memory to save.");
		return false;
	}
	//The new file gets the name of the old one when it is complete, so a full disk does not lose the old one.
	char sTemporary[APPLICATION_MAX_PATH];
	File Output;
	if(!FileSystem::MakeTemporary(sPath, sTemporary) || !Output.Open(sTemporary, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE))
	{
		free(pBuffer);
		snprintf(sWhy, TEXTFILE_WHY_SIZE, "%s could not be saved: %s.", sPath, FileSystem::LastErrorText());
		return false;
	}

	const char *sBreak = pDoc->UsesCRLF() ? "\r\n" : "\n";
	const int iBreak = strlen(sBreak);
	bool bOK = true;
	uint uTotal = 0;
	int iUsed = 0;
	for(int iLine = 0; iLine < pDoc->LineCount() && bOK; iLine++)
	{
		//Each line, and then its line break, in parts that fit the buffer.
		for(int iPart = 0; iPart < 2 && bOK; iPart++)
		{
			const char *pText = (iPart == 0) ? pDoc->LineText(iLine) : sBreak;
			int iLength = (iPart == 0) ? pDoc->LineLength(iLine) : (iLine < pDoc->LineCount() - 1) ? iBreak : 0;
			while(iLength > 0 && bOK)
			{
				const int iCopy = (iLength < WRITE_BUFFER_SIZE - iUsed) ? iLength : WRITE_BUFFER_SIZE - iUsed;
				memcpy(pBuffer + iUsed, pText, iCopy);
				iUsed += iCopy;
				pText += iCopy;
				iLength -= iCopy;
				if(iUsed == WRITE_BUFFER_SIZE)
				{
					bOK = Output.Write(pBuffer, iUsed) == (uint)iUsed;
					uTotal += iUsed;
					iUsed = 0;
				}
			}
		}
	}
	if(bOK && iUsed > 0)
	{
		bOK = Output.Write(pBuffer, iUsed) == (uint)iUsed;
		uTotal += iUsed;
	}
	free(pBuffer);
	if(!bOK)
	{
		snprintf(sWhy, TEXTFILE_WHY_SIZE, "%s could not be saved: %s.", sPath, FileSystem::LastErrorText());
		Output.Close();
		FileSystem::DeleteFile(sTemporary);
		return false;
	}
	Output.Close();
	if(!FileSystem::Replace(sTemporary, sPath))
	{
		snprintf(sWhy, TEXTFILE_WHY_SIZE, "%s could not be saved: %s.", sPath, FileSystem::LastErrorText());
		SYSFILEINFO Info;
		if(FileSystem::GetFileInfo(sPath, &Info))
		{
			FileSystem::DeleteFile(sTemporary); //Not when the old file is gone: it is the only one then.
		}
		return false;
	}
	pEditor->SetSaved();
	if(pBytes)
	{
		*pBytes = uTotal;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
