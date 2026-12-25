# Console

`API/Console.h`. The text screen of the application. Every application has one, also when it runs in *Cmd* or in the background.

```cpp
#include "../../../Common/Application/API.h"
#include "../../../Common/sprintf.H"

extern "C" int ApplicationMain(void)
{
	VIDEOSNAPSHOT *pBefore = Console::TakeSnapshot();
	const ushort uLine = Console::Height() - 1;

	Console::SetColor(WHITE, BLUE);
	Console::Clear();
	printf(2, 1, "The screen has %u x %u characters.", Console::Width(), Console::Height());
	Console::FillLine(0, 2, 0xC4, Console::Width());		//A line, in code page 437.

	Console::SetColor(BLACK, LIGHTGRAY);
	Console::ClearLine(0, uLine, Console::Width());
	Console::GotoXY(1, uLine);
	Keyboard::Pause("Press a key");

	Console::RestoreAndDeleteSnapshot(pBefore);
	return 0;
}
```

| Member | What it does |
|---|---|
| `PutS(sText)` | Writes text. `\n` starts a new line |
| `PutCh(cCharacter, bScroll = true)` | Writes one character. With `false`, one in the last place of the screen does not scroll it |
| `Clear()` | Clears the screen in the current color, and goes to the top left |
| `SetColor(uForeColor, uBackColor)` | The color of what is written next |
| `GetAttributes()`, `SetAttributes(uAttributes)` | Both colors in one value: the background times 16, and the text. To change them and put them back |
| `GetXY(&uX, &uY)`, `GotoXY(uX, uY)` | Where the cursor is, from 0, 0 |
| `ShowCursor()`, `HideCursor()` | The blinking cursor |
| `Width()`, `Height()` | The size in characters, usually 80 x 25. Do not count on it |
| `FillLine(uX, uY, cChar, uLength)` | Writes a character a number of times |
| `ClearLine(uX, uY, uLength)` | The same with spaces |
| `TakeSnapshot()` | Keeps all that is on the screen, with the cursor and the color, as a `VIDEOSNAPSHOT` |
| `RestoreSnapshot(pSnapshot)`, `DeleteSnapshot(pSnapshot)`, `RestoreAndDeleteSnapshot(pSnapshot)` | Displays it again, and frees it |

## printf()

`Common/sprintf.H` has `printf(sFormat, ...)`. `Console.h` has one that starts at a place: `printf(uX, uY, sFormat, ...)`.
[What the formats can be](Text.md#printf-and-snprintf) is less than in other systems.

The numbers of the second one have to be `ushort` or a constant. The applications of TediOS start their text with `\n` and not end with it,
like `printf("\nDone.")`, since the prompt does the same.

## Colors

| Color | Value | Color | Value |
|---|---|---|---|
| `BLACK` | 0 | `DARKGRAY` | 8 |
| `BLUE` | 1 | `LIGHTBLUE` | 9 |
| `GREEN` | 2 | `LIGHTGREEN` | 10 |
| `CYAN` | 3 | `LIGHTCYAN` | 11 |
| `RED` | 4 | `PINK` | 12 |
| `MAGENTA` | 5 | `LIGHTMAGENTA` | 13 |
| `BROWN` | 6 | `YELLOW` | 14 |
| `LIGHTGRAY` | 7 | `WHITE` | 15 |

The shell uses `LIGHTGRAY` on `BLACK`. Put the color back before the process exits.

In graphics mode, text that is printed is there when the application goes back to text mode.

## Long texts

`Pager` prints text and stops after each screen, until a key is pressed. `more` and `git` use it.

```cpp
Pager Text;
while(!Text.Stopped() && NextLine(sLine))
{
	Text.Write(sLine);			//With its "\n".
}
```

Space is the next screen, Enter the next line, and Q or Ctrl+C stop. Do not use it when `IsOutputPiped()` is `true`.
