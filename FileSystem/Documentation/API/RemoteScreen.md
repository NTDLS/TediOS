# Remote screen

`API/RemoteScreen.h`. The screen of the system for somebody at another one: what is on it, and keys and a mouse for it.
[`rdpserv`](../Guide/Applications.md#rdpserv) is made with it.

It is the screen as it is, whichever application has it: the desktop, a game that uses all of it, or the text of the shell. Only one application at a time
can do this.

```cpp
#include "../../../Common/Application/API.h"
#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"

//Types an "a" for whoever has the screen, and displays how large that is.
extern "C" int ApplicationMain(void)
{
	SYSSCREENSTATE State;
	ushort *pText = (ushort *)malloc(SCREEN_TEXT_BYTES);
	if(!pText || !RemoteScreen::Start() || !RemoteScreen::Read(&State, NULL, 0, 0, pText))
	{
		return 1;
	}
	printf("\n%u x %u %s", State.uWidth, State.uHeight, State.bText ? "characters" : "pixels");

	SCREENINPUT Input;
	memset(&Input, 0, sizeof(Input));
	Input.uType = SCREENINPUT_KEY;
	Input.uKey = KEY_A;
	Input.bDown = true;
	RemoteScreen::Send(&Input);
	RemoteScreen::Stop();	//Also releases the key.
	free(pText);
	return 0;
}
```

| Function | What it does |
|---|---|
| `Start()` | `false` if another application does this. In the one that does it already, everything counts as changed again |
| `Stop()` | Ends it, and releases the keys and the buttons that are down. This also happens when the application ends |
| `Read(&State, pPixels, uWidth, uHeight, pText)` | What is on the screen now. It does not wait for a change. `false` without `Start()` or without memory |
| `SetSize(uWidth, uHeight)` | Gives the desktops this size, from 200 x 200 to 4096 x 4096. 0, 0 gives them their own size again, and so does `Stop()` |
| `Send(&Input, bForce)` | A key or the mouse. `false` if nobody has taken the last ones yet: try it again soon. With `bForce`, the oldest is lost then |

## The picture

In graphics mode, `Read()` copies the tiles that have changed since the last time to `pPixels`, a buffer for the whole screen with 0x00RRGGBB. `uTiles` has
a bit for each of them. They are `SCREEN_TILE_WIDTH` x `SCREEN_TILE_HEIGHT` pixels, 64 x 60. What was drawn again without being different does not count.

`SetSize()` also works for a size that the screen does not have. The card then gets the smallest one in which it fits, with black around the desktop, or the
largest one, on which the desktop is drawn smaller. The pixels of `Read()` are always those of the desktop itself. A new desktop starts with this size too. The user
can still choose another one in *Preferences*, until the next `SetSize()`.

The size can change at any time. When that of the buffer is not that of the screen, only the state comes back: make a new buffer, and call it again.
Then everything has changed.

In text mode, `bText` is set, and `pText` always gets all characters with their colors.

The pointer of the mouse is not in the pixels, because the other side has its own. `bPointer` says whether an application displays it.

## The keys and the mouse

They go the same way as those of a keyboard and a mouse at the system itself, which still work too. So Ctrl+C and Alt+F1 also do what they always do.

| `uType` | Members |
|---|---|
| `SCREENINPUT_KEY` | `uKey` is a `KEY_*` of [Keyboard](Keyboard.md), also Shift and the others, and `bDown`. A key that repeats is down again |
| `SCREENINPUT_CHARACTER` | `uKey` is a character, without a key |
| `SCREENINPUT_MOUSE` | `iX` and `iY` in pixels, `uButtons` that are down now, and `iWheel` |
| `SCREENINPUT_LOCKS` | `uKey` says which of Num Lock and Caps Lock are on, `SCREENLOCK_*`. All keys are released |

The system calls are in [SystemCalls.md](SystemCalls.md#remote-screen). In the kernel, it is `Desktop/RemoteScreen.cpp`.
