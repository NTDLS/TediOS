# Keyboard

`API/Keyboard.h`. For applications without forms. A control gets the same `KEYPRESS` in `OnKeyDown()`.

```cpp
#include "../../../Common/Application/API.h"
#include "../../../Common/sprintf.H"

extern "C" int ApplicationMain(void)
{
	char sName[40];
	int iLength;
	printf("\nYour name: ");
	if(!Keyboard::GetText(sName, sizeof(sName), &iLength))
	{
		return 1;			//Ctrl+C.
	}
	printf("\nHello %s. Arrows move, Esc ends.\n", sName);

	int iPosition = 0;
	KEYPRESS Key;
	for(;;)
	{
		Keyboard::GetKey(&Key);
		if(Key.uKey == KEY_ESCAPE || Keyboard::KillCommand())
		{
			break;
		}
		iPosition += (Key.uKey == KEY_ARROWRIGHT) ? 1 : (Key.uKey == KEY_ARROWLEFT) ? -1 : 0;
		printf("\r%d   ", iPosition);
	}

	printf("\nReally stop (Y/N)? ");
	return Keyboard::GetAnswer("YN") == 'Y' ? 0 : 1;
}
```

| Member | What it does |
|---|---|
| `GetText(sOut, iMaxSize, &iLength)` | Lets the user type a line, until Enter. Returns `sOut`, or `NULL` after Ctrl+C, or Ctrl+Z on an empty line, which is the end of the input. Ctrl+V pastes, see [Clipboard](Clipboard.md). If the application has [an input](Applications.md#giving-an-application-its-input), the next line of that, and `NULL` at its end |
| `GetLine(&uLength)` | The same for a line of any length. Release it with `free()`. One that is typed has at most `KEYBOARD_LINE_SIZE` characters, 1536 with the 0: it has to fit on the screen. The length can be left out |
| `GetLine(&uLength, pComplete, pUserData)` | The same, and calls `pComplete(pUserData, sLine, uMaxSize, &iPosition, bBack)` when Tab is pressed. It can change the line and the position of the cursor, and returns `true` if it did. `bBack` is Shift+Tab |
| `GetKey()` | Waits for a key and returns its character, 0 for keys like the arrows |
| `GetKey(&Key)` | Waits for a key, with all about it |
| `TryGetKey(&Key)` | `false` at once if no key was pressed |
| `GetAnswer(sKeys)` | Waits for one of these capital letters and displays it. 0 after Ctrl+C |
| `Pause(sText)` | Displays a text and waits for a key |
| `GetState(&State)` | The keys that are down now, in a `KEYSTATE`. `false`, and no keys, if another application has the keyboard |
| `IsDown(&State, uKey)` | One of them |
| `KillCommand()` | Ctrl+C was pressed |
| `KillCommand(bValue)` | Sets that, and returns what it was. `false` forgets a Ctrl+C |
| `SetBreakAsKey(bKey)` | `true`: Ctrl+C is a key like all others, see [below](#ctrlc). Returns what it was |

## KEYPRESS

| Member | Meaning |
|---|---|
| `cCharacter` | What the key types, with Shift and Caps Lock in it. 0 if it types nothing, and always 0 while Ctrl or Alt is down |
| `uKey` | Which key it is, see below |
| `uModifiers` | `KEYMOD_SHIFT` (1), `KEYMOD_CTRL` (2) and `KEYMOD_ALT` (4) that were down |

Use `cCharacter` for text, and `uKey` for everything else. A shortcut like Ctrl+S is
`Key.uKey == KEY_S && (Key.uModifiers & KEYMOD_CTRL)`.

| Keys | Names |
|---|---|
| Letters | `KEY_A` to `KEY_Z` |
| Function keys | `KEY_F1` to `KEY_F12` |
| Arrows | `KEY_ARROWUP`, `KEY_ARROWDOWN`, `KEY_ARROWLEFT`, `KEY_ARROWRIGHT` |
| Around them | `KEY_HOME`, `KEY_END`, `KEY_PAGEUP`, `KEY_PAGEDOWN`, `KEY_INSERT`, `KEY_DELETE` |
| Others | `KEY_ESCAPE`, `KEY_BACKSPACE`, `KEY_TAB`, `KEY_RETURN`, `KEY_SPACE` |
| Windows keys | `KEY_LWIN` for both. Only `GetState()` has `KEY_RWIN` |

Digits and other signs have no name: use `cCharacter`. The values are the scan codes of the keyboard, so `KEY_A` is 30 and not `'A'`.
Home, the arrows and the other keys of that block have 128 added to theirs.

The numeric keypad types numbers. Without Num Lock, or with Shift, it has the arrows and the keys around them. Its Enter is
`KEY_RETURN`.

An application does not get Shift, Ctrl, Alt and the lock keys by themselves, nor Alt+F1, which goes to the shell.
The Windows key comes when it is released without another key in between, and on a desktop it opens the Task menu instead. The layout is US English.

## Held keys

For games. `KEYPRESS` repeats a held key like a typewriter, and only the last one. `GetState()` has all that are down at this moment, also Shift,
Ctrl and Alt: `KEY_LSHIFT`, `KEY_RSHIFT`, `KEY_CTRL` and `KEY_ALT`.

```cpp
KEYSTATE State;
Keyboard::GetState(&State);
iX += Keyboard::IsDown(&State, KEY_ARROWRIGHT) - Keyboard::IsDown(&State, KEY_ARROWLEFT);
```

A key that was pressed and released between two calls is missing. `uDown` has a bit for each `KEY_*`. In an application with forms,
[GameView](../Libraries/Game.md#gameview) does this.

## Ctrl+C

Ctrl+C does not terminate a process, and is not a key. It ends most waits (`Sleep()`, the network, `WaitForInput()`), and from then on
`KillCommand()` is `true`. An application looks at it in its loops and exits by itself:

```cpp
for(uint uBlock = 0; uBlock < uBlocks && !Keyboard::KillCommand(); uBlock++)
```

`KillCommand(false)` forgets it, to go on after asking the user something.

`SetBreakAsKey(true)` turns all of this off: Ctrl+C is then a `KEY_C` with `KEYMOD_CTRL`, and ends no wait. It is for an application that passes the keys on to another system, like
[`ssh`](../Guide/Applications.md#ssh). Such an application needs another way to stop it. The next process starts without it.
