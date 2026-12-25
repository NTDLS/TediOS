////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _STARTUP_MAINFORM_H_
#define _STARTUP_MAINFORM_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    MainForm: the list of the applications, with a check box for the ones that are enabled. Each change is written to the file at once.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Forms/Forms.h"
#include "../../../Common/StartupFile/StartupFile.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

enum BUTTON { BUTTON_ADD, BUTTON_EDIT, BUTTON_DELETE, BUTTON_UP, BUTTON_DOWN, BUTTON_COUNT };

class MainForm : public Form {
public:
	MainForm(void);

protected:
	virtual bool OnKeyDown(const KEYPRESS *pKey);

private:
	void AddButton(BUTTON Which, const char *sText, void (MainForm::*pMethod)(Component *));
	void Load(void);							//The file, and displays it.
	void Display(int iSelect);
	void Save(int iSelect);						//What was changed. When that fails, displays the file as it still is.
	void Move(int iBy);
	void UpdateButtons(void);
	void Warn(const char *sText);
	int Selected(void) { return this->List.SelectedRow(); }

	void OnActivated(Component *pSender);
	void OnTick(Component *pSender);
	void OnSelected(Component *pSender);
	void OnChecked(Component *pSender);
	void OnAdd(Component *pSender);
	void OnEdit(Component *pSender);
	void OnDelete(Component *pSender);
	void OnUp(Component *pSender);
	void OnDown(Component *pSender);

	StartupFile Startup;
	bool bLoaded;								//False when the file has a mistake: it is not replaced then.
	Label Explanation;
	ListView List;
	Button Buttons[BUTTON_COUNT];
	StatusBar Status;
	Timer Watch;								//For changes to the file by another application.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
