////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_FILEDIALOG_H_
#define _FORMS_FILEDIALOG_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    OpenFileDialog and SaveFileDialog: choose a file, on any disk. ShowDialog() returns DIALOG_OK when one was chosen,
        then FileName() is its complete path:

            OpenFileDialog Dialog;
            Dialog.SetFolder("C:\\Docs");
            if(Dialog.ShowDialog(this) == DIALOG_OK)
            {
                this->Load(Dialog.FileName());
            }

    Open only takes a file that exists. Save asks before it replaces one. A double click on a directory, or its name and
        Enter, opens it. The directory is the current directory of the application at first.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Form.h"
#include "Label.h"
#include "Button.h"
#include "TextBox.h"
#include "ListBox.h"
#include "ComboBox.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define FILEDIALOG_MAX_DISKS	26

class FileDialog : public Form {
public:
	void SetFolder(const char *sFolder);	//Where it starts. A relative path is from the current directory.
	void SetFileName(const char *sName);	//The name it suggests, for Save.
	void SetExtension(const char *sExtension) { this->sExtension = sExtension; }	//Only displays files that end in it, like ".BXE". NULL for all.
	const char *FileName(void) { return this->sResult; }	//After DIALOG_OK.
	const char *Folder(void) { return this->sFolder; }

protected:
	FileDialog(bool bSave);
	virtual bool OnKeyDown(const KEYPRESS *pKey);
	virtual void OnClosed(void);

private:
	void Load(const char *sFolder);		//Displays what is in it.
	void LoadDisks(void);
	void Accept(void);
	void OnDisk(Component *pSender);
	void OnUp(Component *pSender);
	void OnSelected(Component *pSender);
	void OnActivated(Component *pSender);
	void OnOk(Component *pSender);
	void OnShown(Component *pSender);

	bool bSave;
	bool bLoading;
	bool bLoaded;			//Since it was displayed.
	const char *sExtension;	//NULL for all files.
	char sFolder[PROGRAM_MAX_PATH];
	char sResult[PROGRAM_MAX_PATH];
	char cDisks[FILEDIALOG_MAX_DISKS];

	Label FolderLabel;
	ComboBox Disks;
	Button Up;
	Label Path;
	ListBox Files;
	Label NameLabel;
	TextBox Name;
	Button Ok;
	Button Cancel;
};

class OpenFileDialog : public FileDialog {
public:
	OpenFileDialog(void) : FileDialog(false) { }
};

class SaveFileDialog : public FileDialog {
public:
	SaveFileDialog(void) : FileDialog(true) { }
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
