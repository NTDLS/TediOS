# Associations: which application opens a file

`System\Associations.yaml` says which applications open which files. Desktop and Explore use it for every file that is not an application, and
Desktop not for shortcuts.

```yaml
associations:
  # Pictures
  - extensions: [png, bmp]
    applications: [ImageView, Paint]

  # Sound
  - extensions: [wav]
    applications: [Player]

  # SQLite databases
  - extensions: [db]
    applications: [SQLStudio]

  # Markdown
  - extensions: [md]
    applications: [MarkDown, Notepad]

  # Projects and source, for Visual Dev
  - extensions: [vdproj, c, cc, cpp, cxx, h, hh, hpp, inl, asm, s]
    applications: [VisualDev, Notepad]

  # Text files
  - extensions: [txt, log, ini, csv, json, yaml, xml, sh, lnk]
    applications: [Notepad]
```

- `extensions` are the ends of the names, without the dot. Capitals do not matter.
- `applications` are names found like the shell finds them (`PATH`, `.bxe` added), or complete paths. The first one opens the file, so another
  order makes another one the default. They get the path of the file, in double quotes.
- One extension or one application can be without a list: `extensions: png`.

The first association that has the extension is used. To add one, add another `- extensions:` with its `applications:` below the others. The file is
read again each time something is opened, so a change works at once.

It is `System\Associations.yaml` next to the directory of the application, like `C:\System` for `C:\Apps`, or else the one on `C:`, the CD or the boot
disk. It comes from `FileSystem\System` of the source. `install` does not replace one that is there.

## Open with

The menu of the right button of Desktop and Explore, and the File menu of Explore, have two items for it:

- *Open with* is a submenu with the applications for this kind of file, in this order. An application that is not there is gray, and so is the item when
  there are none.
- *Open with...* displays a form with the apps of all associations, those for this kind of file first. *Search for app* finds any other `.bxe` file.

A double click on a file that has no application displays the same form. So does one on a file whose application is not there, or when
`Associations.yaml` has a mistake, after a message that says what is wrong and on which line.

With *Always use this app* the choice goes into `Associations.yaml`: the app becomes the first one for the extension, and the applications that it
had stay in the submenu. TediOS writes the whole file again for that, so comments and anything else that you added to it are lost. A file with a
mistake is not replaced, and nothing can be saved on a CD. The box is gray for files without an extension and for applications.

## In an application

Name `Forms Imaging Text Associations` in the `Build.bat`. This opens a file like Explore does, and has the two items in a menu:

```cpp
#include "../../../Common/Forms/Forms.h"
#include "../../../Common/Associations/OpenWith.h"
#include "../../../Common/sprintf.H"

class FilesForm : public Form {
public:
	FilesForm(void)
	{
		this->SetText("Files");
		this->SetClientSize(300, 160);
		this->Files.SetBounds(12, 12, 276, 136);
		this->Files.Add("C:\\System\\Startup.yaml");
		this->Files.Add("C:\\System\\Icons\\Computer_32.png");
		this->Files.ItemActivated.Add(this, &FilesForm::OnActivated);
		this->Files.SetContextMenu(&this->FileMenu);
		this->Add(&this->Files);

		this->OpenWith.AddTo(&this->FileMenu);
		this->OpenWith.Chosen.Add(this, &FilesForm::OnOpenWith);
		this->FileMenu.Opening.Add(this, &FilesForm::OnOpening);
	}

private:
	const char *Selected(void)
	{
		return (this->Files.SelectedIndex() >= 0) ? this->Files.ItemText(this->Files.SelectedIndex()) : NULL;
	}

	void OnActivated(Component *pSender)
	{
		char sApplication[APPLICATION_MAX_PATH];
		if(this->Selected() && OpenWithDialog::Find(this, this->Selected(), sApplication))
		{
			this->Start(sApplication, this->Selected());
		}
	}

	void OnOpening(Component *pSender) { this->OpenWith.SetFile(this, this->Selected()); }

	void OnOpenWith(Component *pSender) { this->Start(this->OpenWith.Process(), this->OpenWith.File()); }

	void Start(const char *sApplication, const char *sFile)
	{
		char sArguments[PATH_ARGUMENT_SIZE] = "";
		uint uId;
		(void)AddArgument(sArguments, sizeof(sArguments), sFile);
		if(StartApplication(sApplication, sArguments, &uId) != PROCESS_EXITED)
		{
			MessageBox::Show(this, "It could not be started.", "Files", MB_OK, ICON_ERROR);
		}
	}

	ListBox Files;
	ContextMenu FileMenu;
	OpenWithMenu OpenWith;
};

extern "C" int ApplicationMain(void)
{
	FilesForm Main;
	return Application::Run(&Main);
}
```

### OpenWithDialog

| Member | What it does |
|---|---|
| `OpenWithDialog::Find(pOwner, sFile, sOut)` | The application for a file: the one of `Associations.yaml`, or else the one that the user chooses. `false` if the user cancels |
| `OpenWithDialog::Ask(pOwner, sFile, sOut)` | Always displays the form |

`sOut` gets a complete path, and needs room for `APPLICATION_MAX_PATH` characters.

### OpenWithMenu

| Member | What it does |
|---|---|
| `AddTo(pMenu)` | Adds the two items to a menu |
| `SetFile(pOwner, sFile)` | Which file it is for, in `Opening` of the menu. `NULL` makes the items gray |
| `Chosen` | Event: the user chose an application |
| `ApplicationPath()`, `File()` | During `Chosen`: the complete path of the application, and the file |

The submenu has up to `OPENWITH_MAX_APPLICATIONS` (16) applications.

### FileAssociations

Reads and changes the file, without asking anything. `FileAssociations.h` only needs the library Text.

| Function | What it does |
|---|---|
| `Find(sFile, sOut, sWhy)` | The application that a file opens with, as a complete path. `false` if there is none: `sWhy` has what is wrong, or is empty if there is just no application |
| `SetDefault(sFile, sApplication, sWhy)` | From now on this application opens all files with this extension. `false` with the reason in `sWhy` |
| `Load(&Document, sWhy)` | The whole file, as a [DataDocument](Text.md). Empty when there is no file |
| `ApplicationsFor(&Document, sFile)` | The applications for a file, `NULL` if there are none |
| `FirstValue(pNode)`, `NextValue(pNode, pValue)` | Goes through them, whether it is one value or a list |
| `ExtensionOf(sFile)` | `txt` of `C:\Notes.txt` |
| `SameApplication(s1, s2)` | `Paint` and `C:\Apps\Paint.bxe` are the same |

`sWhy` needs `ASSOCIATIONS_WHY_SIZE` (512) characters.

### Constants of the form

Private, in `OpenWith.cpp`:

| Constant | Value | Meaning |
|---|---|---|
| `CLIENT_WIDTH`, `CLIENT_HEIGHT` | 400, 312 | The size of the form |
| `MARGIN` | 12 | Pixels at the sides |
| `BUTTON_WIDTH` | 88 | The width of OK and Cancel |
