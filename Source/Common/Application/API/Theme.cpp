////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_THEME_CPP_
#define _API_THEME_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Theme.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../STDLib.H"
#include "../../String.H"
#include "../../sprintf.H"
#include "Heap.h"
#include "FileSystem.h"
#include "Applications.h"
#include "SettingsFile.h"
#include "Theme.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define THEME_DEFAULT	"Light"

#define THEME_ENTRY(uName, sName, uLight)	sName,
static const char * const gNames[THEME_COLOR_COUNT] = { THEME_COLOR_LIST(THEME_ENTRY) };
#undef THEME_ENTRY

#define THEME_ENTRY(uName, sName, uLight)	uLight,
static const uint gLight[THEME_COLOR_COUNT] = { THEME_COLOR_LIST(THEME_ENTRY) };
static uint gColors[THEME_COLOR_COUNT] = { THEME_COLOR_LIST(THEME_ENTRY) };		//The ones that are used now.
#undef THEME_ENTRY

//What gColors was made from.
static bool gLoaded;
static char gTheme[PREFERENCES_VALUE_SIZE];
static char gAccent[PREFERENCES_VALUE_SIZE];
static ui64 gFileSize;
static SYSFILETIME gFileTime;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint Theme::Value(uint uIndex)
{
	return (uIndex < THEME_COLOR_COUNT) ? gColors[uIndex] : 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//From uFrom to uTo, iPercent of 100 being all uTo.
static uint Mix(uint uFrom, uint uTo, uint uPercent)
{
	uint uColor = 0;
	for(uint uShift = 0; uShift <= 16; uShift += 8)
	{
		const uint uPart = ((uFrom >> uShift) & 0xFF) * (100 - uPercent) + ((uTo >> uShift) & 0xFF) * uPercent;
		uColor |= ((uPart + 50) / 100) << uShift;
	}
	return uColor;
}

//Black or white, what can be read on this color.
static uint TextOn(uint uColor)
{
	const uint uLight = ((uColor >> 16) & 0xFF) * 299 + ((uColor >> 8) & 0xFF) * 587 + (uColor & 0xFF) * 114;
	return (uLight > 150000) ? 0x000000 : 0xFFFFFF;
}

//The user chose a color of their own for what is selected: it replaces the colors of the theme that go with that.
static void ApplyAccent(uint *pColors, uint uAccent)
{
	pColors[THEME_SELECT] = uAccent;
	pColors[THEME_SELECT_TEXT] = TextOn(uAccent);
	pColors[THEME_SELECT_DIM] = Mix(pColors[THEME_CONTENT], uAccent, 20);
	pColors[THEME_MENU_HOT] = Mix(pColors[THEME_CONTENT], uAccent, 40);
	pColors[THEME_BUTTON_HOT] = Mix(pColors[THEME_BUTTON], uAccent, 15);
	pColors[THEME_BUTTON_PRESSED] = Mix(pColors[THEME_BUTTON], uAccent, 35);
	const uint uTitle = Mix(uAccent, 0x000000, 28);
	pColors[THEME_TITLE] = uTitle;
	pColors[THEME_TITLE_TEXT] = TextOn(uTitle);
	pColors[THEME_TITLE_HOT] = Mix(uTitle, TextOn(uTitle), 14);
	pColors[THEME_TITLE_PRESSED] = Mix(uTitle, 0x000000, 28);
}

//Changes the colors that the file has. Nothing if there is no such file.
static void LoadFile(const char *sPath, uint *pColors)
{
	char *sText = SettingsFile::Read(sPath);
	if(!sText)
	{
		return;
	}
	char *pNext = sText, *sName, *sValue;
	while(SettingsFile::Next(&pNext, &sName, &sValue))
	{
		for(uint uColor = 0; uColor < THEME_COLOR_COUNT; uColor++)
		{
			if(strcmp(gNames[uColor], sName) == 0)
			{
				SettingsFile::ParseColor(sValue, &pColors[uColor]); //A mistake keeps the light color.
				break;
			}
		}
	}
	delete [] sText;
}

//The name of a file, and not a path to somewhere else.
static bool IsFileName(const char *sName)
{
	return *sName && IndexOf(sName, '\\') < 0 && IndexOf(sName, '/') < 0 && IndexOf(sName, ':') < 0;
}

bool Theme::Refresh(const Preferences *pPrefs, bool bAlways)
{
	const char *sTheme = pPrefs->Get("theme", THEME_DEFAULT);
	const char *sAccent = pPrefs->Get("accent", "");
	char sName[APPLICATION_MAX_PATH];
	char sPath[APPLICATION_MAX_PATH];
	SYSFILEINFO Info;
	snprintf(sName, sizeof(sName), THEME_DIRECTORY "\\%s" THEME_EXTENSION, sTheme);
	const bool bFound = IsFileName(sTheme) && FindSystemFile(sName, sPath) && FileSystem::GetFileInfo(sPath, &Info);
	if(!bFound)
	{
		memset(&Info, 0, sizeof(Info));
	}
	if(gLoaded && !bAlways && strcmp(sTheme, gTheme) == 0 && strcmp(sAccent, gAccent) == 0 && Info.uSize == gFileSize
		&& memcmp(&Info.Modified, &gFileTime, sizeof(gFileTime)) == 0)
	{
		return false;
	}
	gLoaded = true;
	strcpy(gTheme, sTheme);
	strcpy(gAccent, sAccent);
	gFileSize = Info.uSize;
	gFileTime = Info.Modified;

	uint uColors[THEME_COLOR_COUNT];
	uint uAccent;
	memcpy(uColors, gLight, sizeof(uColors));
	if(bFound)
	{
		LoadFile(sPath, uColors);
	}
	if(SettingsFile::ParseColor(sAccent, &uAccent))
	{
		ApplyAccent(uColors, uAccent);
	}
	const bool bChanged = memcmp(uColors, gColors, sizeof(gColors)) != 0;
	memcpy(gColors, uColors, sizeof(gColors)); //Another thread can draw meanwhile: everything is drawn again after this.
	return bChanged;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint Theme::List(THEMEINFO *pOut, uint uMaxCount)
{
	char sDirectory[APPLICATION_MAX_PATH];
	char sPath[APPLICATION_MAX_PATH];
	if(!FindSystemFile(THEME_DIRECTORY, sDirectory))
	{
		return 0;
	}
	uint uFiles = 0;
	snprintf(sPath, sizeof(sPath), "%s\\*" THEME_EXTENSION, sDirectory);
	SYSFILEINFO *pFiles = FileSystem::ListMatches(sPath, &uFiles);
	uint uCount = 0;
	for(uint uFile = 0; pFiles && uFile < uFiles && uCount < uMaxCount; uFile++)
	{
		const uint uLength = strlen(pFiles[uFile].sName) - strlen(THEME_EXTENSION);
		if((pFiles[uFile].uAttributes & FILEATTRIB_DIRECTORY) || uLength == 0 || uLength >= sizeof(pOut->sFile))
		{
			continue;
		}
		THEMEINFO *pInfo = &pOut[uCount++];
		memcpy(pInfo->sFile, pFiles[uFile].sName, uLength);
		pInfo->sFile[uLength] = '\0';
		strcpy(pInfo->sName, pInfo->sFile);

		snprintf(sPath, sizeof(sPath), "%s\\%s", sDirectory, pFiles[uFile].sName);
		char *sText = SettingsFile::Read(sPath);
		char *pNext = sText, *sName, *sValue;
		while(sText && SettingsFile::Next(&pNext, &sName, &sValue))
		{
			if(strcmp(sName, "name") == 0 && *sValue)
			{
				snprintf(pInfo->sName, sizeof(pInfo->sName), "%s", sValue);
			}
		}
		delete [] sText;
	}
	free(pFiles);
	return uCount;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
