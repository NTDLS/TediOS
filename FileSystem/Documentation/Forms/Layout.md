# Layout

Positions and sizes are in pixels, relative to the client area of the parent: the inside of the frame for a form, the inside of the
border for a `Panel`. There is no scaling and one font, so a form looks the same on every screen.

## Anchors

`SetAnchor()` says which sides of the parent a control keeps its distance to when the parent changes size:

| Anchor | When the form gets larger |
|---|---|
| `ANCHOR_LEFT \| ANCHOR_TOP` (the default) | It stays where it is |
| `ANCHOR_RIGHT \| ANCHOR_TOP` | It moves along with the right side |
| `ANCHOR_LEFT \| ANCHOR_TOP \| ANCHOR_RIGHT` | It gets wider |
| All four | It gets wider and higher |
| `ANCHOR_RIGHT \| ANCHOR_BOTTOM` | It stays in the bottom right corner, like the buttons of a dialog |

The distance is the one at the moment that the parent changes size. So set the size of the form (or panel) first, place the controls
for that size, and set their anchors. A control that is placed for a size that the form does not have yet ends up in the wrong place.

```cpp
#include "../../../Common/Forms/Forms.h"

#define MARGIN	12

class LayoutForm : public Form {
public:
	LayoutForm(void)
	{
		this->SetText("Layout");
		this->SetClientSize(400, 260);				//First the size.
		this->SetMinimumSize(260, 180);
		const int iWidth = this->ClientWidth();
		const int iHeight = this->ClientHeight();

		this->FindLabel.SetText("Find:");
		this->FindLabel.SetLocation(MARGIN, MARGIN + 4);

		//Wider with the form.
		this->Find.SetBounds(60, MARGIN, iWidth - 60 - MARGIN, 24);
		this->Find.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT);

		//Takes all the room that is left.
		this->Results.SetBounds(MARGIN, 48, iWidth - 2 * MARGIN, iHeight - 48 - 26 - 2 * MARGIN);
		this->Results.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT | ANCHOR_BOTTOM);

		//Stays in the corner.
		this->Go.SetText("Find");
		this->Go.SetLocation(iWidth - MARGIN - this->Go.Width(), iHeight - MARGIN - this->Go.Height());
		this->Go.SetAnchor(ANCHOR_RIGHT | ANCHOR_BOTTOM);

		this->Add(&this->FindLabel);				//In the order of Tab.
		this->Add(&this->Find);
		this->Add(&this->Results);
		this->Add(&this->Go);
	}

private:
	Label FindLabel;
	TextBox Find;
	ListBox Results;
	Button Go;
};

extern "C" int ApplicationMain(void)
{
	LayoutForm Main;
	return Application::Run(&Main);
}
```

## With a menu bar and a status bar

Call `SetMainMenu()` and `SetStatusBar()` first. `ContentRect()` is the room between them:

```cpp
const Rect rContent = this->ContentRect();
this->Editor.SetBounds(rContent.iX, rContent.iY, rContent.iWidth, rContent.iHeight);
this->Editor.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT | ANCHOR_BOTTOM);
```

## When anchors are not enough

Two lists that share the width, for example. Place them in `OnResize()`, or in a handler of `Resize`:

```cpp
virtual void OnResize(void)
{
	const int iHalf = this->ClientWidth() / 2;
	this->Left.SetBounds(0, 0, iHalf, this->ClientHeight());
	this->Right.SetBounds(iHalf, 0, this->ClientWidth() - iHalf, this->ClientHeight());
	Form::OnResize();
}
```

`OnResize()` is also called by `SetClientSize()` in the constructor, once the members exist.

## Sizes that look right

What the applications of TediOS use:

| What | Size |
|---|---|
| A button | 88 x 26 |
| A text box or combo box | 24 high |
| A check box | 22 high |
| A line of text | `Painter::LineHeight()`: 17 with the font that TediOS comes with, and up to 24. Plan 10 pixels for a character |
| The distance to the sides of the form | 12 to 16 |
| Between two buttons | 8 |
| A label next to a text box | 4 lower than the box, so that the texts line up |

The smallest desktop can be 640 x 480, and the taskbar of Desktop takes 34 pixels of it. Keep fixed forms smaller than that.

## Order

Children are drawn in the order they were added: the last one is on top. Tab goes through them in the same order.
