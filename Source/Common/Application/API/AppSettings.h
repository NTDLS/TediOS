////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_APPSETTINGS_H_
#define _API_APPSETTINGS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    AppSettings: whole numbers and short texts with a name that an application keeps on the disk, like settings and best times. They are in
        "AppData\<application>\Settings.yaml" on the disk that the application is on, with a line like "best: 42" for each.

            AppSettings Data("Snake");				//Reads the file, if there is one.
            if(iScore > Data.Get("best", 0))
            {
                Data.Set("best", iScore);
                Data.Save();
            }
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SystemCall.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define APPSETTINGS_MAX_VALUES		32
#define APPSETTINGS_NAME_SIZE		32		//With the zero at the end.
#define APPSETTINGS_TEXT_SIZE		64

class AppSettings {
public:
	AppSettings(const char *sApplicationName);		//Reads it.

	int Get(const char *sName, int iDefault = 0) const;
	void Set(const char *sName, int iValue);	//Letters, digits and _ in the name. Nothing when there are too many.
	const char *GetText(const char *sName, const char *sDefault = "") const;	//Until the next change.
	void SetText(const char *sName, const char *sText);	//One line, cut off when it does not fit in APPSETTINGS_TEXT_SIZE.
	bool Save(void);						//False if it could not be written, like on a CD.

	//The path of a file in the directory of an application, like a picture: GetPath("Solitaire", "Cards.png", sPath) gives
	//	"C:\AppData\Solitaire\Cards.png". Room for APPLICATION_MAX_PATH.
	static void GetPath(const char *sApplicationName, const char *sFile, char *sOut);

private:
	struct VALUE {
		char sName[APPSETTINGS_NAME_SIZE];
		char sText[APPSETTINGS_TEXT_SIZE];	//Also of a number.
	};

	void Load(void);
	int Find(const char *sName) const;		//-1 if there is none.

	char sDirectory[APPLICATION_MAX_PATH];	//"C:\AppData\Snake"
	char sPath[APPLICATION_MAX_PATH];
	VALUE Values[APPSETTINGS_MAX_VALUES];
	int iCount;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
