# Time

`API/Time.h`.

```cpp
#include "../../../Common/Application/API.h"
#include "../../../Common/sprintf.H"

extern "C" int ApplicationMain(void)
{
	const uint uStart = GetTickCount();
	do {
		SystemTime Now;
		GetTime(&Now);
		printf("\r%02d:%02d:%02d", Now.Hour, Now.Minute, Now.Second);
	} while(Sleep(1000));							//False after Ctrl+C.
	printf("\nThat was %u seconds.", (GetTickCount() - uStart) / 1000);
	return 0;
}
```

| Function | What it does |
|---|---|
| `GetTime(&Time)` | A `SystemTime`: `Hour` (0 to 23), `Minute`, `Second` |
| `GetDate(&Date)` | A `SystemDate`: `Year`, `Month` (1 to 12), `Date` (1 to 31), `Day` (0 is Sunday) |
| `GetTickCount()` | Milliseconds since the PC started. Starts again at 0 after 49 days: only use the difference of two |
| `Sleep(uMilliseconds)` | Waits without using the CPU. `false` if Ctrl+C ended it early |
| `PrintTime()`, `PrintDate()` | Prints them, like the shell does. They are as the user wants to see them, see [Preferences](Preferences.md) |
| `DayNumber(iYear, iMonth, iDay)` | The days since 1970-01-01, for the days between two dates |
| `DateOfDay(uDays, &Date)` | The other way, with the day of the week |

The time is the one of the clock of the PC, which is local time. It can not be set. How far it is from UTC is in the [Preferences](Preferences.md). `WAIT_FOREVER` is for timeouts, not for `Sleep()`.

In an application with forms, a [Timer](../Controls/Timer.md) does something every so often.
