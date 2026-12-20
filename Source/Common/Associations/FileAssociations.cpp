////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _ASSOCIATIONS_FILEASSOCIATIONS_CPP_
#define _ASSOCIATIONS_FILEASSOCIATIONS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"
#include "../Application/API.h"
#include "../Text/TextParser.h"
#include "FileAssociations.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ASSOCIATIONS_DIRECTORY	"System"
#define ASSOCIATIONS_FILE	ASSOCIATIONS_DIRECTORY "\\Associations.yaml"

static const char sHeader[] =
	"# Which applications open which files, for Desktop and Explore. It is read each time a file is opened, so a change works at once.\r\n"
	"# The first application opens the file, all of them are in the menu \"Open with\". The form \"Open with\" writes this file again when it\r\n"
	"# remembers a choice, without comments that were added. See Documentation/Libraries/Associations.md.\r\n"
	"\r\n"
	"associations:\r\n";

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static const char *NameOf(const char *sPath)
{
	return sPath + LastIndexOf(sPath, '\\') + 1;
}

const char *FileAssociations::ExtensionOf(const char *sFile)
{
	const char *sName = NameOf(sFile);
	const int iDot = LastIndexOf(sName, '.');
	return (iDot < 0) ? "" : sName + iDot + 1;
}

const DataNode *FileAssociations::FirstValue(const DataNode *pNode)
{
	return !pNode ? NULL : (pNode->Kind() == DATA_VALUE) ? pNode : pNode->First();
}

const DataNode *FileAssociations::NextValue(const DataNode *pNode, const DataNode *pValue)
{
	return (pValue == pNode) ? NULL : pValue->Next();
}

//A value of "extensions:" is this extension, with or without its dot.
static bool IsExtension(const DataNode *pValue, const char *sExtension)
{
	const char *sText = pValue->Text();
	return sText && strcmpi((sText[0] == '.') ? sText + 1 : sText, sExtension) == 0;
}

const DataNode *FileAssociations::ApplicationsFor(const DataDocument *pDocument, const char *sFile)
{
	const char *sExtension = ExtensionOf(sFile);
	const DataNode *pList = sExtension[0] ? pDocument->Find("associations") : NULL;
	for(const DataNode *pItem = pList ? pList->First() : NULL; pItem; pItem = pItem->Next())
	{
		const DataNode *pApplications = pItem->Child("applications");
		const DataNode *pExtensions = pItem->Child("extensions");
		const DataNode *pApplication = FirstValue(pApplications);
		if(!pApplication || !pApplication->Text())
		{
			continue;
		}
		for(const DataNode *pValue = FirstValue(pExtensions); pValue; pValue = NextValue(pExtensions, pValue))
		{
			if(IsExtension(pValue, sExtension))
			{
				return pApplications;
			}
		}
	}
	return NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FileAssociations::Load(DataDocument *pDocument, char *sWhy)
{
	char sPath[APPLICATION_MAX_PATH];
	sWhy[0] = '\0';
	if(!FindSystemFile(ASSOCIATIONS_FILE, sPath))
	{
		pDocument->Clear();
		return true;
	}
	if(pDocument->Load(sPath))
	{
		return true;
	}
	if(pDocument->ErrorLine())
	{
		snprintf(sWhy, ASSOCIATIONS_WHY_SIZE, "%s: %s, line %u.", sPath, pDocument->ErrorText(), pDocument->ErrorLine());
	}
	else{
		snprintf(sWhy, ASSOCIATIONS_WHY_SIZE, "%s: %s.", sPath, pDocument->ErrorText());
	}
	return false;
}

bool FileAssociations::Find(const char *sFile, char *sOut, char *sWhy)
{
	DataDocument Document;
	if(!Load(&Document, sWhy))
	{
		return false;
	}
	const DataNode *pApplications = ApplicationsFor(&Document, sFile);
	if(!pApplications)
	{
		return false;
	}
	const char *sApplication = FirstValue(pApplications)->Text();
	if(!FindInstalledApplication(sApplication, sOut))
	{
		snprintf(sWhy, ASSOCIATIONS_WHY_SIZE, "The app for %s, \"%s\", is not there.", NameOf(sFile), sApplication);
		return false;
	}
	return true;
}

bool FileAssociations::SameApplication(const char *sOne, const char *sOther)
{
	char sOnePath[APPLICATION_MAX_PATH];
	char sOtherPath[APPLICATION_MAX_PATH];
	return strcmpi(sOne, sOther) == 0 || (FindInstalledApplication(sOne, sOnePath) && FindInstalledApplication(sOther, sOtherPath)
		&& strcmpi(sOnePath, sOtherPath) == 0);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Writing it:

static bool AddText(DataText *pOut, const char *sText)
{
	return pOut->Add(sText, strlen(sText));
}

//One more value of "[a, b". In quotes when it has more than letters, digits, _, - and dots, or would read as something else.
static bool AddValue(DataText *pOut, const char *sText)
{
	bool bQuotes = !sText[0] || sText[0] == '-' || strcmpi(sText, "null") == 0;
	for(const char *pChar = sText; *pChar; pChar++)
	{
		const char c = *pChar;
		bQuotes = bQuotes || !((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.');
	}
	bool bOk = AddText(pOut, (pOut->uLength == 0) ? "[" : ", ") && (!bQuotes || pOut->Add('\''));
	for(const char *pChar = sText; *pChar && bOk; pChar++)
	{
		bOk = pOut->Add(*pChar) && (*pChar != '\'' || pOut->Add('\''));	//A ' in the quotes is written twice.
	}
	return bOk && (!bQuotes || pOut->Add('\''));
}

//Adds the values of pNode, except sExtension or sApplication, which can be NULL.
static bool AddValues(DataText *pOut, const DataNode *pNode, const char *sExtension, const char *sApplication)
{
	bool bOk = true;
	for(const DataNode *pValue = FileAssociations::FirstValue(pNode); pValue && bOk; pValue = FileAssociations::NextValue(pNode, pValue))
	{
		if(pValue->Text() && !(sExtension && IsExtension(pValue, sExtension))
			&& !(sApplication && FileAssociations::SameApplication(pValue->Text(), sApplication)))
		{
			bOk = AddValue(pOut, pValue->Text());
		}
	}
	return bOk;
}

static bool AddAssociation(DataText *pOut, const DataText *pExtensions, const DataText *pApplications)
{
	return AddText(pOut, "  - extensions: ") && pOut->Add(pExtensions->sText, pExtensions->uLength)
		&& AddText(pOut, "]\r\n    applications: ") && pOut->Add(pApplications->sText, pApplications->uLength) && AddText(pOut, "]\r\n");
}

//The whole file, with pNew as the applications for the extension. It goes to the first association with the same applications, or else to
//	one of its own at the end.
static bool MakeFile(DataText *pOut, const DataDocument *pDocument, const char *sExtension, const DataText *pNew)
{
	bool bAdded = false;
	bool bOk = AddText(pOut, sHeader);
	const DataNode *pList = pDocument->Find("associations");
	for(const DataNode *pItem = pList ? pList->First() : NULL; pItem && bOk; pItem = pItem->Next())
	{
		DataText Extensions;
		DataText Applications;
		Extensions.Init();
		Applications.Init();
		bOk = AddValues(&Extensions, pItem->Child("extensions"), sExtension, NULL) && AddValues(&Applications, pItem->Child("applications"), NULL, NULL);
		if(bOk && !bAdded && Applications.uLength == pNew->uLength && strncmp(Applications.sText, pNew->sText, pNew->uLength) == 0)
		{
			bAdded = true;
			bOk = AddValue(&Extensions, sExtension);
		}
		if(bOk && Extensions.uLength && Applications.uLength)
		{
			bOk = AddAssociation(pOut, &Extensions, &Applications);
		}
		Extensions.Free();
		Applications.Free();
	}
	if(bOk && !bAdded)
	{
		DataText Extensions;
		Extensions.Init();
		bOk = AddValue(&Extensions, sExtension) && AddAssociation(pOut, &Extensions, pNew);
		Extensions.Free();
	}
	return bOk;
}

//To a temporary file first, so the old one stays when the disk is full. NULL, or what went wrong.
static const char *WriteText(const char *sPath, const DataText *pText)
{
	char sTemporary[APPLICATION_MAX_PATH];
	if(!FileSystem::MakeTemporary(sPath, sTemporary))
	{
		return "The path is too long";
	}
	File Output;
	if(!Output.Open(sTemporary, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE))
	{
		return FileSystem::LastErrorText();
	}
	const bool bWritten = Output.Write(pText->sText, pText->uLength) == pText->uLength;
	Output.Close();
	if(!bWritten || !FileSystem::Replace(sTemporary, sPath))
	{
		const char *sError = FileSystem::LastErrorText();
		FileSystem::DeleteFile(sTemporary);
		return sError;
	}
	return NULL;
}

bool FileAssociations::SetDefault(const char *sFile, const char *sApplication, char *sWhy)
{
	DataDocument Document;
	if(!Load(&Document, sWhy))
	{
		return false;	//One with a mistake is not replaced.
	}
	char sExtension[FILE_MAX_NAME];
	snprintf(sExtension, sizeof(sExtension), "%s", ExtensionOf(sFile));
	if(!sExtension[0])
	{
		snprintf(sWhy, ASSOCIATIONS_WHY_SIZE, "%s has no extension.", NameOf(sFile));
		return false;
	}
	for(char *pChar = sExtension; *pChar; pChar++)
	{
		*pChar = (*pChar >= 'A' && *pChar <= 'Z') ? *pChar + 'a' - 'A' : *pChar;
	}
	const DataNode *pOld = ApplicationsFor(&Document, sFile);
	if(pOld && SameApplication(FirstValue(pOld)->Text(), sApplication))
	{
		return true;	//It is the first one already.
	}

	//Next to the other files of System, when there is no file yet.
	char sPath[APPLICATION_MAX_PATH];
	if(!FindSystemFile(ASSOCIATIONS_FILE, sPath))
	{
		if(!FindSystemFile(ASSOCIATIONS_DIRECTORY, sPath) || strlen(sPath) + sizeof(ASSOCIATIONS_FILE) > sizeof(sPath))
		{
			snprintf(sWhy, ASSOCIATIONS_WHY_SIZE, "There is no directory " ASSOCIATIONS_DIRECTORY ".");
			return false;
		}
		strcat(sPath, ASSOCIATIONS_FILE + sizeof(ASSOCIATIONS_DIRECTORY) - 1);
	}

	DataText Applications;
	DataText Text;
	Applications.Init();
	Text.Init();
	const bool bMade = AddValue(&Applications, sApplication) && AddValues(&Applications, pOld, NULL, sApplication)
		&& MakeFile(&Text, &Document, sExtension, &Applications);
	const char *sError = bMade ? WriteText(sPath, &Text) : "There is not enough memory";
	if(sError)
	{
		snprintf(sWhy, ASSOCIATIONS_WHY_SIZE, "%s: %s.", sPath, sError);
	}
	Applications.Free();
	Text.Free();
	return !sError;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
