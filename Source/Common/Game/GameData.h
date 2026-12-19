////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GAME_GAMEDATA_H_
#define _GAME_GAMEDATA_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    GameData: whole numbers with a name that a game keeps on the disk, like best times and settings. They are in
        "AppData\<game>\Settings.yaml" on the disk that the program is on, with a line like "best: 42" for each.

            GameData Data("Snake");				//Reads the file, if there is one.
            if(iScore > Data.Get("best", 0))
            {
                Data.Set("best", iScore);
                Data.Save();
            }
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Program/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define GAMEDATA_MAX_VALUES		32
#define GAMEDATA_NAME_SIZE		32		//With the zero at the end.

class GameData {
public:
	GameData(const char *sGame);			//Reads it.

	int Get(const char *sName, int iDefault = 0) const;
	void Set(const char *sName, int iValue);	//Letters, digits and _ in the name. Nothing when there are too many.
	bool Save(void);						//False if it could not be written, like on a CD.

	//The path of a file in the folder of a game, like a picture: GetPath("Solitaire", "Cards.png", sPath) gives
	//	"C:\AppData\Solitaire\Cards.png". Room for PROGRAM_MAX_PATH.
	static void GetPath(const char *sGame, const char *sFile, char *sOut);

private:
	struct VALUE {
		char sName[GAMEDATA_NAME_SIZE];
		int iValue;
	};

	void Load(void);
	int Find(const char *sName) const;		//-1 if there is none.

	char sFolder[PROGRAM_MAX_PATH];			//"C:\AppData\Snake"
	char sPath[PROGRAM_MAX_PATH];
	VALUE Values[GAMEDATA_MAX_VALUES];
	int iCount;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
