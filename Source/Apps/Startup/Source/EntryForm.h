////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _STARTUP_ENTRYFORM_H_
#define _STARTUP_ENTRYFORM_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    EntryForm: the dialog with everything of one application of the list. With DIALOG_OK, the entry that it was given has the new values.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Forms/Forms.h"
#include "../../../Common/StartupFile/StartupFile.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class EntryForm : public Form {
public:
	EntryForm(const char *sTitle, StartupEntry *pEntry);

private:
	void AddText(Label *pLabel, const char *sLabel, TextBox *pBox, const char *sText, uint uMaxLength, int iTop, int iWidth);
	void AddCheck(CheckBox *pBox, const char *sText, bool bChecked, int iTop);
	void AddButton(Button *pButton, const char *sText, int iLeft, int iTop);
	bool Warn(const char *sText, TextBox *pBox);	//Always false.
	bool Check(const char *sApplication, const char *sDirectory);

	void OnBrowse(Component *pSender);
	void OnOk(Component *pSender);

	StartupEntry *pEntry;
	Label ApplicationLabel;
	TextBox ApplicationBox;
	Button Browse;
	Label ArgumentsLabel;
	TextBox ArgumentsBox;
	Label NameLabel;
	TextBox NameBox;
	Label DirectoryLabel;
	TextBox DirectoryBox;
	CheckBox EnabledBox;
	CheckBox WaitBox;
	Button Ok;
	Button Cancel;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
