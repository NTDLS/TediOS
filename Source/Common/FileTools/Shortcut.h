////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILETOOLS_SHORTCUT_H_
#define _FILETOOLS_SHORTCUT_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Shortcuts, *.lnk files, and opening files like a double click does. A shortcut is YAML:

        name: Computer
        application: explore
        arguments: C:\Files
        directory: C:\Files
        icon: Computer

    Or, for a file or directory that opens like it was double-clicked itself:

        file: C:\Files\Notes.txt

    Opening a file:

        uint uId;
        if(FileOpener::Open("C:\\Files\\Notes.txt", "C:\\Files", this, &uId)) ...
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Forms/Forms.h"
#include "FilePaths.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Shortcut {
public:
	Shortcut(void);
	~Shortcut(void);

	//False with the reason in sError when it can not be read, or names nothing to open.
	bool Load(const char *sPath, char *sError, uint uErrorSize);
	//Makes a shortcut in sDirectory that opens sTarget. sName gets the name of the new file, room for FILE_MAX_NAME. False with
	//	FileSystem::LastErrorText(). A shortcut to a shortcut is a copy of it.
	static bool Create(const char *sTarget, const char *sDirectory, char *sName);

	//Is ".lnk" displayed? showShortcutExtensions in AppData\Desktop\Settings.yaml, for Desktop and Explore.
	static bool ShowExtensions(void);
	static bool SetShowExtensions(bool bShow);	//Writes it there. False with FileSystem::LastErrorText().
	static bool CheckSetting(void);				//Reads it again if the file has changed. True if the setting is another one now.

	char sName[FILE_MAX_NAME];				//What is displayed, "" for the name of the file.
	char sFile[APPLICATION_MAX_PATH];		//The file or directory that it opens, or "":
	char sApplication[APPLICATION_MAX_PATH];	//A name found like the shell finds it, or a path.
	char *sArguments;						//Allocated.
	char sDirectory[APPLICATION_MAX_PATH];	//The current directory of the application, "" for that of who starts it.
	char sIcon[APPLICATION_MAX_PATH];		//The name of an icon of System\Icons, or the path of a PNG file.

private:
	Shortcut(const Shortcut &);
	Shortcut &operator=(const Shortcut &);
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//They display a message on pOwner when they fail. sDirectory is the current directory for the application, NULL for the one of this process.
//	*pId is the process that was started.
namespace FileOpener {
	//An application starts, a shortcut does what it says, a directory opens in Explore, and any other file in the application for it.
	bool Open(const char *sPath, const char *sDirectory, Form *pOwner, uint *pId);
	//sApplication is a name or a path. A shortcut is a file too: that opens the shortcut itself.
	bool OpenWith(const char *sApplication, const char *sFile, const char *sDirectory, Form *pOwner, uint *pId);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
