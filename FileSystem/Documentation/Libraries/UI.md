# UI: the whole screen

`Source/Common/UI`. Drawing and dialogs for an application that has the whole screen to itself, like `edit`, `fileman` and `vidtest`. Such an application
runs from the shell, and not on the desktop. **For a new application, [Forms](../Forms/README.md) is nearly always better.**

Name `UI` in the `Build.bat`.

```cpp
#include "../../../Common/Application/API.h"
#include "../../../Common/UI/Canvas.h"
#include "../../../Common/UI/Dialogs.h"

extern "C" int ApplicationMain(void)
{
	int iWidth;
	int iHeight;
	Canvas Screen;
	if(!Canvas::PickMode(&iWidth, &iHeight) || !Screen.Initialize(iWidth, iHeight)
		|| !Graphics::Start(iWidth, iHeight))
	{
		return 1;
	}
	Mouse::ShowPointer();

	Screen.FillRect(0, 0, iWidth, iHeight, COLOR_FACE);
	Screen.DrawText(20, 20, "Hello", COLOR_TEXT, 3);
	Screen.DrawCircle(iWidth / 2, iHeight / 2, 80, COLOR_SELECT);
	Screen.Show();								//Nothing is visible before this.

	Dialogs Ask;
	Ask.Initialize(&Screen);
	char sName[40] = "";
	if(Ask.InputText("Name", "Your name:", sName, sizeof(sName)))
	{
		Ask.Message("Hello", sName);
	}
	Screen.Destroy();
	return 0;
}
```

## Canvas

An image of the whole screen in the memory of the process. Colors are `0x00RRGGBB`, or a `COLOR_*`. Everything outside of it is ignored.

| Member | What it does |
|---|---|
| `Canvas::PickMode(&iWidth, &iHeight)` | The largest of 1024 x 768, 800 x 600 and 640 x 480 that the screen has |
| `Initialize(iWidth, iHeight)`, `Destroy()` | Its memory, and the font |
| `Width()`, `Height()` | |
| `SetPixel(iX, iY, uColor)` | |
| `FillRect(...)`, `DrawRect(iX, iY, iWidth, iHeight, uColor)` | A filled rectangle, or only its line |
| `DrawLine(iX1, iY1, iX2, iY2, uColor)`, `DrawCircle(iX, iY, iRadius, uColor)` | |
| `DrawText(iX, iY, sText, uColor, iScale)`, `DrawChar(iX, iY, c, uColor, iScale)` | Text. Each pixel of the font becomes `iScale` pixels |
| `DrawTextFit(iX, iY, sText, uColor, iMaxWidth)` | Ends with `...` when it is too wide |
| `DrawCell(iX, iY, c, uColor, uBackground)` | A character with its background, the fast way to draw a grid of text |
| `SaveRect(iX, iY, iWidth, iHeight, pBuffer)`, `RestoreRect(...)` | Copies a part to memory, and back |
| `Show()`, `Show(iX, iY, iWidth, iHeight)` | Displays all of it, or a part |

## Dialogs

They are drawn over what is on the canvas and wait for an answer. The application draws everything again afterwards.

| Member | What it does |
|---|---|
| `Initialize(pCanvas)` | Where to draw |
| `Message(sTitle, sText)` | A text with OK |
| `Confirm(sTitle, sText)` | Yes or No |
| `Ask(sTitle, sText, sButtons, iCount)` | Buttons of your own. Returns the index, -1 for Esc. The first letter of a button also chooses it |
| `InputText(sTitle, sPrompt, sValue, iMaxSize, bExact = false)` | A line of text. `false` if it was cancelled or left empty. With `bExact`, spaces at the ends stay and it can be empty |
| `Menu(iX, iY, sItems, pEnabled, iCount)` | A menu. An item is `"Text"`, `"Text\tShortcut"` or `"-"`. Returns the index, or one of `MENU_*` |
| `MenuWidth(sItems, iCount)` | How wide that would be |
| `LastEvent` | The click outside of a menu that closed it |
| `ShowProgress(sTitle, sText, uDone, uTotal)` | Displays how far something is. Does not wait |
| `ResetCancel()`, `Cancelled()` | Esc or Ctrl+C was pressed since then |
| `DrawDialog(...)`, `DrawButton(...)` | Only the drawing, for a dialog of your own |

| Constant | Value | Meaning |
|---|---|---|
| `MENU_CANCEL` | -1 | Esc or Ctrl+C |
| `MENU_PREVIOUS` | -2 | The left arrow: the menu to the left in a menu bar |
| `MENU_NEXT` | -3 | The right arrow |
| `MENU_OUTSIDE` | -4 | A click outside of the menu |
| `UI_MAX_TEXT` | 512 | The longest text that `InputText()` takes, with the 0 |

Private, in `Dialogs.cpp`:

| Constant | Value | Meaning |
|---|---|---|
| `DIALOG_WIDTH` | 480 | The width of a dialog |
| `DIALOG_TITLE` | 22 | The height of its title |
| `DIALOG_MARGIN` | 12 | Pixels at the sides |
| `DIALOG_BUTTON_W`, `DIALOG_BUTTON_H` | 90, 24 | The size of a button |
| `MENU_ROW` | 20 | The height of an item of a menu |
| `MAX_TEXT_LINES` | 24 | The most lines of text |

## Theme.h

The names for the colors of all graphical applications, also those with forms. They are listed in [Themes](../Guide/Themes.md#the-colors). `Initialize()` of the canvas reads the theme.
