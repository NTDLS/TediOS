////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DESKTOP_PREFERENCESFORM_H_
#define _DESKTOP_PREFERENCESFORM_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    PreferencesForm: the window for the settings of the user, "Preferences..." in the menu of Task and of the right button on the desktop.
        It writes System\Preferences.yaml, and the color and the size of the desktop to AppData\Desktop\Settings.yaml. The applications on the
        desktop have the new ones at once, see Desktop::PreferencesChanged().

    PreferencesPage  What one tab displays. Load() fills it in, Check() says what is wrong, and Store() puts it in the Preferences.
    AppearancePage   The theme, the accent color, the color of the desktop, and the font.
    DisplayPage      The size of the screen. The old one comes back when nobody says to keep it.
    MousePage        The double click and the wheel.
    ClockPage        The formats of the time and the date, and the time zone.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Forms/Forms.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PREFERENCES_WIDTH		440		//The inside of the window.
#define PREFERENCES_HEIGHT		404
#define PREFERENCES_MARGIN		12
#define PREFERENCES_PAGES		4
#define PREFERENCES_MAX_FILES	32		//Themes, and fonts.

//A ComboBox where each item has a value for the file.
class ChoiceBox : public ComboBox {
public:
	ChoiceBox(void);
	void AddChoice(const char *sText, const char *sValue) { this->Add(sText, (void *)sValue); }	//sValue is not copied.
	void Choose(const char *sValue);		//Adds an item for one that is not in the list: the user wrote it in the file.
	const char *Value(void);
	bool IsChanged(void) { return strcmp(this->Value(), this->sFirst) != 0; }	//Another one than Choose() said.

private:
	char sFirst[PREFERENCES_VALUE_SIZE];
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class PreferencesPage : public Panel {
public:
	PreferencesPage(void) { this->iNextRow = 0; }

	virtual void Load(Preferences *pPrefs) = 0;
	virtual const char *Check(void) { return NULL; }		//What the user has to change first, NULL if nothing.
	virtual void Store(Preferences *pPrefs) {}

protected:
	void AddLabel(Label *pLabel, const char *sText, int iX, int iY);
	void AddRow(Label *pLabel, const char *sText, Control *pControl, int iWidth);	//Below the last one, the label at the left.

	int iNextRow;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class AppearancePage : public PreferencesPage {
public:
	AppearancePage(void);
	virtual void Load(Preferences *pPrefs);
	virtual const char *Check(void);
	virtual void Store(Preferences *pPrefs);
	bool StoreDesktop(void);			//The color of the desktop. False with FileSystem::LastErrorText().

private:
	void OnAccent(Component *pSender);

	THEMEINFO Themes[PREFERENCES_MAX_FILES];
	FONTINFO Fonts[PREFERENCES_MAX_FILES];
	Label ThemeLabel;
	ChoiceBox ThemeBox;
	CheckBox OwnAccent;
	ColorPicker Accent;
	Label DesktopLabel;
	ColorPicker Desktop;
	uint uDesktopColor;					//As it is in the file.
	Label FontLabel;
	ChoiceBox FontBox;
	Label SizeLabel;
	ChoiceBox SizeBox;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//After a change of the size: ShowDialog() returns DIALOG_OK to keep it. Without a click in KEEP_SECONDS it is DIALOG_CANCEL.
class KeepForm : public Form {
public:
	KeepForm(void);
	int Ask(Form *pOwner);

private:
	void OnTick(Component *pSender);
	void ShowSeconds(void);

	Label Question;
	Label Remaining;
	Button Keep;
	Button GoBack;
	Timer Ticker;
	uint uStarted;			//GetTickCount() of Ask().
};

class DisplayPage : public PreferencesPage {
public:
	DisplayPage(void);
	virtual void Load(Preferences *pPrefs);		//The sizes that the screen has now.
	bool Apply(Form *pOwner, char *sError, uint uErrorSize);	//Sets the size, and asks. False if that failed.

	EventHandler Activated;		//A double click on a size, or Enter.

private:
	void OnActivated(Component *pSender) { this->Activated.Raise(this); }

	Label Prompt;
	ListBox Sizes;				//The Tag() of an item is its size, see SIZE_TAG in Display.cpp.
	KeepForm Keep;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A place to try the double click.
class ClickTest : public Control {
public:
	ClickTest(ChoiceBox *pTime);

protected:
	virtual void OnPaint(Painter *pPainter);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);

private:
	ChoiceBox *pTime;			//The milliseconds that are chosen, also before they are saved.
	uint uLastClick;
	uint uDoubles;
};

class MousePage : public PreferencesPage {
public:
	MousePage(void);
	virtual void Load(Preferences *pPrefs);
	virtual void Store(Preferences *pPrefs);

private:
	Label ClickLabel;
	ChoiceBox ClickBox;
	Label WheelLabel;
	ChoiceBox WheelBox;
	Label TestLabel;
	ClickTest Test;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class ClockPage : public PreferencesPage {
public:
	ClockPage(void);
	virtual void Load(Preferences *pPrefs);
	virtual void Store(Preferences *pPrefs);

private:
	Label TimeLabel;
	ChoiceBox TimeBox;
	Label DateLabel;
	ChoiceBox DateBox;
	Label LongDateLabel;
	ChoiceBox LongDateBox;
	Label ZoneLabel;
	ChoiceBox ZoneBox;
	Label SummerLabel;
	ChoiceBox SummerBox;
	Label Hint;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class PreferencesForm : public Form {
public:
	PreferencesForm(void);
	void Open(void);			//With what the files have now, in the middle of the screen.

	EventHandler Saved;			//Settings.yaml may have changed.

private:
	void LoadPages(void);
	void ShowPage(int iPage);
	bool Save(void);			//False if the window has to stay, it says why.
	void OnTab(Component *pSender);
	void OnOk(Component *pSender);
	void OnApply(Component *pSender);
	void OnCancel(Component *pSender);

	TabStrip Tabs;
	AppearancePage Appearance;
	DisplayPage Display;
	MousePage Mouse;
	ClockPage Clock;
	PreferencesPage *pPages[PREFERENCES_PAGES];
	Label Message;
	Button Ok;
	Button Cancel;
	Button Apply;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
