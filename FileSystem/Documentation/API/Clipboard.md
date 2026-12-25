# Clipboard

`API/Clipboard.h`. One text that all applications share. The kernel keeps it, so it stays when the application that copied it has exited, and it is the
same on the desktop and in the shell.

```cpp
#include "../../../Common/Application/API.h"
#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"

extern "C" int ApplicationMain(void)
{
	uint uLength;
	char *pText = Clipboard::GetText(&uLength);
	if(pText)
	{
		printf("\n%u characters are replaced.", uLength);
		free(pText);
	}
	return Clipboard::SetText("Hello", 5) ? 0 : 1;
}
```

| Function | What it does |
|---|---|
| `SetText(pText, uLength)` | Replaces what is in it. `false` if it is longer than `CLIPBOARD_MAX_SIZE` (16 MB), or without memory. A length of 0 makes it empty |
| `GetText(&uLength)` | A copy, with a null at the end. Release it with `free()`. `NULL` if it is empty, or without memory |
| `HasText()` | There is something to paste |
| `Changes()` | A number that is another one after each `SetText()` of any application. With that you notice a copy, without comparing the text. `SetText(pText, uLength, &uChange)` gives the one of your own |

Lines end with `\n`. Only text can be copied. Files that Explore copies are its own list, and do not go here.

## Who uses it

- [TextBox](../Controls/TextBox.md), [TextEditor](../Controls/TextEditor.md), [DataGrid](../Controls/DataGrid.md) and [ConsoleView](../Controls/ConsoleView.md),
  so nearly every application with forms, without doing anything for it.
- [`Keyboard::GetText()`](Keyboard.md): Ctrl+V and Shift+Insert paste. The end of a line in the clipboard is Enter, and what comes after it is typed when
  the application asks for its next line. So several commands can be pasted into the shell. Ctrl+C throws away the rest.
- [`rdpserv`](../Guide/Applications.md#rdpserv): text that is copied in TediOS can be pasted on the PC that is connected, and the other way around.
- The application `edit`, and the application `clip`: `dir | clip` copies, `clip` displays it.

For a control of your own, `EditMenu` in `Forms/EditMenu.h` is the menu with *Cut*, *Copy*, *Paste* and *Select all*. The control is an `EditTarget`, and
returns the menu from `ClickMenu()`: see `TextBox.cpp`.
