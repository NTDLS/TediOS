# Desktop and forms

`API/Desktop.h`, `API/FormSurface.h` and `API/HostedConsole.h`: what the [Forms library](../Forms/README.md) is built on. **Applications use Forms**,
and do not need this page. [How it works](../Forms/Design.md) explains the design.

A desktop is a console in graphics mode with the forms of several applications. An application is on the desktop of the application that started it.
One that was started elsewhere, like by a service from `Startup.yaml`, can get on it with `Desktop::Join()`. Forms applications do that by themselves.
The kernel keeps the forms, puts them on the screen, and sends the events. The application draws its own forms, all of them.

## Example

`Source/Apps/DesktopTest` is a complete application that has forms without the Forms library. This is the least that one needs:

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
	FormSurface Surface;
	if(!Surface.Create(100, 100, uSize, uSize, "Form"))
	{
		return 1;
	}
	uint *pPixels = Surface.Pixels();
	for(uint uPixel = 0; uPixel < uSize * uSize; uPixel++)
	{
		pPixels[uPixel] = 0x00FFFFFF;
	}
	Surface.Draw(0, 0, uSize, uSize);			//Draw first, then display it.
	Surface.SetState(FORMSTATE_NORMAL);
	Surface.Activate();

	FORMEVENT Event;
	while(Desktop::WaitEvent(&Event))				//Until Ctrl+C.
	{
		if(Event.uType == FORMEVENT_KEY && Event.Key.uKey == KEY_ESCAPE)
		{
			break;
		}
		if(Event.uType == FORMEVENT_MOUSE && (Event.Mouse.uButtons & MOUSEBUTTON_LEFT)
			&& Event.Mouse.iX >= 0 && Event.Mouse.iX < (int)uSize && Event.Mouse.iY >= 0 && Event.Mouse.iY < (int)uSize)
		{
			pPixels[Event.Mouse.iY * uSize + Event.Mouse.iX] = 0;
			Surface.Draw(Event.Mouse.iX, Event.Mouse.iY, 1, 1);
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
| `List(pOut, uMaxCount)` | All forms, from the top down, as `SYSFORMINFO`. Returns how many, also those that did not fit |
| `WaitEvent(&Event, uTimeout = WAIT_FOREVER)` | The next event for any form of this application. `false` if the time was up, or after Ctrl+C |
| `SetWorkArea(iX, iY, uWidth, uHeight)` | What maximized forms get. Only for the owner of the desktop, the application that created it |
| `SetSize(uWidth, uHeight)` | Another size of `Graphics::GetMode()`, only for the owner of the desktop. The forms stay, and get `FORMEVENT_SCREENSIZE`. The work area leaves out as much as before. `false` if it could not be set, then the desktop keeps the size that it had |
| `PreferencesChanged()` | After a change of the [preferences](Preferences.md) or the theme: each application with a form gets `FORMEVENT_PREFERENCES` |
| `StartDrag(uForm, sPaths, uCount, uButton)` | Drags files, while this button is down on the form. Until it is released, or Esc, the forms get the drag events below instead of the mouse. [Forms](../Forms/DragAndDrop.md) do this with `DoDragFiles()` |
| `GetDrag(uId, &uCount)` | The paths that are dragged, `uId` is the `uData` of the event. Release them with one `free()`. `NULL` when something else is dragged since then |
| `Activate(uForm)`, `SetState(uForm, uState)` | Any form, for the owner of the desktop, like a taskbar |

| Member of `SYSDESKTOPINFO` | Meaning |
|---|---|
| `uWidth`, `uHeight` | The size of the screen |
| `uOwnerId` | The application that created it. When that ends, so does the desktop |
| `iWorkX`, `iWorkY`, `uWorkWidth`, `uWorkHeight` | The work area |

## FormSurface

| Member | What it does |
|---|---|
| `Create(iX, iY, uWidth, uHeight, sTitle, uFlags = 0)` | A new form, hidden. Draw it and then display it with `SetState(FORMSTATE_NORMAL)` |
| `Destroy()`, `IsOpen()` | The destructor does this too |
| `Handle()` | `uForm` of the events. 0 when closed |
| `SetBounds(iX, iY, uWidth, uHeight)` | Place and size. After a new size, draw all of it |
| `SetState(uState)`, `SetTitle(sTitle)`, `Activate()` | |
| `Pixels()` | The pixels of the whole form, 0x00RRGGBB. The kernel uses the same memory. They move when the form gets a new size. `NULL` when closed |
| `Draw(uX, uY, uWidth, uHeight)` | Displays a part of the form, after its pixels were changed |
| `X()`, `Y()`, `Width()`, `Height()` | As they were set last |

| Flag | Value | Meaning |
|---|---|---|
| `FORM_BOTTOM` | 1 | Always below the others, like the background of Desktop |
| `FORM_TOPMOST` | 2 | Always above the others, like a menu |
| `FORM_NOTASKBAR` | 4 | Not on the taskbar |
| `FORM_NOACTIVATE` | 8 | A click does not take the keys from the active form |
| `FORM_NOMOUSE` | 16 | The mouse goes to what is below it |

| State | Value | Meaning |
|---|---|---|
| `FORMSTATE_HIDDEN` | 0 | Not on the screen |
| `FORMSTATE_NORMAL` | 1 | |
| `FORMSTATE_MINIMIZED` | 2 | Not on the screen, but on the taskbar |
| `FORMSTATE_MAXIMIZED` | 3 | The application sets its bounds to the work area itself |

`FORMCREATE` is what `Create()` gives the kernel. `SYSFORMINFO` has `uForm`, `uProcessId`, `iX`, `iY`, `uWidth`, `uHeight`, `uFlags`,
`uState`, `bActive` and `sTitle`, which is `FORM_TITLE_SIZE` (64) with the 0.

## FORMEVENT

`uType` says what it is, `uForm` which form it is for, and the others depend on the type:

| Type | Value | Meaning |
|---|---|---|
| `FORMEVENT_MOUSE` | 1 | `Mouse`, relative to the form. `iScreenX` and `iScreenY` are on the screen. The form that a button was pressed in gets all until it is released |
| `FORMEVENT_MOUSELEAVE` | 2 | The pointer has left the form |
| `FORMEVENT_KEY` | 3 | `Key` |
| `FORMEVENT_ACTIVATED` | 4 | It gets the keys now |
| `FORMEVENT_DEACTIVATED` | 5 | It does not get them any more |
| `FORMEVENT_STATE` | 6 | The owner of the desktop changed its state to `uData` |
| `FORMEVENT_DESKTOP` | 7 | Only for the owner of the desktop: something about the form `uForm` changed, see `List()` |
| `FORMEVENT_CONSOLE` | 8 | The console of the process `uData`, which this one hosts, changed |
| `FORMEVENT_MENUKEY` | 9 | Only for the owner of the desktop: the Windows key was pressed, in any form |
| `FORMEVENT_CLOSE` | 10 | The system [shuts down](../Kernel/HyperV.md#shutting-down): close the form. If it is still open after 15 seconds, the process is terminated |
| `FORMEVENT_SCREENSIZE` | 11 | The desktop has another size, see `GetInfo()`. The form is where it was, which can be off the screen. [Forms](../Forms/Form.md) move themselves |
| `FORMEVENT_PREFERENCES` | 12 | The user changed the preferences or the theme. Once for each process, for any form of it. [Forms](../Guide/Themes.md) read them and draw everything again |
| `FORMEVENT_DRAG` | 13 | Files are dragged over it: `Mouse`, with the button that drags as `uChanged`. `uData` is for `GetDrag()` |
| `FORMEVENT_DROP` | 14 | They were dropped on it, the same |
| `FORMEVENT_DRAGLEAVE` | 15 | They are not over it any more, or Esc was pressed |
| `FORMEVENT_DRAGEND` | 16 | For the form that called `StartDrag()`: it is over |

There is no event to draw: the kernel has the pixels of every form.

## HostedConsole

Displays the console of another process in this one, like *Cmd*. [ConsoleView](../Controls/ConsoleView.md) is the control for it.

| Member | What it does |
|---|---|
| `Start(sPath, sArguments, &uId, &Options)` | Like `StartApplication()`, but this application displays its console. Options can be left out |
| `GetInfo(uId, &Info)` | A `SYSCONSOLEINFO`. `false` once it was killed. The next change after it sends a `FORMEVENT_CONSOLE` |
| `ReadLines(uId, uLine, uCount, pOut)` | Lines of the console, `uWidth` values for each: the low byte is the character, the high one its colors |
| `SendKey(uId, &Key)` | Gives it a key |
| `Break(uId)` | Ctrl+C |
| `WaitForChange(uId, uTimeout)` | For an application without forms: waits for the next change after `GetInfo()`. `false` if the time was up, or the console is gone |

The options are a `SYSCONSOLESTART`. A member that is 0 keeps the normal value:

| Member of `SYSCONSOLESTART` | Meaning |
|---|---|
| `uWidth`, `uHeight` | The size of the console, with at most `CONSOLE_MAX_CELLS` (7920) characters. It can not change later. Without it, the console is as large as the first one |
| `bTextOnly` | Applications on it can not use graphics, and the host gets no `FORMEVENT_CONSOLE`: use `WaitForChange()`. `sshserv` does this |

| Member of `SYSCONSOLEINFO` | Meaning |
|---|---|
| `uWidth`, `uHeight` | The size of its screen in characters |
| `uX`, `uY`, `bCursor` | The cursor, and whether it is displayed |
| `uFirstLine`, `uTopLine` | Lines are counted from the start. The oldest one that is kept, and the first one of the screen |
| `iExitCode` | The exit code, once it has ended |
| `bGraphics` | An application on it uses graphics, and has the whole screen |
| `uResult` | `PROCESS_RUNNING`, or how it [ended](Applications.md#processresult) |

`CONSOLE_HISTORY_LINES` (500) lines that scrolled off are kept. When the host ends, so does the other application.
