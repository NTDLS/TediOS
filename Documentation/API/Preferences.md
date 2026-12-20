# Preferences

`API/Preferences.h`. The settings of the user that all programs share. They are in `System\Preferences.yaml`, on the disk that the program is on or else
on `C:`. The settings of one program are in [its own folder](Settings.md).

```yaml
shortTime: hh:mm tt
longTime: hh:mm:ss tt
```

| Name | Default | What it is |
|---|---|---|
| `shortTime` | `hh:mm tt` | The time without seconds, like on the taskbar: `04:47 PM` |
| `longTime` | `hh:mm:ss tt` | The time with seconds, like in Clock and the command `time`: `04:47:09 PM` |

A time is written as in C#:

| Part | What it is |
|---|---|
| `hh`, `h` | The hour from 1 to 12, with or without a zero in front |
| `HH`, `H` | The hour from 0 to 23 |
| `mm`, `m` | The minutes |
| `ss`, `s` | The seconds |
| `tt` | `AM` or `PM` |

Everything else is shown as it is, so `HH:mm` is `16:47`. Without the file, or without one of the names, the default is used. Each setting is one line, a
value can be in quotes, and lines that start with `#` are comments. `install` does not replace the file.

## In a program

```cpp
#include "../../../Common/Program/API.h"
#include "../../../Common/sprintf.H"

extern "C" int ProgramMain(void)
{
	Preferences Prefs;
	SystemTime Now;
	GetTime(&Now);
	char sTime[PREFERENCES_TIME_SIZE];
	Prefs.FormatTime(&Now, false, sTime, sizeof(sTime));
	printf("\nIt is %s.", sTime);
	return 0;
}
```

| Member | What it does |
|---|---|
| `Preferences()` | Reads the file |
| `Refresh()` | Reads it again if it has changed, and is `true` then. For a program that shows a clock |
| `FormatTime(&Time, bSeconds, sOut, uSize)` | The time as `longTime` or `shortTime` |
| `Get(sName, sDefault)` | The text of any setting, or the default if it is not there or empty |

Use it for a time that a person reads. Logs and lists of files keep `2026-12-20 16:47`, which sorts by itself.

To add a setting, put it in `FileSystem\System\Preferences.yaml` with a comment, and in the table above. Only what more than one program uses belongs there.
