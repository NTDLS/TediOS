# Control

`Forms/Control.h`. The base class of everything on a form, and of [Form](../Forms/Form.md) itself. Every member on this page works on
every control in this directory.

A control is usually a member of the form class. The constructor of the form sets it up and adds it:

```cpp
MainForm::MainForm(void)
{
	this->SetText("Hello");
	this->OkButton.SetText("OK");
	this->OkButton.SetBounds(10, 10, 80, 26);
	this->OkButton.SetAnchor(ANCHOR_RIGHT | ANCHOR_BOTTOM);
	this->OkButton.Click.Add(this, &MainForm::OnOk);
	this->Add(&this->OkButton);
}
```

A parent does not own its children. A control that is a member is destroyed with the form. One made with `new` has to be deleted by
the application. A control leaves its parent when it is destroyed.

## Parent and children

| Member | What it does |
|---|---|
| `Add(pChild)` | Puts a control on this one. If it was on another one, it leaves that. Children are drawn in the order they were added: the last one is on top. A `Form` can not be added |
| `Remove(pChild)` | Takes it off again. It is not deleted |
| `Parent()` | The control that it is on, or `NULL` |
| `FindForm()` | The form that it is on, at any depth, or `NULL` |

## Position and size

All in pixels, relative to the client area of the parent. For a form they are on the desktop.

| Member | What it does |
|---|---|
| `SetBounds(iX, iY, iWidth, iHeight)` | Position and size |
| `SetLocation(iX, iY)`, `SetSize(iWidth, iHeight)` | Only one of them |
| `Bounds()` | All four as a [Rect](../Forms/Painter.md#rect) |
| `Left()`, `Top()`, `Width()`, `Height()` | One by one |
| `SetAnchor(uAnchor)`, `Anchor()` | The sides that keep their distance when the parent changes size. See [Layout](../Forms/Layout.md) |
| `ClientRect()` | Where its children are. All of the control, unless it has a border or a frame |
| `ClientWidth()`, `ClientHeight()` | The size of `ClientRect()` |
| `FormX()`, `FormY()` | Where it is in its form |

| Anchor | The side that it keeps its distance to |
|---|---|
| `ANCHOR_LEFT` (0x0001) | Left |
| `ANCHOR_TOP` (0x0002) | Top |
| `ANCHOR_RIGHT` (0x0004) | Right. Together with left: it gets wider with the parent |
| `ANCHOR_BOTTOM` (0x0008) | Bottom. Together with top: it gets higher with the parent |

## State

| Member | What it does |
|---|---|
| `SetText(sText)`, `Text()` | The text: the title of a form, the label of a button, what is in a text box. It is copied. `Text()` is never `NULL` |
| `SetVisible(bVisible)`, `Visible()` | Hides or displays it, with its children |
| `IsShown()` | It and all of its parents are visible |
| `SetEnabled(bEnabled)` | A disabled control gets no keys and no mouse, and is drawn gray. So are its children |
| `Enabled()` | It and all of its parents are enabled |
| `SetBackColor(uColor)`, `BackColor()` | `0x00RRGGBB`, like `RGB(255, 255, 255)` or a name of [Theme.h](../Forms/Painter.md#colors) |
| `SetForeColor(uColor)`, `ForeColor()` | The color of the text |
| `SetTag(pTag)`, `Tag()` | Any pointer, for the application |

`COLOR_PARENT` (0xFF000000) as a color means: the color of the parent. It is the default of most controls. Without a parent it is
`COLOR_FACE` behind and `COLOR_TEXT` in front.

## Focus and input

| Member | What it does |
|---|---|
| `SetTabStop(bTabStop)`, `TabStop()` | It can have the focus, and Tab stops at it |
| `CanFocus()` | It is a tab stop that is displayed and enabled |
| `Focus()` | Gives it the keys. `false` if it can not have them |
| `Focused()` | It has the focus of its form |
| `SetContextMenu(pMenu)`, `GetContextMenu()` | The [ContextMenu](Menu.md) for a right click |
| `PerformClick()` | Does what a click does. Nothing if it is disabled |
| `SetAllowDrop(bAllow)`, `AllowDrop()` | Things of the same form can be dropped on it. See [Drag and drop](../Forms/DragAndDrop.md) |
| `SetAllowDropFiles(bAllow)`, `AllowDropFiles()` | [Files](../Forms/DragAndDrop.md#files) can be dropped on it, from any form |

## Drawing

| Member | What it does |
|---|---|
| `Invalidate()` | It has to be drawn again. That happens once, before the next event is handled |
| `Invalidate(rArea)` | Only a part of it |

The controls of the library do this themselves when something changes. Call it after changing what your own `OnPaint()` displays, or the
pixels of an `Image`.

## Events

Every event is an [EventHandler](../Forms/Events.md). Handlers get the control as `pSender`.

| Event | When |
|---|---|
| `Click` | It was clicked with the left button, and the button was released over it. Also by the keyboard, where a control has a key for it |
| `DoubleClick` | Twice within [`doubleClickTime`](../API/Preferences.md), half a second by default, at the same place. After the `Click` of the second click |
| `TextChanged` | `Text()` changed, by the user or by the application |
| `Resize` | Its size changed |
| `GotFocus`, `LostFocus` | It got or lost the keys |
| `ItemDrag` | An item was pressed and moved: the time to call `Form::DoDragDrop()` or `DoDragFiles()` |
| `DragOver` | Something is dragged over it: say with `Form::SetDragEffect()` what a drop does |
| `DragLeave` | It is not over it any more, or it was dropped |
| `DragDrop` | It was dropped on it. `Form::DragEffect()` says what to do |

| Drag effect | What a drop does |
|---|---|
| `DRAG_NONE` (0) | Nothing |
| `DRAG_COPY` (1) | Copies |
| `DRAG_MOVE` (2) | Moves |

## Defaults

A plain `Control` is 100 x 24 pixels at 0, 0. It is visible and enabled, not a tab stop, anchored at `ANCHOR_LEFT | ANCHOR_TOP`, with
`COLOR_PARENT` for both colors, and does not allow a drop. The pages of the other controls say what is different.

## For a control of your own

These are `protected`. Override them in a class of your own, see [Custom controls](../Forms/CustomControls.md). Mouse positions are
relative to the control.

| Function | When, and what the one of `Control` does |
|---|---|
| `OnPaint(pPainter)` | Draw it. Fills it with `BackColor()` |
| `OnMouseDown(pMouse)`, `OnMouseUp(pMouse)`, `OnMouseMove(pMouse)` | The control that a button was pressed on gets everything until all buttons are up |
| `OnMouseWheel(pMouse)` | Return `false` to give it to the parent |
| `OnMouseEnter()`, `OnMouseLeave()` | The mouse came over it, or left |
| `TakesKey(pKey)` | Return `true` for keys that are its own, also when a menu item has them as its shortcut. `OnKeyDown()` gets those before the menu |
| `OnKeyDown(pKey)` | Only with the focus. Return `false` to give the key to the form |
| `OnMnemonic(cLetter)` | Alt with a letter was pressed. Return `true` if it was for this one |
| `OnClick()`, `OnDoubleClick()` | Raise `Click` and `DoubleClick` |
| `OnTextChanged()`, `OnResize()` | Raise `TextChanged` and `Resize` |
| `OnFontChanged()` | The user chose another font for all forms: measure the text again. Draws it again |
| `OnGotFocus()`, `OnLostFocus()` | Draw it again, and raise `GotFocus` and `LostFocus` |
| `OnDragOver(iX, iY)`, `OnDragLeave()` | Before `DragOver` and `DragLeave`: display where a drop would go, and stop displaying it |

An override usually calls the one of the base class as well: without it, the event is not raised.

| Helper | What it tells |
|---|---|
| `IsMouseOver()` | The mouse is over it |
| `IsPressed()` | The left button was pressed on it, is still down, and is over it |
| `ShowsFocus()` | It has the focus and its form is active: draw the caret or the focus border |
| `DropShown()` | Something is dragged over it, and a drop would do something |
| `bItemPressed` | Set it in `OnMouseDown()` when the press was on an item that can be dragged. Without it, `ItemDrag` is not raised |
| `MoveTo(...)` | Changes the bounds without drawing and without `OnResize()`. `Form` uses it |
| `iX`, `iY`, `iWidth`, `iHeight` | The bounds |
