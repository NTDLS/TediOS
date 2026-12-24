# Painter, Rect, icons and colors

`Forms/Painter.h`. A `Painter` is what `OnPaint()` of a control draws with. Positions are relative to the control, and nothing outside of
the part that is being drawn again changes. Colors are `0x00RRGGBB`: `RGB(255, 128, 0)` makes one.

## Example

```cpp
#include "../../../Common/Forms/Forms.h"
#include "../../../Common/Imaging/Icons.h"

class Drawing : public Control {
protected:
	virtual void OnPaint(Painter *pPainter)
	{
		pPainter->FillRect(0, 0, this->Width(), this->Height(), COLOR_WINDOW);
		pPainter->DrawRect(0, 0, this->Width(), this->Height(), COLOR_BORDER);
		pPainter->FillCircle(50, 50, 30, RGB(255, 180, 60));
		pPainter->DrawLine(10, 100, 190, 110, RGB(0, 90, 200));
		pPainter->DrawText(100, 30, "Some text", COLOR_TEXT);
		pPainter->DrawTextFit(100, 50, "Some text that does not fit", COLOR_GRAY_TEXT, 90);
		pPainter->DrawTextAligned(Rect(0, 120, this->Width(), Painter::LineHeight()), "In the middle", COLOR_TEXT, TEXTALIGN_CENTER);
		pPainter->DrawIcon(10, 10, ICON_DIRECTORY);
		const Image *pIcon = Icons::Get("Computer", ICONS_LARGE);
		if(pIcon)
		{
			pPainter->DrawImage(150, 70, pIcon, 128);		//Half transparent.
		}
	}
};

class DrawForm : public Form {
public:
	DrawForm(void)
	{
		this->SetText("Painter");
		this->SetClientSize(224, 174);
		this->Picture.SetBounds(12, 12, 200, 150);
		this->Add(&this->Picture);
	}

private:
	Drawing Picture;
};

extern "C" int ApplicationMain(void)
{
	DrawForm Main;
	return Application::Run(&Main);
}
```

## Shapes

| Member | What it draws |
|---|---|
| `SetPixel(iX, iY, uColor)` | One pixel |
| `FillRect(iX, iY, iWidth, iHeight, uColor)`, `FillRect(rArea, uColor)` | A filled rectangle |
| `DrawRect(iX, iY, iWidth, iHeight, uColor)`, `DrawRect(rArea, uColor)` | A line of one pixel, just inside of the rectangle |
| `DrawFocusRect(iX, iY, iWidth, iHeight, uColor)` | The same with dots, for the control with the focus |
| `DrawLine(iX1, iY1, iX2, iY2, uColor)` | A line of one pixel |
| `FillCircle(iCenterX, iCenterY, iRadius, uColor)` | A filled circle |
| `FillTriangle(iX1, iY1, iX2, iY2, iX3, iY3, uColor)` | A filled triangle |
| `FillRoundRect(rArea, iRadius, uColor)`, `DrawRoundRect(rArea, iRadius, uColor)` | A rectangle with round corners, filled or as a line |
| `BlendPixel(iX, iY, uColor, uAlpha)`, `BlendRect(rArea, uColor, uAlpha)` | Mixed with what is there. 255 is all `uColor` |

## Text

Text has the font that the user chose in [Preferences](../API/Preferences.md). Its characters can all have another width, so measure text with
`TextWidth()` and `LineHeight()`, and do not count characters. The font of the BIOS has 256 characters of `CHAR_WIDTH` (8) x `LINE_HEIGHT` (16)
pixels. The text is in code page 437, not in UTF-8.

| Member | What it draws |
|---|---|
| `DrawText(iX, iY, sText, uColor, iLength = -1)` | Text until the end of the line, or `iLength` characters. Returns the width |
| `DrawText(pFont, iX, iY, sText, uColor, iLength = -1)` | The same with another [font](../Libraries/Fonts.md). `NULL` is the one of the BIOS |
| `DrawTextFit(iX, iY, sText, uColor, iMaxWidth)` | Ends with `...` when it is wider than `iMaxWidth` |
| `DrawTextAligned(rArea, sText, uColor, uAlign)` | In a rectangle: `TEXTALIGN_LEFT` (0), `TEXTALIGN_CENTER` (1) or `TEXTALIGN_RIGHT` (2). Always in the middle from top to bottom |
| `DrawMnemonic(iX, iY, sText, uColor)` | Text with a `&`, like `"&File"`: the letter after it is underlined |
| `DrawTextScaled(iX, iY, sText, uColor, iScale)` | Larger: `iScale` times the size, but at most 72 points. Returns the width |
| `DrawBiosTextScaled(iX, iY, sText, uColor, iScale)` | The same with the font of the BIOS: every pixel of it becomes `iScale` x `iScale` pixels |
| `TextWidth(sText, iScale = 1)` | Static: the width of the first line. `iScale` is the one of `DrawTextScaled()` |
| `CharWidth(cChar)`, `LineHeight(iScale = 1)` | Static: the width of a character, and the height of a line |
| `RowHeight()` | Static: the height of a line in a list, 18 or more |
| `TextFont()` | Static: the font of the user, `NULL` for the one of the BIOS |
| `FixedFont()` | Static: the same for text in columns. Also `NULL` if the font has no fixed width |
| `MnemonicWidth(sText)`, `MnemonicOf(sText)` | Static: the width without the `&`, and the letter after it as a capital (0 if there is none) |

Only the text is drawn. Fill the background first.

## Pictures

Pixels of an [Image](../Libraries/Imaging.md) that are not opaque are blended with what is there.

| Member | What it draws |
|---|---|
| `DrawImage(iX, iY, pImage, uOpacity = 255)` | At its size |
| `DrawImage(rTarget, pImage, uOpacity = 255)` | Stretched to a rectangle |
| `DrawImage(rTarget, pImage, rSource, uOpacity = 255)` | A part of it, like one icon of many in a row, stretched to a rectangle |
| `DrawPixels(rTarget, pPixels, iWidth, iHeight)` | Pixels of your own, 0x00RRGGBB without alpha, stretched to a rectangle. Much faster than a picture |
| `DrawIcon(iX, iY, uIcon)` | One of the icons below |

`uOpacity` 255 draws it as it is. Less makes all of it more transparent: 128 is how disabled things look.

## Icons

| Icon | Value | Size | The file in `System\Icons` |
|---|---|---|---|
| `ICON_NONE` | 0 | | Nothing |
| `ICON_DIRECTORY` | 1 | 16 | Directory |
| `ICON_FILE` | 2 | 16 | Document |
| `ICON_APPLICATION` | 3 | 16 | Window |
| `ICON_DISK` | 4 | 16 | HardDisk |
| `ICON_CD` | 5 | 16 | CDROM |
| `ICON_INFORMATION` | 16 | 32 | Information |
| `ICON_WARNING` | 17 | 32 | Warning |
| `ICON_ERROR` | 18 | 32 | Abort |
| `ICON_QUESTION` | 19 | 32 | QuestionMark |

The small ones are `ICON_SIZE` (16) pixels, for lists and trees. The large ones are `ICON_LARGE_SIZE` (32), for message boxes. Without
the directory `System\Icons`, simple ones are drawn instead. `Icons::Get()` has all the other icons, see
[Imaging](../Libraries/Imaging.md#icons).

## For the library

| Member | What it does |
|---|---|
| `Painter(pPixels, iWidth, iHeight)` | Draws in these pixels. `Form` makes one, with the pixels of its window |
| `LoadFont()` | Static: gets the font of the BIOS from the kernel. `Application::Initialize()` does it |
| `UpdateTextFont()` | Static: reads which font the user chose. `true` if it is another one. `Application::RefreshPrefs()` does it |
| `SetOrigin(iX, iY)`, `SetClip(rClip)` | Where the control is, and what may change, both in the window |
| `Clip()` | What may change, relative to the control. A control with a lot to draw can skip what is outside of it |

## Rect

| Member | Meaning |
|---|---|
| `Rect()`, `Rect(iX, iY, iWidth, iHeight)` | An empty one, or this one |
| `iX`, `iY`, `iWidth`, `iHeight` | Its members, all public |
| `Right()`, `Bottom()` | The first pixel after it |
| `IsEmpty()` | The width or height is 0 or less |
| `Contains(iX, iY)` | The pixel is in it |
| `Intersect(rOther)` | What is in both |
| `Union(rOther)` | The smallest one that holds both. An empty one does not count |
| `Offset(iX, iY)` | The same one, moved |

## Colors

The colors that all graphical applications share, in `Source/Common/UI/Theme.h`. Changing one there changes every application.

| Name | RGB | For |
|---|---|---|
| `COLOR_WINDOW` | 255, 255, 255 | Behind lists and text boxes |
| `COLOR_TEXT` | 0, 0, 0 | Text |
| `COLOR_GRAY_TEXT` | 128, 128, 128 | Disabled text, details |
| `COLOR_FACE` | 240, 240, 240 | Behind the controls of a form |
| `COLOR_HEADER` | 228, 228, 228 | The header of a list |
| `COLOR_BORDER` | 160, 160, 160 | Lines around controls |
| `COLOR_SELECT`, `COLOR_SELECT_TEXT` | 0, 120, 215 and 255, 255, 255 | What is selected |
| `COLOR_SELECT_DIM` | 204, 228, 247 | Selected, but something else has the focus |
| `COLOR_SCROLL`, `COLOR_THUMB` | 232, 232, 232 and 176, 176, 176 | A scroll bar and its thumb |
| `COLOR_ERROR` | 192, 0, 0 | Text about an error |
| `COLOR_TITLE`, `COLOR_TITLE_TEXT` | 0, 84, 153 and 255, 255, 255 | The title bar of the active form |
| `COLOR_TITLE_INACTIVE`, `COLOR_TITLE_INACTIVE_TEXT` | 204, 204, 204 and 80, 80, 80 | The title bar of the others |
| `COLOR_TITLE_HOT`, `COLOR_TITLE_PRESSED` | 30, 110, 180 and 0, 60, 110 | A button in the title bar, under the mouse and pressed |
| `COLOR_CLOSE_HOT`, `COLOR_CLOSE_PRESSED` | 232, 17, 35 and 160, 10, 20 | The same for the button to close |
| `COLOR_FRAME` | 100, 100, 100 | The line around a form |
| `COLOR_BUTTON`, `COLOR_BUTTON_BORDER` | 225, 225, 225 and 173, 173, 173 | A button |
| `COLOR_BUTTON_HOT`, `COLOR_BUTTON_PRESSED` | 229, 241, 251 and 204, 228, 247 | A button under the mouse, and pressed |
| `COLOR_MENU_HOT` | 145, 201, 247 | The item of a menu under the mouse |
| `COLOR_DESKTOP` | 48, 96, 128 | Behind the windows |
| `COLOR_PARENT` | 0xFF000000, not a color | In `Control.h`: the color of the parent |

`UI_ROW_HEIGHT` (18), also in `Theme.h`, is the height of a line in lists.

The window keeps 24 bits for each color, and the kernel converts them to the screen. On a screen of 15 or 16 bits the lowest bits are
dropped.
