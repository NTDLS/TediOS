////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_SETTINGSFILE_H_
#define _API_SETTINGSFILE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    SettingsFile: reads and changes a file of lines "name: value", like System\Preferences.yaml and the themes. A value can be in quotes,
        and a # after a space starts a comment. Write() only changes the values: the comments and the order of the lines stay.

            char *sText = SettingsFile::Read(sPath);		//NULL if it can not be read.
            char *pNext = sText, *sName, *sValue;
            while(SettingsFile::Next(&pNext, &sName, &sValue))
            {
                ...
            }
            delete [] sText;

    The library uses it for Preferences and Theme. The settings of an application are in AppSettings.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SystemCall.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SETTINGSFILE_MAX_BYTES	16384

typedef struct _tag_Setting {
	const char *sName;
	const char *sValue;
} SETTING;

namespace SettingsFile {
	char *Read(const char *sPath);			//The whole file, delete [] it. NULL if it can not be read, or has more than SETTINGSFILE_MAX_BYTES.

	//The next setting of the text, false after the last one. Puts zeros in the text: the name and the value are a part of it.
	bool Next(char **psText, char **psName, char **psValue);

	//Changes these values in the file, and adds the ones that it does not have. Makes the file if there is none. False with
	//	FileSystem::LastErrorText() if it could not be written, the old one is still there then.
	bool Write(const char *sPath, const SETTING *pSettings, uint uCount);

	bool ParseColor(const char *sText, uint *pColor);	//"#306080" is 0x00306080. False if it is something else.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
