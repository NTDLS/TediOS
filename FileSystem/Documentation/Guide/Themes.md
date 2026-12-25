# Themes

A theme is a file with the colors of all windows. TediOS comes with *Light* and *Dark*. Choose one in *Preferences...*, in the Task menu or with the right
button where the desktop is empty: every open window has it at once. The rest of that window is in [Desktop](Desktop.md#preferences).

## A theme of your own

The themes are the files of `AppData\Desktop\Themes`. Copy one of them under another name and change it, for example `Ocean.yaml`:

```yaml
name: Ocean
window: "#0E1C26"
text: "#D8E6EE"
face: "#152A38"
select: "#1F8FA8"
title: "#0C5A70"
```

`name` is what the list of the Preferences window displays. Without it, that is the name of the file. A color is red, green and blue, each from `00` to `FF`. It is in quotes, because `#`
starts a comment. A color that is not in the file, or that is not written like that, is the one of the light theme. So a dark theme needs nearly all of
them: start with a copy of `Dark.yaml`. While the theme is used, Desktop displays a change of the file within a second or two.

`System\Preferences.yaml` says which theme is used, by the name of its file:

```yaml
theme: Dark
accent: "#107C10"
```

`accent` is a color of the user for title bars and for what is selected. It replaces `select`, `selectText`, `selectDim`, `menuHot`, `buttonHot`,
`buttonPressed`, and the four of the active title bar, all made from this one color. Text on it is black or white, whichever can be read better. Without a value, the theme decides.

When there is no such theme, the windows are light. The color of the desktop does not belong to the theme, it is in `AppData\Desktop\Settings.yaml`.

`install` keeps the themes that are on the disk already. To get the ones of a newer TediOS, delete them before.

## The colors

| In the file | In the source | Light | Dark | For |
|---|---|---|---|---|
| `window` | `COLOR_WINDOW` | `FFFFFF` | `1E1E1E` | Behind lists, text boxes and menus |
| `text` | `COLOR_TEXT` | `000000` | `E0E0E0` | Text |
| `grayText` | `COLOR_GRAY_TEXT` | `808080` | `8C8C8C` | Disabled text, details |
| `face` | `COLOR_FACE` | `F0F0F0` | `2D2D30` | Behind the controls of a form |
| `header` | `COLOR_HEADER` | `E4E4E4` | `38383C` | The head of a list, and the lines of a grid |
| `border` | `COLOR_BORDER` | `A0A0A0` | `55555A` | Lines around controls |
| `line` | `COLOR_LINE` | `D2D4D8` | `3E3E42` | Thin lines, weaker than a border |
| `select` | `COLOR_SELECT` | `0078D7` | `0078D7` | What is selected, and the border of what has the focus |
| `selectText` | `COLOR_SELECT_TEXT` | `FFFFFF` | `FFFFFF` | The text on that |
| `selectDim` | `COLOR_SELECT_DIM` | `CCE4F7` | `264058` | Selected, but something else has the focus. `text` is on it |
| `error` | `COLOR_ERROR` | `C00000` | `FF6E64` | Text about an error |
| `link` | `COLOR_LINK` | `005CB8` | `5AAAFF` | A link in a text |
| `drop` | `COLOR_DROP` | `FFE28C` | `6E5A1E` | Something is dragged over it. `text` is on it |
| `glyph` | `COLOR_GLYPH` | `404040` | `BEBEBE` | The arrows of scroll bars and drop down lists, and the + and - of a tree |
| `scroll` | `COLOR_SCROLL` | `E8E8E8` | `28282A` | Behind a scroll bar and a progress bar |
| `thumb` | `COLOR_THUMB` | `B0B0B0` | `5C5C60` | The thumb of a scroll bar |
| `thumbPressed` | `COLOR_THUMB_PRESSED` | `828282` | `828286` | While it is dragged |
| `button` | `COLOR_BUTTON` | `E1E1E1` | `3E3E42` | A button |
| `buttonBorder` | `COLOR_BUTTON_BORDER` | `ADADAD` | `646469` | Its border |
| `buttonHot` | `COLOR_BUTTON_HOT` | `E5F1FB` | `374C62` | Under the mouse |
| `buttonPressed` | `COLOR_BUTTON_PRESSED` | `CCE4F7` | `1E486E` | Pressed |
| `checkBorder` | `COLOR_CHECK_BORDER` | `333333` | `AAAAAA` | The box of a check box |
| `menuHot` | `COLOR_MENU_HOT` | `91C9F7` | `305478` | The item of a menu under the mouse. `text` is on it |
| `progress` | `COLOR_PROGRESS` | `06B025` | `068C28` | The bar of a progress bar |
| `frame` | `COLOR_FRAME` | `646464` | `646468` | The line around a form |
| `title` | `COLOR_TITLE` | `005499` | `004E8C` | The title bar of the active form |
| `titleText` | `COLOR_TITLE_TEXT` | `FFFFFF` | `FFFFFF` | Its text |
| `titleInactive` | `COLOR_TITLE_INACTIVE` | `CCCCCC` | `3E3E42` | The title bar of the others |
| `titleInactiveText` | `COLOR_TITLE_INACTIVE_TEXT` | `505050` | `A5A5A5` | Its text |
| `titleHot` | `COLOR_TITLE_HOT` | `1E6EB4` | `1E6EB4` | A button of the title bar under the mouse |
| `titlePressed` | `COLOR_TITLE_PRESSED` | `003C6E` | `003C6E` | The same, pressed |
| `closeHot` | `COLOR_CLOSE_HOT` | `E81123` | `E81123` | The button to close under the mouse |
| `closePressed` | `COLOR_CLOSE_PRESSED` | `A00A14` | `A00A14` | The same, pressed |
| `taskbar` | `COLOR_TASKBAR` | `202834` | `18181C` | The taskbar |
| `taskbarLine` | `COLOR_TASKBAR_LINE` | `506078` | `3E3E46` | The line above it, and under the buttons of its windows |
| `taskbarHot` | `COLOR_TASKBAR_HOT` | `3A485C` | `37373E` | A button under the mouse, and the one of the active window |
| `taskbarPressed` | `COLOR_TASKBAR_PRESSED` | `546680` | `4E4E58` | A pressed button |
| `taskbarText` | `COLOR_TASKBAR_TEXT` | `E2E8F0` | `E2E8F0` | The titles and the clock |
| `taskbarDim` | `COLOR_TASKBAR_DIM` | `8E9AAC` | `8E9AAC` | The title of a minimized window |
| `currentLine` | `COLOR_CURRENT_LINE` | `F2F7FC` | `262A30` | The line with the cursor in an editor |
| `markError` | `COLOR_MARK_ERROR` | `D02020` | `F05050` | The mark of a line with an error |
| `markWarning` | `COLOR_MARK_WARNING` | `E8A800` | `F0BE3C` | With a warning |
| `markBookmark` | `COLOR_MARK_BOOKMARK` | `2060D0` | `5096FF` | A bookmark |
| `markBreakpoint` | `COLOR_MARK_BREAKPOINT` | `D02020` | `F05050` | A breakpoint |
| `markCurrent` | `COLOR_MARK_CURRENT` | `E8A800` | `F0BE3C` | The arrow at the line where a debugger has stopped |
| `markCaller` | `COLOR_MARK_CALLER` | `30A030` | `58C058` | The arrow at a line with a call that has not returned |
| `stoppedLine`, `callerLine` | `COLOR_STOPPED_LINE`, `COLOR_CALLER_LINE` | `FFF2A8`, `DDF3D8` | `4A4218`, `233D24` | Behind the text of those two lines |
| `syntaxKeyword` | `COLOR_SYNTAX_KEYWORD` | `0000D0` | `569CD6` | Source code: keywords |
| `syntaxString` | `COLOR_SYNTAX_STRING` | `A81818` | `CE9178` | Texts in quotes |
| `syntaxNumber` | `COLOR_SYNTAX_NUMBER` | `007080` | `82C8AA` | Numbers |
| `syntaxComment` | `COLOR_SYNTAX_COMMENT` | `007800` | `6A9955` | Comments |
| `syntaxName` | `COLOR_SYNTAX_NAME` | `800080` | `C586C0` | Names with a meaning, like types and functions |
| `codeBack` | `COLOR_CODE_BACK` | `F4F5F7` | `282A2E` | Behind a block of code in a formatted text |
| `codeWordBack` | `COLOR_CODE_WORD_BACK` | `EAEDF0` | `34373C` | Behind code in a line of text |
| `quote` | `COLOR_QUOTE` | `606060` | `AAAAAA` | A quoted text |

What is not in the list does not change with the theme: pictures and icons, the console, `edit` where the text is, the pages of the browser, which are black on
white unless they say something else, and the games.

## In an application

An application does nothing for a theme but use the names. `COLOR_WINDOW` is not a color, it says which color of the theme it is, and
[Painter](../Forms/Painter.md) and [Canvas](../Libraries/UI.md) look it up each time they draw. So a control that was given `COLOR_WINDOW` when it was made has the right one after a change
too. The Forms library reads the theme, and draws all windows again when the user chooses another one.

```cpp
#include "../../../Common/Forms/Forms.h"

class Note : public Control {
protected:
	virtual void OnPaint(Painter *pPainter)
	{
		pPainter->FillRect(0, 0, this->Width(), this->Height(), COLOR_WINDOW);
		pPainter->DrawText(8, 8, "It can be read in every theme", COLOR_TEXT);
		pPainter->FillRect(8, 40, 100, 20, RGB(255, 230, 110));
		pPainter->DrawText(12, 42, "And this too", RGB(0, 0, 0));
	}
};

extern "C" int ApplicationMain(void)
{
	Form Main;
	Main.SetText("Themes");
	Main.SetClientSize(260, 80);
	Note Paper;
	Paper.SetBounds(0, 0, 260, 80);
	Main.Add(&Paper);
	return Application::Run(&Main);
}
```

- **Do not mix them.** `COLOR_TEXT` on a color of your own is light on light in one of the themes. Use names for both the text and what is behind it, or `RGB()` for both.
- **To calculate with a color, get it first.** `Theme::Color(COLOR_WINDOW)` is `0x00RRGGBB`. The same goes for the pixels of an `Image` or a `Window`, which nobody looks up.
- Do not keep the result of `Theme::Color()`: it is another one after a change.

| Member of `Theme` | What it does |
|---|---|
| `Color(uColor)` | The color of a `COLOR_*`, any other color stays as it is |
| `Value(uIndex)` | The color of a `THEME_*`, the same list as an index |
| `Refresh(pPrefs, bAlways = false)` | Reads the theme if it is another one or its file has changed. `true` if a color changed. `Application` does it for forms, and `Canvas` when it is initialized |
| `List(pOut, uMaxCount)` | The themes that there are, as `THEMEINFO`: the name of the file, and the one that the user sees |

It is in `Common/Application/API/Theme.h`, and the `COLOR_*` are in `Common/UI/Theme.h`.

To add a color, add a line to `THEME_COLOR_LIST` in `Theme.h`, which makes the names of the source and of the files, and to `Light.yaml`, `Dark.yaml` and the table above.
Do that for something that several applications draw, or that has to be readable in both themes. Then build everything: the numbers of the colors after it change.
