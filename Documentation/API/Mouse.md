# Mouse

`API/Mouse.h`. The mouse only works in [graphics mode](Graphics.md). In a program with forms, controls get the same `MOUSEEVENT` in
`OnMouseDown()` and the others.

```cpp
#include "../../../Common/Program/API.h"

extern "C" int ProgramMain(void)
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
| `Mouse::ShowPointer()` | Shows the pointer, which the kernel draws. `false` if there is no mouse |
| `Mouse::HidePointer()` | Hides it. A program starts without it |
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
