# Your first app

An application with a form, step by step, and then one for the command line. You need the tools of [Building](Building.md), and nothing has
to be known about the kernel.

## 1. Make the directory

Every application is a directory in `Source\Apps`:

```
Source\Apps\Todo
    Build.bat
    Source
        Entry.cpp
        TOSVersion.H
```

`Build.bat` has the name of the application, which is the name of the directory, and the libraries it uses:

```bat
@ECHO OFF
CALL "%~dp0..\..\Common\BuildApplication.bat" "%~dp0" TODO Forms Imaging
```

There is no list of applications to change: `Build.bat` in the root builds every directory that has a `Build.bat`.

Every application has a `TOSVersion.H`, with who made it, its name, version and description:

```cpp
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TODO_TOSVERSION_H_
#define _TODO_TOSVERSION_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TOS_APP_COMPANY		"NetworkDLS"
#define TOS_APP_NAME		"Todo"
#define TOS_APP_VERSION		"1.0.0"
#define TOS_APP_DESCRIPTION	"Todo"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
```

## 2. Write Entry.cpp

```cpp
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TODO_ENTRY_CPP_
#define _TODO_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Todo: a list of things to do, kept in C:\Todo.txt.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Forms/Forms.h"
#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"
#include "TOSVersion.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TODO_FILE	"C:\\Todo.txt"

class TodoForm : public Form {
public:
	TodoForm(void);

protected:
	virtual bool OnClosing(void);

private:
	void OnAbout(Component *pSender);
	void OnAdd(Component *pSender);
	void OnRemove(Component *pSender);
	void OnSelected(Component *pSender);
	void Load(void);
	bool Save(void);

	MainMenu Bar;
	TextBox NewItem;
	Button AddButton;
	Button RemoveButton;
	ListBox Items;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

TodoForm::TodoForm(void)
{
	this->SetText("Todo");
	this->SetClientSize(360, MAINMENU_HEIGHT + 260);
	this->SetMinimumSize(280, MAINMENU_HEIGHT + 200);

	this->Bar.Add("&Help")->Add("&About " TOS_APP_NAME, this, &TodoForm::OnAbout);
	this->SetMainMenu(&this->Bar);				//At the top, the controls go below it.

	this->NewItem.SetBounds(12, MAINMENU_HEIGHT + 13, 240, 24);
	this->NewItem.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT);
	this->Add(&this->NewItem);

	this->AddButton.SetText("&Add");
	this->AddButton.SetLocation(260, MAINMENU_HEIGHT + 12);
	this->AddButton.SetAnchor(ANCHOR_TOP | ANCHOR_RIGHT);
	this->AddButton.Click.Add(this, &TodoForm::OnAdd);
	this->Add(&this->AddButton);
	this->SetAcceptButton(&this->AddButton);		//Enter in the text box clicks it.

	this->Items.SetBounds(12, MAINMENU_HEIGHT + 48, 336, 164);
	this->Items.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT | ANCHOR_BOTTOM);
	this->Items.SelectedIndexChanged.Add(this, &TodoForm::OnSelected);
	this->Add(&this->Items);

	this->RemoveButton.SetText("&Done");
	this->RemoveButton.SetLocation(260, MAINMENU_HEIGHT + 222);
	this->RemoveButton.SetAnchor(ANCHOR_RIGHT | ANCHOR_BOTTOM);
	this->RemoveButton.SetEnabled(false);
	this->RemoveButton.Click.Add(this, &TodoForm::OnRemove);
	this->Add(&this->RemoveButton);

	this->Load();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TodoForm::OnAbout(Component *pSender)
{
	char sVerBlurb[255];
	char sVerTitle[255];

	snprintf(sVerBlurb, sizeof(sVerBlurb), "%s v%s by %s\n\n%s", TOS_APP_NAME, TOS_APP_VERSION, TOS_APP_COMPANY, TOS_APP_DESCRIPTION);
	snprintf(sVerTitle, sizeof(sVerTitle), "About %s", TOS_APP_NAME);

	MessageBox::Show(this, sVerBlurb, sVerTitle, MB_OK, ICON_INFORMATION);
}

void TodoForm::OnAdd(Component *pSender)
{
	if(*this->NewItem.Text())
	{
		this->Items.Add(this->NewItem.Text());		//The list copies the text.
		this->NewItem.SetText("");
	}
	this->NewItem.Focus();
}

void TodoForm::OnRemove(Component *pSender)
{
	this->Items.Remove(this->Items.SelectedIndex());
	this->OnSelected(NULL);
}

void TodoForm::OnSelected(Component *pSender)
{
	this->RemoveButton.SetEnabled(this->Items.SelectedIndex() >= 0);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool TodoForm::OnClosing(void)
{
	if(this->Save())
	{
		return true;
	}
	char sText[128];
	snprintf(sText, sizeof(sText), "The list could not be saved: %s\nClose anyway?", FileSystem::LastErrorText());
	return MessageBox::Show(this, sText, "Todo", MB_YESNO, ICON_WARNING) == DIALOG_YES;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TodoForm::Load(void)
{
	SYSFILEINFO Info;
	File In;
	if(!FileSystem::GetFileInfo(TODO_FILE, &Info) || !In.Open(TODO_FILE, FILE_READ))
	{
		return;		//There is none yet.
	}
	char *sText = (char *)malloc(Info.uSize + 1);
	if(!sText)
	{
		return;
	}
	const uint uBytes = In.Read(sText, Info.uSize);
	sText[(uBytes != FILE_ERROR) ? uBytes : 0] = 0;

	//A line for each item.
	for(char *sLine = sText; *sLine; )
	{
		const int iEnd = IndexOf(sLine, '\n');
		char *sNext = (iEnd >= 0) ? sLine + iEnd + 1 : sLine + strlen(sLine);
		if(iEnd >= 0)
		{
			sLine[iEnd] = 0;
		}
		if(*sLine)
		{
			this->Items.Add(sLine);
		}
		sLine = sNext;
	}
	free(sText);
}

bool TodoForm::Save(void)
{
	File Out;
	if(!Out.Open(TODO_FILE, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE))
	{
		return false;
	}
	for(int iItem = 0; iItem < this->Items.Count(); iItem++)
	{
		const char *sItem = this->Items.ItemText(iItem);
		const uint uLength = strlen(sItem);
		if(Out.Write(sItem, uLength) != uLength || Out.Write("\n", 1) != 1)
		{
			return false;
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	TodoForm Main;
	return Application::Run(&Main);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
```

What to see in it:

- The form is a class, and its controls are members. `ApplicationMain()` is where an application starts.
- The constructor sets the size first, then places the controls for that size, and anchors them. The form can now be resized.
- A handler is a method with `(Component *pSender)`. `Click.Add(this, &TodoForm::OnAdd)` connects it.
- `OnClosing()` is not an event but a function to override, because it has an answer.
- Every application with a window has *About* in its menu, with what `TOSVersion.H` says.
- Errors are return values. There are no exceptions.

## 3. Build it

```bat
Build.bat
```

Or only this application, with `Source\Apps\Todo\Build.bat`. That makes `FileSystem\Apps\TODO.BXE`, but not the images.

## 4. Run it

`BuildAndRunHyperV.bat` builds and starts TediOS.

- When it starts with the desktop: the Task button, *Run...*, `todo`.
- When it starts with the shell: type `desktop` first. An application with forms only runs on the desktop.

It saves to `C:`. From the CD, without a formatted disk, it says that it could not: see [Installing](Installing.md#on-a-hard-disk).

To try the next version in the TediOS that still runs, see [A new application in a running TediOS](Running.md#a-new-application-in-a-running-tedios).

## 5. Put it in the menu

Make the file `FileSystem\AppData\Desktop\Menu\Accessories\Todo.lnk`:

```yaml
name: Todo
application: todo
icon: Notes
```

After the next build it is in the Task menu, under *Accessories*. In the directory `Contents` instead of `Menu`, it would be an icon on the
desktop. See [Desktop](Desktop.md).

To open files with it, add it to `FileSystem\System\Associations.yaml`, see [Associations](../Libraries/Associations.md). The application then
gets the path of the file as its argument:

```cpp
char sPath[APPLICATION_MAX_PATH];
const char *sArguments = GetArguments();
if(NextArgument(&sArguments, sPath, sizeof(sPath)))
{
	Main.Open(sPath);		//Without the quotes around it.
}
```

## 6. More than one file

Put each class in a file of its own in `Source\Apps\Todo\Source`. All `.cpp` files there are built. `Notepad` is a good example:
`Entry.cpp` only has `ApplicationMain()`, and `NotepadForm.h` and `NotepadForm.cpp` have the form.

## An application for the command line

Without forms it is even shorter. `Build.bat`:

```bat
@ECHO OFF
CALL "%~dp0..\..\Common\BuildApplication.bat" "%~dp0" GREET
```

`Source\Entry.cpp`:

```cpp
#include "../../../Common/Application/API.h"
#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"

//Greets someone: "GREET <name> [times]".
extern "C" int ApplicationMain(void)
{
	char sName[64];
	char sTimes[16];
	const char *sArguments = GetArguments();
	if(!NextArgument(&sArguments, sName, sizeof(sName)))
	{
		printf("\nUse: GREET <name> [times]\n");
		return 1;
	}
	const int iTimes = NextArgument(&sArguments, sTimes, sizeof(sTimes)) ? atoi(sTimes) : 1;

	for(int iTime = 0; iTime < iTimes && !Keyboard::KillCommand(); iTime++)
	{
		Console::SetColor(LIGHTGREEN, BLACK);
		printf("\nHello, %s!", sName);
		Sleep(200);
	}
	Console::SetColor(LIGHTGRAY, BLACK);
	printf("\n");
	return 0;
}
```

Run it in the shell, or in *Cmd* on the desktop: `greet Josh 3`.

- Ctrl+C does not terminate a process by itself. `Keyboard::KillCommand()` says that it was pressed, and the application stops where it can.
- The number that `ApplicationMain()` returns is the exit code. 0 means that it worked.

## Next

- [Programming for TediOS](Programming.md): what is different from Windows or Linux.
- [Forms](../Forms/README.md), [Controls](../Controls/README.md) and the [API](../API/README.md).
- [Applications](Applications.md): an application in the source that does something like what you want.
