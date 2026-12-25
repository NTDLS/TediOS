////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _ASSOCIATIONS_FILEASSOCIATIONS_H_
#define _ASSOCIATIONS_FILEASSOCIATIONS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Which applications open a file, from System\Associations.yaml, see Documentation/Libraries/Associations.md. It is read again each
        time, so a change works at once. Applications themselves (.bxe) and directories are not in it.

    Most applications only need OpenWith.h, which also asks the user when there is no application for a file.

    An application that uses it names these in its Build.bat: BuildApplication.bat "%~dp0" NAME Forms Imaging Data Associations
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Types.H"
#include "../Text/Text.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ASSOCIATIONS_WHY_SIZE	512		//Room for the reasons below.

namespace FileAssociations {
	//Reads the file. False if it has a mistake or can't be read, with the reason in sWhy. When there is no file, pDocument is empty.
	bool Load(DataDocument *pDocument, char *sWhy);

	//"txt" of "C:\Notes.txt", "" if there is none.
	const char *ExtensionOf(const char *sFile);

	//The applications for a file as "name" or "[name, name]", the one that opens it first. NULL if there are none.
	const DataNode *ApplicationsFor(const DataDocument *pDocument, const char *sFile);

	//The values of "key: value" and "key: [value, value]". A value can be without Text(). NULL after the last.
	const DataNode *FirstValue(const DataNode *pNode);
	const DataNode *NextValue(const DataNode *pNode, const DataNode *pValue);

	//The application that a file opens with, as a complete path. sOut must have room for APPLICATION_MAX_PATH characters. False if there is none:
	//	sWhy then has what is wrong, or is empty if there is just no application for this kind of file.
	bool Find(const char *sFile, char *sOut, char *sWhy);

	//The two names are the same application: "Paint" and "C:\Apps\Paint.bxe".
	bool SameApplication(const char *sOne, const char *sOther);

	//From now on all files with the extension of sFile open with sApplication, a name or a complete path. The applications that they had stay in
	//	the menu. Writes the file again, without its comments. False if that did not work, with the reason in sWhy.
	bool SetDefault(const char *sFile, const char *sApplication, char *sWhy);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
