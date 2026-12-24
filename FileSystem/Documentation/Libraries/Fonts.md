# Fonts

`Fonts/Font.h`, with `Fonts` in the `Build.bat`. A `Font` is a TrueType font of `System\Fonts` at one size, which a [Painter](../Forms/Painter.md) can
draw with. Without one, text has the font of all windows, which the user chooses in
[Preferences](../API/Preferences.md).

```cpp
#include "../../../Common/Forms/Forms.h"

class HelloView : public Control {
protected:
	virtual void OnPaint(Painter *pPainter)
	{
		const Font *pTitle = Font::Get("Roboto", 24);
		pPainter->FillRect(0, 0, this->Width(), this->Height(), COLOR_WINDOW);
		pPainter->DrawText(pTitle, 16, 16, "Hello", COLOR_TEXT);
		pPainter->DrawText(16, 16 + (pTitle ? pTitle->Height() : LINE_HEIGHT), "This is the font of all windows", COLOR_TEXT);
	}
};

class HelloForm : public Form {
public:
	HelloForm(void)
	{
		this->SetText("Fonts");
		this->SetClientSize(320, 120);
		this->View.SetBounds(0, 0, 320, 120);
		this->Add(&this->View);
	}

private:
	HelloView View;
};

extern "C" int ApplicationMain(void)
{
	HelloForm Main;
	return Application::Run(&Main);
}
```

| Member | What it does |
|---|---|
| `Font::Get(sName, iSize, bBold = false)` | The font, with a size in points from 6 to 72 (`FONT_MIN_SIZE`, `FONT_MAX_SIZE`): 12 points are 16 pixels. `NULL` if it is not there, or the file is damaged. The normal one if there is no bold one |
| `Font::List(pOut, uMaxCount)` | Fills in a `FONTINFO` for each font: `sName`, `bFixedWidth` and `bHasBold`. Returns how many |
| `Name()`, `Size()`, `IsBold()` | What it is |
| `IsFixedWidth()` | Every character is as wide as the others. [TextEditor](../Controls/TextEditor.md) needs that |
| `Height()` | Of a line, in pixels |
| `CharWidth(cChar)`, `TextWidth(sText, iLength = -1)` | In pixels |
| `Glyph(cChar)` | The picture of a character, to draw it in another way |

- `NULL` as the font draws with the one of the BIOS, so the result of `Get()` can be used as it is.
- Get a font as often as you like, also in `OnPaint()`: the same one is made only once in each process. It is never deleted, and any thread can use it.
- Text is in code page 437, like everywhere in TediOS. Characters that a font does not have, like the ones for drawing lines, come from DejaVu Sans Mono.

[FontDialog](../Forms/Dialogs.md#fontdialog) lets the user choose one.

## The fonts

| Font | Fixed width | Bold | License |
|---|---|---|---|
| Cascadia Mono | Yes | No | SIL Open Font License |
| DejaVu Sans Mono | Yes | Yes | Its own, a free one |
| JetBrains Mono | Yes | Yes | SIL Open Font License |
| Michroma | No | No | SIL Open Font License |
| Orbitron | No | Yes | SIL Open Font License |
| Roboto | No | No | Apache License 2.0 |

`System\Fonts\Licenses.txt` says where each came from, and the texts of the licenses are next to it.

To add one, put its `.ttf` file in `FileSystem\System\Fonts`. The name of the file is the name of the font without spaces, and a bold one ends in
`_Bold`: `JetBrainsMono.ttf` and `JetBrainsMono_Bold.ttf`. Only use letters, digits and `_`. A file can be 16 MB at most. A damaged file is
refused: the checksums in it have to be right. That does not find a file that was made to do harm: only use fonts from a place that you trust.

## The code

[stb_truetype](https://github.com/nothings/stb) reads the files and makes the pictures. It is one file in `Source/Common/Fonts`, unchanged, see
`README.txt` there.
