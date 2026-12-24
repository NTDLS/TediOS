# Settings

`API/AppSettings.h`. Whole numbers and short texts with a name that an application keeps on the disk, like settings, best times and the place of its window. They are in
`AppData\<application>\Settings.yaml` on the disk that the application is on.

```cpp
#include "../../../Common/Application/API.h"
#include "../../../Common/sprintf.H"

extern "C" int ApplicationMain(void)
{
	AppSettings Saved("Counter");			//Reads C:\AppData\Counter\Settings.yaml, if there is one.
	Saved.Set("starts", Saved.Get("starts") + 1);
	if(!Saved.Save())
	{
		printf("\nCan not save the settings.");	//Like on a CD.
	}
	printf("\nStarted %d times.", Saved.Get("starts"));
	return 0;
}
```

| Member | What it does |
|---|---|
| `AppSettings(sApplicationName)` | Reads the file. The name is the one of the directory |
| `Get(sName, iDefault = 0)` | The value, or the default if it was never set |
| `Set(sName, iValue)` | Changes it in memory |
| `GetText(sName, sDefault = "")` | The same for a text. It is valid until the next change |
| `SetText(sName, sText)` | One line. The rest is cut off |
| `Save()` | Writes all of them, and makes the directory the first time. `false` if that was not possible |
| `AppSettings::GetPath(sApplicationName, sFile, sPath)` | The path of another file of that directory, like `C:\AppData\Solitaire\Cards.png`. `sPath` has room for `APPLICATION_MAX_PATH` |

Every application has a directory of its own, also when two of them need the same file. What all applications share is in [Preferences](Preferences.md).

| Constant | Value | Meaning |
|---|---|---|
| `APPSETTINGS_MAX_VALUES` | 32 | Names in one file |
| `APPSETTINGS_NAME_SIZE` | 32 | Characters of a name, with the zero at the end. Letters, digits and `_` |
| `APPSETTINGS_TEXT_SIZE` | 64 | Characters of a text, with the zero at the end |
