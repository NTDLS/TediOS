////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_PREFERENCES_H_
#define _API_PREFERENCES_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Preferences: the settings of the user that all programs share, like how the time is shown. They are lines "name: value" in
        "System\Preferences.yaml". A program only reads them. Its own settings are in AppSettings.

            Preferences Prefs;						//Reads the file.
            char sTime[PREFERENCES_TIME_SIZE];
            Prefs.FormatTime(&Time, false, sTime, sizeof(sTime));	//"04:47 PM"

    See Documentation/API/Preferences.md for the names.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SystemCall.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PREFERENCES_MAX_VALUES	32
#define PREFERENCES_NAME_SIZE	32		//With the zero at the end, like the others.
#define PREFERENCES_VALUE_SIZE	64
#define PREFERENCES_TIME_SIZE	128		//Room for every time that FormatTime() makes.

class Preferences {
public:
	Preferences(void);						//Reads it. Without the file, everything has its default.

	//Reads the file again if it has changed, true if it did. Quick if not: a program that shows a clock can call it each second.
	bool Refresh(void);

	const char *Get(const char *sName, const char *sDefault) const;	//Also the default when there is no value after the name.

	//The time as the user wants to see it, with or without the seconds.
	void FormatTime(const SystemTime *pTime, bool bSeconds, char *sOut, uint uSize) const;

private:
	struct VALUE {
		char sName[PREFERENCES_NAME_SIZE];
		char sValue[PREFERENCES_VALUE_SIZE];
	};

	void Load(void);
	void AddLine(char *sLine);

	char sPath[PROGRAM_MAX_PATH];			//"" while there is no file.
	uint uFileSize;
	SYSFILETIME Modified;
	VALUE Values[PREFERENCES_MAX_VALUES];
	int iCount;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
