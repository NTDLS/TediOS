# Mouse

`API/Mouse.h`. The mouse only works in [graphics mode](Graphics.md). In an application with forms, controls get the same `MOUSEEVENT` in
`OnMouseDown()` and the others.

```cpp
#include "../../../Common/Application/API.h"

extern "C" int ApplicationMain(void)
{
	if(!Graphics::Start(640, 480))
	{
		return 1;
	}
	Mouse::ShowPointer();
	uint *pScreen = (uint *)calloc(640 * 480, sizeof(uint));
	bool bEnd = !pScreen;
	while(!bEnd && !Keyboard::KillCommand())
	{
		WaitForInput();

		//Take all that has happened, then draw once.
		KEYPRESS Key;
		MOUSEEVENT Event;
		while(Keyboard::TryGetKey(&Key))
		{
			bEnd = bEnd || Key.uKey == KEY_ESCAPE;
		}
		while(Mouse::TryGetEvent(&Event))
		{
			if(Event.uButtons & MOUSEBUTTON_LEFT)
			{
				pScreen[Event.iY * 640 + Event.iX] = 0x00FFFF00;		//Draws while the button is down.
			}
		}
		Graphics::Draw(pScreen, 0, 0, 640, 480);
	}
	free(pScreen);
	return 0;
}
```

| Member | What it does |
|---|---|
| `Mouse::ShowPointer()` | Displays the pointer, which the kernel draws. `false` if there is no mouse |
| `Mouse::HidePointer()` | Hides it. An application starts without it |
| `Mouse::TryGetEvent(&Event)` | The next event, `false` if there is none. Never waits |
| `WaitForInput()` | Waits for a key or the mouse. Also returns after Ctrl+C |

After `WaitForInput()`, take keys and events until both return `false`. Otherwise it returns at once the next time.

## MOUSEEVENT

| Member | Meaning |
|---|---|
| `iX`, `iY` | Where the pointer is, on the screen. In a control: in that control |
| `iWheel` | Steps of the wheel since the last event. Negative is away from the user |
| `uButtons` | The buttons that are down: `MOUSEBUTTON_LEFT` (1), `MOUSEBUTTON_RIGHT` (2), `MOUSEBUTTON_MIDDLE` (4) |
| `uChanged` | The buttons that were just pressed or released. 0 if it only moved |
| `uModifiers` | `KEYMOD_*` that were down |
| `uReserved` | Not used |

A press is `(uChanged & uButtons & MOUSEBUTTON_LEFT)`, a release is `(uChanged & ~uButtons & MOUSEBUTTON_LEFT)`.

## Looking around

For games where the mouse turns the player: it can move on and on, without an edge of the screen.

| Member | What it does |
|---|---|
| `Mouse::Capture()` | Hides the pointer, which stays where it is. `false` if there is no mouse, or another application has the keyboard |
| `Mouse::GetMotion(&Motion)` | How far it moved since the last time, as `iX` and `iY` of a `MOUSEMOTION`. `false` when it is not captured any more |
| `Mouse::Release()` | Displays the pointer again |

A mouse that only sends positions, like in a generation 2 machine of Hyper-V, stops at the edge of the screen. There the movement goes on by itself,
until the mouse moves back.

It also ends when another window or console gets the keyboard, and with the application. Clicks still come, to the active window. In a form,
[GameView](../Libraries/Game.md#gameview) does all of this. Another control calls `Form::SetMouseOwner(this)` too, to get the clicks wherever
the hidden pointer is.
