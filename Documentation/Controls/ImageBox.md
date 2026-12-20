# ImageBox

`Forms/ImageBox.h`. Displays an [Image](../Libraries/Imaging.md) that can be larger than the control, with zoom from 12% to 3200% and scroll
bars. ImageView and Paint use it. For a picture on a form, [Picture](Picture.md) is simpler. Everything of [Control](Control.md) works
on it.

## Example

```cpp
#include "../../../Common/Forms/Forms.h"
#include "../../../Common/sprintf.H"

class ViewForm : public Form {
public:
	ViewForm(void)
	{
		this->SetText("ImageBox");
		this->SetClientSize(400, 300);

		//A picture made here: a color for every pixel.
		this->Photo.Create(256, 256, ARGB(255, 0, 0, 0));
		for(int iY = 0; iY < 256; iY++)
		{
			for(int iX = 0; iX < 256; iX++)
			{
				this->Photo.SetPixel(iX, iY, ARGB(255, iX, iY, 128));
			}
		}

		this->Status.SetText("Ctrl and the wheel zoom");
		this->iZoomPanel = this->Status.AddPanel(60);
		this->SetStatusBar(&this->Status);

		const Rect rContent = this->ContentRect();
		this->Box.SetBounds(rContent.iX, rContent.iY, rContent.iWidth, rContent.iHeight);
		this->Box.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT | ANCHOR_BOTTOM);
		this->Box.SetPanning(true);
		this->Box.ZoomChanged.Add(this, &ViewForm::OnZoom);
		this->Box.SetImage(&this->Photo);
		this->Box.SetFit();
		this->Add(&this->Box);
		this->OnZoom(NULL);
	}

private:
	void OnZoom(Component *pSender)
	{
		char sText[16];
		snprintf(sText, sizeof(sText), "%d%%", this->Box.Percent());
		this->Status.SetPanelText(this->iZoomPanel, sText);
	}

	Image Photo;
	ImageBox Box;
	StatusBar Status;
	int iZoomPanel;
};

extern "C" int ApplicationMain(void)
{
	ViewForm Main;
	return Application::Run(&Main);
}
```

## Members

| Member | What it does |
|---|---|
| `SetImage(pImage)`, `GetImage()` | What it displays. The application owns it. `NULL` displays nothing |
| `ImageChanged()` | Call it when the image has another size, or was loaded again |
| `InvalidateImage(rPixels)` | Call it when only pixels changed: this part of the image, in pixels of the image, is drawn again |
| `SetFit()`, `IsFit()` | All of the image is seen, made smaller when it has to be. It stays that way when the control changes size, until the zoom is set |
| `SetZoom(iZoom)` | The zoom in eighths: 8 is 100%. The middle stays in the middle |
| `ZoomIn()`, `ZoomOut()` | Twice as large, or half |
| `Percent()` | The zoom as a percentage, also when it fits |
| `SetPanning(bPanning)` | The left button drags the picture around, and the wheel zooms without Ctrl. `false` by default |
| `ImageRect()` | Where the image is in the control, with the parts that can not be seen |
| `PixelAt(iX, iY, &iPixelX, &iPixelY)` | The pixel of the image at a place in the control. `false` if that is beside the image. The pixel is then outside of it, which is useful for a line that is drawn past the edge |
| `ZoomChanged` | Event: the zoom changed |

## Keys and mouse

| Input | What it does |
|---|---|
| The arrows | Scroll by `SCROLL_STEP` |
| Page Up, Page Down | Scroll by a page |
| `+` or `=`, `-` | Zoom in, zoom out |
| `1` | 100% |
| The wheel | Scrolls, with Shift to the side. With Ctrl, or with panning, it zooms at the mouse |
| Dragging | Moves the picture, with panning |

## Defaults

A tab stop, 100%, no panning. Beside the image it is `COLOR_THUMB`. Transparent parts of the image display gray squares.

## Constants

| Constant | Where | Value | Meaning |
|---|---|---|---|
| `IMAGEBOX_MIN_ZOOM` | `ImageBox.h` | 1 | 12%: one pixel on the screen for eight of the image |
| `IMAGEBOX_ACTUAL` | `ImageBox.h` | 8 | 100% |
| `IMAGEBOX_MAX_ZOOM` | `ImageBox.h` | 256 | 3200% |
| `SQUARE_SIZE` | `ImageBox.cpp` | 8 | The size of the squares behind transparent parts |
| `SCROLL_STEP` | `ImageBox.cpp` | 16 | Pixels that an arrow scrolls. The wheel scrolls this for each of the [`wheelLines`](../API/Preferences.md) |
| `COLOR_SQUARE`, `COLOR_SQUARE_2` | `ImageBox.cpp` | | The two grays of the squares |

The zoom doubles with each step, so that every pixel of the image has the same size on the screen.
