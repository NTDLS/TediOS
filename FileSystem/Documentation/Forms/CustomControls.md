# Custom controls

A control of your own is a class that derives from `Control` and overrides `OnPaint()`. The other `On...()` functions are there for the
mouse, the keys and the focus. All of them are in [Control](../Controls/Control.md#for-a-control-of-your-own).

## Example: a rating with five stars

It draws itself, follows the mouse, takes the keys, and has an event:

```cpp
#include "../../../Common/Forms/Forms.h"
#include "../../../Common/sprintf.H"

#define STAR_COUNT	5
#define STAR_SIZE	24

class Rating : public Control {
public:
	Rating(void)
	{
		this->iValue = 0;
		this->iHot = -1;
		this->SetTabStop(true);						//It can have the focus.
		this->SetSize(STAR_COUNT * STAR_SIZE + 4, STAR_SIZE + 4);
	}

	int Value(void) { return this->iValue; }

	void SetValue(int iValue)
	{
		iValue = (iValue < 0) ? 0 : (iValue > STAR_COUNT) ? STAR_COUNT : iValue;
		if(iValue != this->iValue)
		{
			this->iValue = iValue;
			this->Invalidate();						//Drawn again before the next event.
			this->ValueChanged.Raise(this);
		}
	}

	EventHandler ValueChanged;

protected:
	virtual void OnPaint(Painter *pPainter)
	{
		Control::OnPaint(pPainter);					//The background.
		const int iShown = (this->iHot >= 0) ? this->iHot + 1 : this->iValue;
		for(int iStar = 0; iStar < STAR_COUNT; iStar++)
		{
			const uint uColor = !this->Enabled() ? COLOR_BORDER : (iStar < iShown) ? RGB(240, 170, 0) : COLOR_HEADER;
			pPainter->FillCircle(2 + iStar * STAR_SIZE + STAR_SIZE / 2, 2 + STAR_SIZE / 2, STAR_SIZE / 2 - 3, uColor);
		}
		if(this->ShowsFocus())
		{
			pPainter->DrawFocusRect(0, 0, this->iWidth, this->iHeight, COLOR_GRAY_TEXT);
		}
	}

	virtual void OnMouseMove(const MOUSEEVENT *pMouse)
	{
		const int iStar = (pMouse->iX - 2) / STAR_SIZE;
		this->SetHot((iStar >= 0 && iStar < STAR_COUNT) ? iStar : -1);
	}

	virtual void OnMouseLeave(void) { this->SetHot(-1); }

	virtual void OnMouseDown(const MOUSEEVENT *pMouse)
	{
		if(pMouse->uChanged & MOUSEBUTTON_LEFT)
		{
			this->SetValue((pMouse->iX - 2) / STAR_SIZE + 1);
		}
	}

	virtual bool OnKeyDown(const KEYPRESS *pKey)
	{
		switch(pKey->uKey)
		{
			case KEY_ARROWLEFT:
				this->SetValue(this->iValue - 1);
				return true;
			case KEY_ARROWRIGHT:
				this->SetValue(this->iValue + 1);
				return true;
		}
		return false;								//The form gets the other keys, like Tab and Enter.
	}

private:
	void SetHot(int iStar)
	{
		if(iStar != this->iHot)
		{
			this->iHot = iStar;
			this->Invalidate();
		}
	}

	int iValue;
	int iHot;										//The star under the mouse, -1 if none.
};

class RatingForm : public Form {
public:
	RatingForm(void)
	{
		this->SetText("Custom control");
		this->SetClientSize(240, 80);
		this->Stars.SetLocation(16, 12);
		this->Stars.ValueChanged.Add(this, &RatingForm::OnRating);
		this->Add(&this->Stars);
		this->Text.SetLocation(16, 52);
		this->Text.SetText("Click, or use the arrows");
		this->Add(&this->Text);
	}

private:
	void OnRating(Component *pSender)
	{
		char sText[32];
		snprintf(sText, sizeof(sText), "%d of %d", this->Stars.Value(), STAR_COUNT);
		this->Text.SetText(sText);
	}

	Rating Stars;
	Label Text;
};

extern "C" int ApplicationMain(void)
{
	RatingForm Main;
	return Application::Run(&Main);
}
```

## Rules

- **Draw only in `OnPaint()`.** Everywhere else, change the state and call `Invalidate()`. Many calls make one drawing.
- **`OnPaint()` draws everything**, from the same state, every time. It can be called at any moment, for a part of the control.
  `Painter::Clip()` says which part, when skipping the rest saves time.
- **Call the function of the base class** in an override, unless you mean to replace it. `Control::OnResize()`, for example, raises
  `Resize`.
- **Return `true` only for keys that you used.** The form needs Tab, Enter and Escape.
- **`OnMouseDown()` is called for every button.** `uChanged` says which one was pressed, and `uButtons` which ones are down.
- **Measure text** with `Painter::TextWidth()` and `Painter::LineHeight()`, because the user chooses the font. If you keep a size that depends on it,
  calculate it again in `OnFontChanged()`.
- **Set the size in the constructor**, so that the control works without `SetBounds()`.
- **Set every member in the constructor.** Memory from `new` is not cleared, and neither is the stack.
- A control can have children of its own. Add them in its constructor and place them in `OnResize()`, like `ListBox` does with its
  `ScrollBar`. See the example in [ScrollBar](../Controls/ScrollBar.md#example).

A control that more than one application can use belongs in `Source/Common/Forms`, with a line in `Forms.h`. Every `.cpp` file in that
directory is built by itself. A control of one application stays in the directory of that application, like the clock face of `Clock`.

`Source/Apps/Clock` is a small example, `ComboBox` demonstrates how a control opens a form of its own, and `TextEditor` is a large one.
