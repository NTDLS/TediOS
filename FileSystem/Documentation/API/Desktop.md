# Desktop and windows

`API/Desktop.h`, `API/Window.h` and `API/HostedConsole.h`: what the [Forms library](../Forms/README.md) is built on. **Applications use Forms**,
and do not need this page. [How it works](../Forms/Design.md) explains the design.

A desktop is a console in graphics mode with the windows of several applications. An application is on the desktop of the application that started it.
One that was started elsewhere, like by a service from `Startup.yaml`, can get on it with `Desktop::Join()`. Forms applications do that by themselves.
The kernel keeps the windows, puts them on the screen, and sends the events. The application draws its own windows, all of them.

## Example

`Source/Apps/WinTest` is a complete application with windows and without forms. This is the least that one needs:

```cpp
#include "../../../Common/Application/API.h"

extern "C" int ApplicationMain(void)
{
	SYSDESKTOPINFO Info;
	if(!Desktop::GetInfo(&Info) && !Desktop::Create(640, 480, 0x00306080))
	{
		return 1;
	}
	const uint uSize = 200;
	Window Win;
	if(!Win.Create(100, 100, uSize, uSize, "Window"))
	{
		return 1;
	}
	uint *pPixels = Win.Pixels();
	for(uint uPixel = 0; uPixel < uSize * uSize; uPixel++)
	{
		pPixels[uPixel] = 0x00FFFFFF;
	}
	Win.Draw(0, 0, uSize, uSize);			//Draw first, then display it.
	Win.SetState(WINDOWSTATE_NORMAL);
	Win.Activate();

	WINDOWEVENT Event;
	while(Desktop::WaitEvent(&Event))				//Until Ctrl+C.
	{
		if(Event.uType == WINDOWEVENT_KEY && Event.Key.uKey == KEY_ESCAPE)
		{
			break;
		}
		if(Event.uType == WINDOWEVENT_MOUSE && (Event.Mouse.uButtons & MOUSEBUTTON_LEFT)
			&& Event.Mouse.iX >= 0 && Event.Mouse.iX < (int)uSize && Event.Mouse.iY >= 0 && Event.Mouse.iY < (int)uSize)
		{
			pPixels[Event.Mouse.iY * uSize + Event.Mouse.iX] = 0;
			Win.Draw(Event.Mouse.iX, Event.Mouse.iY, 1, 1);
		}
	}
	return 0;
}
```

## Desktop

| Member | What it does |
|---|---|
| `Create(uWidth, uHeight, uColor)` | Turns the console into a desktop, in a size of `Graphics::GetMode()`. `false` if it is on one already |
| `GetInfo(&Info)` | The desktop that the application is on, `false` if none |
| `IsRunning()` | There is a desktop, also when this application is not on it |
| `Join()` | Gets this application on the desktop that runs. `false` if there is none |
| `List(pOut, uMaxCount)` | All windows, from the top down, as `SYSWINDOWINFO`. Returns how many, also those that did not fit |
| `WaitEvent(&Event, uTimeout = WAIT_FOREVER)` | The next event for any window of this application. `false` if the time was up, or after Ctrl+C |
| `SetWorkArea(iX, iY, uWidth, uHeight)` | What maximized windows get. Only for the owner of the desktop, the application that created it |
| `SetSize(uWidth, uHeight)` | Another size of `Graphics::GetMode()`, only for the owner of the desktop. The windows stay, and get `WINDOWEVENT_SCREENSIZE`. The work area leaves out as much as before. `false` if it could not be set, then the desktop keeps the size that it had |
| `PreferencesChanged()` | After a change of the [preferences](Preferences.md) or the theme: each application with a window gets `WINDOWEVENT_PREFERENCES` |
| `Activate(uWindow)`, `SetState(uWindow, uState)` | Any window, for the owner of the desktop, like a taskbar |

| Member of `SYSDESKTOPINFO` | Meaning |
|---|---|
| `uWidth`, `uHeight` | The size of the screen |
| `uOwnerId` | The application that created it. When that ends, so does the desktop |
| `iWorkX`, `iWorkY`, `uWorkWidth`, `uWorkHeight` | The work area |

## Window

| Member | What it does |
|---|---|
| `Create(iX, iY, uWidth, uHeight, sTitle, uFlags = 0)` | A new window, hidden. Draw it and then display it with `SetState(WINDOWSTATE_NORMAL)` |
| `Destroy()`, `IsOpen()` | The destructor does this too |
| `Handle()` | `uWindow` of the events. 0 when closed |
| `SetBounds(iX, iY, uWidth, uHeight)` | Place and size. After a new size, draw all of it |
| `SetState(uState)`, `SetTitle(sTitle)`, `Activate()` | |
| `Pixels()` | The pixels of the whole window, 0x00RRGGBB. The kernel uses the same memory. They move when the window gets a new size. `NULL` when closed |
| `Draw(uX, uY, uWidth, uHeight)` | Displays a part of the window, after its pixels were changed |
| `X()`, `Y()`, `Width()`, `Height()` | As they were set last |

| Flag | Value | Meaning |
|---|---|---|
| `WINDOW_BOTTOM` | 1 | Always below the others, like the background of Desktop |
| `WINDOW_TOPMOST` | 2 | Always above the others, like a menu |
| `WINDOW_NOTASKBAR` | 4 | Not on the taskbar |
| `WINDOW_NOACTIVATE` | 8 | A click does not take the keys from the active window |

| State | Value | Meaning |
|---|---|---|
| `WINDOWSTATE_HIDDEN` | 0 | Not on the screen |
| `WINDOWSTATE_NORMAL` | 1 | |
| `WINDOWSTATE_MINIMIZED` | 2 | Not on the screen, but on the taskbar |
| `WINDOWSTATE_MAXIMIZED` | 3 | The application sets its bounds to the work area itself |

`WINDOWCREATE` is what `Create()` gives the kernel. `SYSWINDOWINFO` has `uWindow`, `uProcessId`, `iX`, `iY`, `uWidth`, `uHeight`, `uFlags`,
`uState`, `bActive` and `sTitle`, which is `WINDOW_TITLE_SIZE` (64) with the 0.

## WINDOWEVENT

`uType` says what it is, `uWindow` which window it is for, and the others depend on the type:

| Type | Value | Meaning |
|---|---|---|
| `WINDOWEVENT_MOUSE` | 1 | `Mouse`, relative to the window. `iScreenX` and `iScreenY` are on the screen. The window that a button was pressed in gets all until it is released |
| `WINDOWEVENT_MOUSELEAVE` | 2 | The pointer has left the window |
| `WINDOWEVENT_KEY` | 3 | `Key` |
| `WINDOWEVENT_ACTIVATED` | 4 | It gets the keys now |
| `WINDOWEVENT_DEACTIVATED` | 5 | It does not get them any more |
| `WINDOWEVENT_STATE` | 6 | The owner of the desktop changed its state to `uData` |
| `WINDOWEVENT_DESKTOP` | 7 | Only for the owner of the desktop: something about the window `uWindow` changed, see `List()` |
| `WINDOWEVENT_CONSOLE` | 8 | The console of the process `uData`, which this one hosts, changed |
| `WINDOWEVENT_MENUKEY` | 9 | Only for the owner of the desktop: the Windows key was pressed, in any window |
| `WINDOWEVENT_CLOSE` | 10 | The system [shuts down](../Kernel/HyperV.md#shutting-down): close the window. If it is still open after 15 seconds, the process is terminated |
| `WINDOWEVENT_SCREENSIZE` | 11 | The desktop has another size, see `GetInfo()`. The window is where it was, which can be off the screen. [Forms](../Forms/Form.md) move themselves |
| `WINDOWEVENT_PREFERENCES` | 12 | The user changed the preferences or the theme. Once for each process, for any window of it. [Forms](../Guide/Themes.md) read them and draw everything again |

There is no event to draw: the kernel has the pixels of every window.

## HostedConsole

Displays the console of another process in this one, like *Cmd*. [ConsoleView](../Controls/ConsoleView.md) is the control for it.

| Member | What it does |
|---|---|
| `Start(sPath, sArguments, &uId, &Options)` | Like `StartApplication()`, but this application displays its console. Options can be left out |
| `GetInfo(uId, &Info)` | A `SYSCONSOLEINFO`. `false` once it was killed. The next change after it sends a `WINDOWEVENT_CONSOLE` |
| `ReadLines(uId, uLine, uCount, pOut)` | Lines of the console, `uWidth` values for each: the low byte is the character, the high one its colors |
| `SendKey(uId, &Key)` | Gives it a key |
| `Break(uId)` | Ctrl+C |
| `WaitForChange(uId, uTimeout)` | For an application without windows: waits for the next change after `GetInfo()`. `false` if the time was up, or the console is gone |

The options are a `SYSCONSOLESTART`. A member that is 0 keeps the normal value:

| Member of `SYSCONSOLESTART` | Meaning |
|---|---|
| `uWidth`, `uHeight` | The size of the console, with at most `CONSOLE_MAX_CELLS` (7920) characters. It can not change later. Without it, the console is as large as the first one |
| `bTextOnly` | Applications on it can not use graphics, and the host gets no `WINDOWEVENT_CONSOLE`: use `WaitForChange()`. `sshserv` does this |

| Member of `SYSCONSOLEINFO` | Meaning |
|---|---|
| `uWidth`, `uHeight` | The size of its screen in characters |
| `uX`, `uY`, `bCursor` | The cursor, and whether it is displayed |
| `uFirstLine`, `uTopLine` | Lines are counted from the start. The oldest one that is kept, and the first one of the screen |
| `iExitCode` | The exit code, once it has ended |
| `bGraphics` | An application on it uses graphics, and has the whole screen |
| `uResult` | `PROCESS_RUNNING`, or how it [ended](Applications.md#processresult) |

`CONSOLE_HISTORY_LINES` (500) lines that scrolled off are kept. When the host ends, so does the other application.
