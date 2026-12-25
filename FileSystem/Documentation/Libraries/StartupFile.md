# StartupFile: what runs when TediOS starts

`StartupFile/StartupFile.h` reads and changes `System\Startup.yaml`. The shell uses it to start the applications, and the application
[Startup](../Guide/Applications.md#startup) to display them. What the file can have is in [the shell](../Guide/Shell.md#startupyaml).

In `Build.bat`: `Text StartupFile`.

## Example

Adds an application that runs at each start:

```cpp
#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/StartupFile/StartupFile.h"

extern "C" int ApplicationMain(void)
{
	StartupFile *pFile = new StartupFile();	//Too large for the stack.
	char sWhy[STARTUPFILE_WHY_SIZE] = "There is not enough memory.";
	StartupEntry New;
	strcpy(New.sApplication, "notepad");
	New.FillName();
	const bool bAdded = New.SetArguments("C:\\Notes.txt") && pFile->Load(sWhy) && pFile->Add(&New) && pFile->Save(sWhy);
	if(!bAdded)
	{
		printf("%s\n", sWhy);
	}
	delete pFile;
	return bAdded ? 0 : 1;
}
```

## StartupFile

| Member | What it does |
|---|---|
| `Load(sWhy)` | Reads the file. False when it has a mistake: `sWhy` says which one, and there are no entries. Having no file is right |
| `Save(sWhy)` | Writes it. False when that failed, the old file is still there then |
| `Changed()` | The file is another one than at the last `Load()` or `Save()` |
| `Path()`, `SearchPath()` | The path of the file, and the directories for `PATH`, with `;` |
| `Count()`, `Entry(uIndex)` | The entries, from the first that starts to the last |
| `Add(pEntry)`, `Set(uIndex, pEntry)` | Copy it. False without memory, or with more than `STARTUPFILE_MAX_ENTRIES` (256) |
| `SetEnabled(uIndex, bEnabled)`, `Remove(uIndex)`, `Swap(uIndex, uOther)` | Change the list |
| `FindFile(sOut)` | The path of the file on the disk that TediOS started from, or else on `C:` |

Nothing is written before `Save()`. That keeps the comments: only an entry that was changed with `Set()` is written again as a whole, and `SetEnabled()` changes one word. The
new text is read before it replaces the file, to be sure that it gives the same entries.

## StartupEntry

`sName`, `sApplication`, `sDirectory`, `bEnabled` and `bWait` can be set directly. `Arguments()` and `SetArguments(sText)` are for the arguments, which have any length.
`FillName()` gives an entry without a name that of its application.
