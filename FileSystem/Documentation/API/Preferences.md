# Preferences

`API/Preferences.h`. The settings of the user that all applications share. They are in `System\Preferences.yaml`, on the disk that the application is on or else
on `C:`. The settings of one application are in [its own directory](Settings.md).

The *Preferences...* window of [Desktop](../Guide/Desktop.md#preferences) changes them, and so does an editor.

```yaml
theme: Light
accent:
shortTime: hh:mm tt
longTime: hh:mm:ss tt
shortDate: yyyy-MM-dd
longDate: dddd, MMMM d, yyyy
timeZone: +00:00
summerTime: none
doubleClickTime: 500
wheelLines: 3
font: Roboto
fontSize: 10
```

| Name | Default | What it is |
|---|---|---|
| `theme` | `Light` | The [theme](../Guide/Themes.md): a file of `AppData\Desktop\Themes`, without the `.yaml` |
| `accent` | | A color like `"#0078D7"` for title bars and what is selected, instead of the ones of the theme |
| `shortTime` | `hh:mm tt` | The time without seconds, like on the taskbar: `04:47 PM` |
| `longTime` | `hh:mm:ss tt` | The time with seconds, like in Clock and the command `time`: `04:47:09 PM` |
| `shortDate` | `yyyy-MM-dd` | The date in lists, like in `dir`, FileMan, `unzip -l` and `scheduler list`. There, `shortTime` follows it |
| `longDate` | `dddd, MMMM d, yyyy` | The date of the command `date`: `Sunday, December 20, 2026` |
| `timeZone` | `+00:00` | How far the clock is ahead of UTC in winter: `-05:00` for New York, `+01:00` for Berlin |
| `summerTime` | `none` | When it is an hour more: `us` for the rules of the USA and Canada, `eu` for those of Europe |
| `doubleClickTime` | `500` | The longest time between the clicks of a double click, in milliseconds. From 100 to 5000 |
| `wheelLines` | `3` | How many lines one step of the wheel scrolls. From 1 to 100 |
| `font` | `System` | The [font](../Libraries/Fonts.md) of all windows, one of `System\Fonts` by its name: `Roboto`, `Cascadia Mono`. `System` is the one of the BIOS. TediOS comes with `Roboto` in the file |
| `fontSize` | `10` | Its size in points, from 8 to 12. The font of the BIOS has only one size |

The time zone does not change the clock of the PC, which already has the time of the user. It is for times that come in UTC, like in `ntptime`, and in the certificates of [HTTPS](../Libraries/Tls.md#who-the-server-is).

All windows display a change at once when it is made in the Preferences window, and within a second or two after a change of the file. A font that is not there or is damaged gives the
font of the BIOS. The console, `edit`, and the pages of the browser always have that one.

Dates and times are written as in C#:

| Part | What it is |
|---|---|
| `hh`, `h` | The hour from 1 to 12, with or without a zero in front |
| `HH`, `H` | The hour from 0 to 23 |
| `mm`, `m` | The minutes |
| `ss`, `s` | The seconds |
| `tt` | `AM` or `PM` |
| `yyyy`, `yy` | The year, with four or two digits |
| `MMMM`, `MMM` | The name of the month, or its first three letters |
| `MM`, `M` | Its number, with or without a zero in front |
| `dddd`, `ddd` | The name of the day, or its first three letters |
| `dd`, `d` | The day of the month |

Everything else is displayed as it is, so `HH:mm` is `16:47`. Text between two `'` is too, also with letters from the table. Without the file, without one of
the names, or with a number outside of its limits, the default is used. Each setting is one line, a
value can be in quotes, and lines that start with `#` are comments. `install` does not replace the file.

## In an application

```cpp
#include "../../../Common/Application/API.h"
#include "../../../Common/sprintf.H"

extern "C" int ApplicationMain(void)
{
	Preferences Prefs;
	SystemTime Now;
	GetTime(&Now);
	char sTime[PREFERENCES_TEXT_SIZE];
	Prefs.FormatTime(&Now, false, sTime, sizeof(sTime));
	printf("\nIt is %s.", sTime);
	return 0;
}
```

| Member | What it does |
|---|---|
| `Preferences()` | Reads the file |
| `Refresh(bAlways = false)` | Reads it again if it has changed, or always, and is `true` then. For an application that displays a clock |
| `Set(sName, sValue)` | Changes a value in memory |
| `Save()` | Writes the changed values to the file. The rest of it stays, with the comments. `false` with `FileSystem::LastErrorText()` if that failed |
| `Preferences::Format(sFormat, pDate, pTime, sOut, uSize)` | The text for any format, like `"HH:mm"`. The date or the time can be `NULL` |
| `FormatTime(&Time, bSeconds, sOut, uSize)` | The time as `longTime` or `shortTime` |
| `FormatDate(&Date, bLong, sOut, uSize)` | The date as `longDate` or `shortDate` |
| `FormatFileTime(&Modified, sOut, uSize)` | The short date and time of a `SYSFILETIME`, or an empty text if the file has none |
| `FileTimeWidth()` | How many characters the longest one of those has, for a column |
| `UtcOffset(uTime)` | The minutes that the user is ahead of UTC at a time in seconds since 1970, with summer time |
| `DoubleClickTime()`, `WheelLines()` | The settings of the mouse |
| `FontName()`, `FontSize()` | The font of all windows. An application with forms uses `Painter::TextFont()` |
| `GetInt(sName, iDefault, iMin, iMax)` | A number, or the default if it is none or outside of the limits |
| `Get(sName, sDefault)` | The text of any setting, or the default if it is not there or empty |

`PREFERENCES_TEXT_SIZE` (320) has room for a date with a time. An application with forms has the object already: `Application::Prefs()`, which is read again
when the user changes something. Do not make a global `Preferences` or put one in a global object, because their constructors do not run. Use a pointer.

An application that calls `Save()` tells the others with `Desktop::PreferencesChanged()`: each reads the file again and draws its windows.

Use it for a date or time that a person reads. Logs, the history of the browser and the guest book keep `2026-12-20 16:47`, which sorts by itself and does
not change when the setting does.

To add a setting, put it in `FileSystem\System\Preferences.yaml` with a comment, and in the table above. Only what more than one application uses belongs there.
