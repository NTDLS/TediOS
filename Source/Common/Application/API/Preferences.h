////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_PREFERENCES_H_
#define _API_PREFERENCES_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Preferences: the settings of the user that all applications share, like how the time is displayed. They are lines "name: value" in
        "System\Preferences.yaml". The Preferences window of Desktop changes them. The settings of one application are in AppSettings.

            Preferences Prefs;						//Reads the file.
            char sTime[PREFERENCES_TEXT_SIZE];
            Prefs.FormatTime(&Time, false, sTime, sizeof(sTime));	//"04:47 PM"

    An application with forms has one already: Application::Prefs(). It reads the file again when the preferences change.

    See Documentation/API/Preferences.md for the names.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SystemCall.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PREFERENCES_MAX_VALUES	32
#define PREFERENCES_NAME_SIZE	32		//With the zero at the end, like the others.
#define PREFERENCES_VALUE_SIZE	64
#define PREFERENCES_TEXT_SIZE	320		//Room for a date with a time. A longer one is cut off.

class Preferences {
public:
	Preferences(void);						//Reads it. Without the file, everything has its default.

	//Reads the file again if it has changed, true if it did. Quick if not: an application that displays a clock can call it each second.
	//	With bAlways it is read in any case: two changes in the same second can leave the file as long as it was.
	bool Refresh(bool bAlways = false);

	//Changes a value, and Save() writes the ones that were changed to the file. The rest of it stays as it is, with the comments. False with
	//	FileSystem::LastErrorText() if it could not be written. Tell the other applications with Desktop::PreferencesChanged().
	void Set(const char *sName, const char *sValue);
	bool Save(void);

	const char *Get(const char *sName, const char *sDefault) const;	//Also the default when there is no value after the name.

	int GetInt(const char *sName, int iDefault, int iMin, int iMax) const;	//The default if it is no number, or outside of the limits.

	//The time as the user wants to see it, with or without the seconds. And the date, short like in a list, or in words.
	void FormatTime(const SystemTime *pTime, bool bSeconds, char *sOut, uint uSize) const;
	void FormatDate(const SystemDate *pDate, bool bLong, char *sOut, uint uSize) const;
	//The short date and time of a file, "" if it has none. FileTimeWidth() is how many characters the longest one has, for a column.
	void FormatFileTime(const SYSFILETIME *pTime, char *sOut, uint uSize) const;
	uint FileTimeWidth(void) const;

	//The mouse: milliseconds between the clicks of a double click, and lines that one step of the wheel scrolls.
	uint DoubleClickTime(void) const { return this->GetInt("doubleClickTime", 500, 100, 5000); }
	int WheelLines(void) const { return this->GetInt("wheelLines", 3, 1, 100); }

	//The font of the windows, one of System\Fonts, and its size in points. Any other name, like "System", is the font of the BIOS.
	const char *FontName(void) const { return this->Get("font", "System"); }
	int FontSize(void) const { return this->GetInt("fontSize", 10, 8, 12); }

	//The text for a format of the file, like "hh:mm tt". The letters of a date are only letters without pDate, and those of a time without pTime.
	static void Format(const char *sFormat, const SystemDate *pDate, const SystemTime *pTime, char *sOut, uint uSize);

	//The minutes that the clock of the user is ahead of UTC, at a time in seconds since 1970 in UTC. With summer time.
	int UtcOffset(uint uTime) const;

private:
	struct VALUE {
		char sName[PREFERENCES_NAME_SIZE];
		char sValue[PREFERENCES_VALUE_SIZE];
		bool bChanged;						//By Set(), and not saved yet.
	};

	void Load(void);
	VALUE *Find(const char *sName);			//NULL if there is none.

	char sPath[APPLICATION_MAX_PATH];		//"" while there is no file.
	ui64 uFileSize;
	SYSFILETIME Modified;
	VALUE Values[PREFERENCES_MAX_VALUES];
	int iCount;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
