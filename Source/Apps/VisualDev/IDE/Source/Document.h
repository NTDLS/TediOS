////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _VISUALDEV_DOCUMENT_H_
#define _VISUALDEV_DOCUMENT_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Document: a file that is open in a tab, with its editor.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "CodeEditor.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Document {
public:
	Document(void);

	bool Load(const char *sPath, String *pWhy);		//Complete path. False with the reason. Also to read it again: the cursor stays.
	bool Save(const char *sPath, String *pWhy);		//It has that path from then on.
	bool ChangedOnDisk(void);						//By another application, since the last Load() or Save().
	void Remember(void);							//As it is on the disk now: ChangedOnDisk() is false until the next change.
	void SetUntitled(const char *sName);
	void SetPath(const String &Path);				//Its file has another name now. What was not saved stays.

	const String &Path(void) const { return this->sPath; }	//Empty when it was never saved.
	const String &Name(void) const { return this->sName; }
	bool IsModified(void) { return this->Editor.IsModified(); }
	//No name, no text: it goes away when a file is opened.
	bool IsUnused(void);

	CodeEditor Editor;

private:
	Document(const Document &);
	Document &operator=(const Document &);

	String sPath;
	String sName;
	ui64 uTime;			//When it was changed, see Files::TimeNumber().
	ui64 uSize;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
