////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _VISUALDEV_DIALOGS_H_
#define _VISUALDEV_DIALOGS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The dialogs: a new project, the settings of the project, and find.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Forms/Forms.h"
#include "../../../../Common/Scintilla/ScintillaEditor.h"
#include "../../Project/Project.h"
#include "ValueList.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A form with buttons at the bottom right: OK and Cancel, or others.
class DialogForm : public Form {
protected:
	DialogForm(const char *sTitle, int iWidth, int iHeight);

	void AddLabel(Control *pParent, Label *pLabel, const char *sText, int iX, int iY);
	void AddText(Control *pParent, TextBox *pBox, int iX, int iY, int iWidth, const char *sText = "");
	void AddCheck(Control *pParent, CheckBox *pBox, const char *sText, int iX, int iY, bool bChecked);
	void AddOkCancel(const char *sOk);
	void AddButton(Button *pButton, const char *sText, int iFromRight);	//0 is the last one.
	void Warn(const char *sText);

	Button OkButton;
	Button StopButton;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A directory of AppData\VisualDev\Templates.
typedef struct _tag_Project_Template {
	String Path;
	String Title;
	String Description;
	int iOrder;			//In the list.
} PROJECTTEMPLATE;

//Makes the directory of the project, from one of AppData\VisualDev\Templates.
class NewProjectForm : public DialogForm {
public:
	NewProjectForm(const char *sLocation);
	const String &Created(void) const { return this->Result; }	//The .vdproj file, after DIALOG_OK.
	const char *Location(void) { return this->LocationBox.Text(); }

private:
	void LoadTemplates(void);
	void OnTemplate(Component *pSender);
	void OnOk(Component *pSender);
	bool Create(const String &Template, const String &Directory, const String &Name, String *pWhy);

	Label TemplateLabel;
	ListBox Templates;
	Label Description;
	Label NameLabel;
	TextBox NameBox;
	Label LocationLabel;
	TextBox LocationBox;
	List<PROJECTTEMPLATE> Found;
	String Result;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SETTINGS_PAGES	3

class SettingsForm : public DialogForm {
public:
	SettingsForm(Project *pProject);	//Only changed by OK.

private:
	void OnPage(Component *pSender);
	void OnOk(Component *pSender);

	Project *pProject;
	TabStrip Pages;
	Panel Page[SETTINGS_PAGES];
	Label Labels[16];
	TextBox NameBox;
	TextBox OutputBox;
	TextBox IntermediateBox;
	TextBox ArgumentsBox;
	TextBox HeadersBox;
	TextBox DefinesBox;
	ComboBox StandardBox;
	ComboBox OptimizeBox;
	CheckBox WarningsBox;
	CheckBox DebugBox;
	TextBox CompilerBox;
	TextBox LibrariesBox;
	TextBox DirectoriesBox;
	TextBox LinkerBox;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

enum FINDMODE {
	FINDMODE_FIND = 0,
	FINDMODE_REPLACE,
	FINDMODE_FILES
};

//What was looked for the last time. The form changes it.
typedef struct _tag_Find_Settings {
	String Find;
	String Replace;
	uint uFlags;		//FIND_*
	bool bSystem;		//Also in the headers of the SDK.
} FINDSETTINGS;

class FindDialog : public DialogForm {
public:
	//pEditor: where Replace works, NULL for the others. They only change the settings, after DIALOG_OK the form does the work.
	FindDialog(FINDMODE eMode, FINDSETTINGS *pSettings, ScintillaEditor *pEditor);

private:
	bool Take(void);					//From the controls. False if there is nothing to look for.
	bool FindNext(void);
	void OnOk(Component *pSender);
	void OnReplace(Component *pSender);
	void OnReplaceAll(Component *pSender);

	FINDMODE eMode;
	FINDSETTINGS *pSettings;
	ScintillaEditor *pEditor;
	Label FindLabel;
	TextBox FindBox;
	Label ReplaceLabel;
	TextBox ReplaceBox;
	CheckBox CaseBox;
	CheckBox WordBox;
	CheckBox UpBox;						//Or the headers of the SDK.
	Button ReplaceButton;
	Button AllButton;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The value of one expression, in the function that is displayed. It can also change one: "iCount = 5".
class QuickWatchForm : public DialogForm {
public:
	QuickWatchForm(const String &Expression, Debugger *pTarget, const STACKFRAME *pFrame);
	const String &ToAdd(void) const { return this->Chosen; }	//For the watches, after DIALOG_OK.

protected:
	virtual void OnResize(void);

private:
	void Calculate(void);
	void OnCalculate(Component *pSender) { this->Calculate(); }
	void OnAdd(Component *pSender);

	Label ExpressionLabel;
	TextBox ExpressionBox;
	Button CalculateButton;
	ValueList Value;
	Button AddWatchButton;
	String Chosen;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
