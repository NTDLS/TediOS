////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_TEXTFILE_H_
#define _FORMS_TEXTFILE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    TextFile: loads a file into a TextEditor, and saves it. A ScintillaEditor has LoadFile() and SaveFile(), which use Read() and Write().

            char sWhy[TEXTFILE_WHY_SIZE];
            if(!TextFile::Load(&this->Editor, "C:\\Notes.txt", 8 * 1024 * 1024, sWhy))
            {
                MessageBox::Show(this, sWhy, "Open", MB_OK, ICON_ERROR);
            }
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "TextEditor.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TEXTFILE_WHY_SIZE	(APPLICATION_MAX_PATH + 96)	//Room for the reasons below.

namespace TextFile {
	//Replaces the text of the editor. False if that did not work, with the reason in sWhy, a whole sentence. The editor then still has its text,
	//	unless there was not enough memory for the new one: it is empty then, so do not save that in place of the old file.
	bool Load(TextEditor *pEditor, const char *sPath, uint uMaxSize, char *sWhy);

	//Writes all lines, with the line breaks that the file had, and the text is not modified anymore. *pBytes gets the size of the file.
	bool Save(TextEditor *pEditor, const char *sPath, char *sWhy, uint *pBytes = NULL);

	//The same without an editor. Read() returns the whole file, free it with free(), or NULL with the reason.
	char *Read(const char *sPath, uint uMaxSize, uint *pLength, char *sWhy);
	bool Write(const char *sPath, const char *pText, uint uLength, char *sWhy);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
