# Dialogs

A dialog is a form that is displayed over another one, its owner. The owner takes no input until the dialog is closed.

| What | Header | For |
|---|---|---|
| [MessageBox](#messagebox) | `Forms/MessageBox.h` | A text with buttons |
| [InputBox](#inputbox) | `Forms/MessageBox.h` | A line of text |
| [OpenFileDialog](#openfiledialog-and-savefiledialog) | `Forms/FileDialog.h` | Choosing a file that exists |
| [SaveFileDialog](#openfiledialog-and-savefiledialog) | `Forms/FileDialog.h` | Choosing where to save a file |
| [FontDialog](#fontdialog) | `Forms/FontDialog.h` | Choosing a font |
| [Your own](#a-dialog-of-your-own) | `Forms/Form.h` | Anything else |
| `OpenWithDialog` | `Associations/OpenWith.h` | Choosing the application for a file, see [Associations](../Libraries/Associations.md) |

## Results

`Form::ShowDialog()` and `MessageBox::Show()` return how the dialog was closed:

| Result | Value | Meaning |
|---|---|---|
| `DIALOG_NONE` | 0 | Not a result: the button does not close the form |
| `DIALOG_OK` | 1 | OK |
| `DIALOG_CANCEL` | 2 | Cancel. Also when it was closed by its title bar, Alt+F4 or Escape |
| `DIALOG_YES` | 3 | Yes |
| `DIALOG_NO` | 4 | No |

## MessageBox

```cpp
if(MessageBox::Show(this, "Save the changes?", "Notes", MB_YESNOCANCEL, ICON_QUESTION) == DIALOG_YES)
{
	this->Save();
}
```

`MessageBox::Show(pOwner, sText, sCaption = "", uButtons = MB_OK, uIcon = ICON_NONE)`

| Parameter | Meaning |
|---|---|
| `pOwner` | The form that waits. `NULL` puts the box in the middle of the screen |
| `sText` | The text. `\n` starts a new line, and long lines are wrapped |
| `sCaption` | The title |
| `uButtons` | Which buttons, see below |
| `uIcon` | `ICON_INFORMATION`, `ICON_WARNING`, `ICON_ERROR`, `ICON_QUESTION` or `ICON_NONE` |

| Buttons | Value | What it displays | Enter | Escape |
|---|---|---|---|---|
| `MB_OK` | 0 | OK | OK | OK |
| `MB_OKCANCEL` | 1 | OK, Cancel | OK | Cancel |
| `MB_YESNO` | 2 | Yes, No | Yes | No |
| `MB_YESNOCANCEL` | 3 | Yes, No, Cancel | Yes | Cancel |

Y and N also click Yes and No. With `MB_OK` the result does not matter. With `MB_YESNO`, the button in the title bar gives
`DIALOG_CANCEL`: compare with `DIALOG_YES`, not with `DIALOG_NO`.

## InputBox

```cpp
char sName[64] = "New directory";
if(InputBox::Show(this, "New directory", "The name of the directory:", sName, sizeof(sName)))
{
	this->CreateDirectory(sName);
}
```

`InputBox::Show(pOwner, sCaption, sPrompt, sValue, uMaxSize)`

`sValue` is what the box starts with, all selected. If OK was clicked it returns `true` and `sValue` has what was typed, at most
`uMaxSize - 1` characters. Otherwise `sValue` stays as it was. The text can be empty.

## OpenFileDialog and SaveFileDialog

```cpp
OpenFileDialog Dialog;
Dialog.SetDirectory("C:\\Docs");
if(Dialog.ShowDialog(this) == DIALOG_OK)
{
	this->Load(Dialog.FileName());
}
```

```cpp
SaveFileDialog Dialog;
Dialog.SetFileName("Notes.txt");
if(Dialog.ShowDialog(this) == DIALOG_OK)
{
	this->SaveTo(Dialog.FileName());
}
```

Both derive from `FileDialog`:

| Member | What it does |
|---|---|
| `SetDirectory(sDirectory)`, `Directory()` | Where it starts. A relative path is from the current directory, which is also the default |
| `SetFileName(sName)` | The name it suggests |
| `SetExtension(sExtension)` | Only displays files that end in this, like `".bxe"`. `NULL`, the default, displays all. The text is not copied: use a literal |
| `FileName()` | After `DIALOG_OK`: the complete path of the file |
| `SetText(sText)` | Another title |

- *Open* only accepts a file that exists.
- *Save* asks before it replaces a file. It does not add an extension.
- The user can type a name, a complete path or a directory. A double click on a directory opens it, and Backspace goes up.
- The dialog remembers its directory, as long as the object exists.

## FontDialog

```cpp
FontDialog Dialog;
Dialog.SetFixedWidthOnly(true);
Dialog.SetSelectedFont(this->Editor.TextFont());
if(Dialog.ShowDialog(this) == DIALOG_OK)
{
	this->Editor.SetFont(Dialog.SelectedFont());
}
```

The [fonts](../Libraries/Fonts.md) of `System\Fonts`, their sizes, bold, and an example of how it looks. *System* is `NULL`: the font of all windows,
or the one of the BIOS if only fonts with a fixed width are displayed and that is none.
Name `Fonts` in the `Build.bat` if the application also uses the font itself, like `Font::Get()` or `pFont->Name()`.

| Member | What it does |
|---|---|
| `SetFixedWidthOnly(bFixedOnly)` | Only displays the fonts with a fixed width, like a `TextEditor` needs. `false` by default |
| `SetSelectedFont(pFont)` | What it starts with |
| `SelectedFont()` | The font that was chosen, after `DIALOG_OK` |

## A dialog of your own

```cpp
#include "../../../Common/Forms/Forms.h"

class PersonDialog : public Form {
public:
	PersonDialog(void)
	{
		this->SetText("Person");
		this->SetBorderStyle(FORMBORDER_FIXED);
		this->SetCanMinimize(false);
		this->SetCanMaximize(false);
		this->SetShowInTaskbar(false);
		this->SetClientSize(280, 96);

		this->NameLabel.SetText("Name:");
		this->NameLabel.SetLocation(16, 20);
		this->Name.SetBounds(70, 16, 194, 24);

		this->Ok.SetText("OK");
		this->Ok.SetLocation(80, 56);
		this->Ok.Click.Add(this, &PersonDialog::OnOk);		//Checks first, so no SetDialogResult() here.
		this->Cancel.SetText("Cancel");
		this->Cancel.SetLocation(176, 56);
		this->Cancel.SetDialogResult(DIALOG_CANCEL);		//Closes the form by itself.

		this->Add(&this->NameLabel);
		this->Add(&this->Name);
		this->Add(&this->Ok);
		this->Add(&this->Cancel);
		this->SetAcceptButton(&this->Ok);
		this->SetCancelButton(&this->Cancel);
	}

	const char *PersonName(void) { return this->Name.Text(); }

private:
	void OnOk(Component *pSender)
	{
		if(!*this->Name.Text())
		{
			MessageBox::Show(this, "Type a name first.", "Person", MB_OK, ICON_WARNING);
			this->Name.Focus();
			return;											//Stays open.
		}
		this->SetDialogResult(DIALOG_OK);					//Closes it.
	}

	Label NameLabel;
	TextBox Name;
	Button Ok;
	Button Cancel;
};

class PeopleForm : public Form {
public:
	PeopleForm(void)
	{
		this->SetText("People");
		this->SetClientSize(260, 220);
		this->People.SetBounds(12, 12, 236, 160);
		this->AddButton.SetText("&Add...");
		this->AddButton.SetLocation(160, 182);
		this->AddButton.Click.Add(this, &PeopleForm::OnAdd);
		this->Add(&this->People);
		this->Add(&this->AddButton);
	}

private:
	void OnAdd(Component *pSender)
	{
		PersonDialog Dialog;
		if(Dialog.ShowDialog(this) == DIALOG_OK)
		{
			this->People.Add(Dialog.PersonName());		//The controls still have their values.
		}
	}

	ListBox People;
	Button AddButton;
};

extern "C" int ApplicationMain(void)
{
	PeopleForm Main;
	return Application::Run(&Main);
}
```

- `ShowDialog()` returns when the dialog is closed. Other forms and timers keep working meanwhile.
- It is placed over its owner, inside the work area.
- The object stays, so its controls can be read afterwards, and it can be displayed again.

## Constants

Private ones, in the `.cpp` files:

| Constant | Where | Value | Meaning |
|---|---|---|---|
| `MARGIN` | `MessageBox.cpp` | 16 | Pixels around the text and the buttons |
| `WRAP_CHARS` | `MessageBox.cpp` | 60 | Longer lines are wrapped, at a space |
| `BUTTON_WIDTH`, `BUTTON_HEIGHT` | `MessageBox.cpp` | 88, 26 | The size of a button |
| `BUTTON_GAP` | `MessageBox.cpp` | 8 | Pixels between two buttons |
| `ICON_GAP` | `MessageBox.cpp` | 14 | Pixels between the icon and the text |
| `CLIENT_WIDTH`, `CLIENT_HEIGHT` | `FileDialog.cpp` | 540, 390 | The size of a file dialog. It can be resized |
| `MARGIN` | `FileDialog.cpp` | 12 | Pixels at the sides |
| `TAG_DIRECTORY`, `TAG_FILE` | `FileDialog.cpp` | | The tags of the items in the list |
| `FILEDIALOG_MAX_DISKS` | `FileDialog.h` | 26 | The most disks in the list, one for each letter |
