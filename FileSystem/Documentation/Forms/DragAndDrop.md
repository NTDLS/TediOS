# Drag and drop

Things can be dragged from one control to another inside a form, and [files](#files) to every form, also of other applications.

## Example: from one list to another

```cpp
#include "../../../Common/Forms/Forms.h"

class DragForm : public Form {
public:
	DragForm(void)
	{
		this->SetText("Drag and drop");
		this->SetClientSize(340, 200);

		this->From.SetBounds(12, 12, 150, 150);
		this->From.Add("One");
		this->From.Add("Two");
		this->From.Add("Three");
		this->From.ItemDrag.Add(this, &DragForm::OnItemDrag);		//1. An item is dragged.
		this->Add(&this->From);

		this->To.SetBounds(178, 12, 150, 150);
		this->To.SetAllowDrop(true);								//2. This one takes a drop.
		this->To.DragOver.Add(this, &DragForm::OnDragOver);
		this->To.DragLeave.Add(this, &DragForm::OnDragLeave);
		this->To.DragDrop.Add(this, &DragForm::OnDragDrop);
		this->Add(&this->To);

		this->Hint.SetText("Drag an item. Ctrl copies.");
		this->Hint.SetLocation(12, 174);
		this->Add(&this->Hint);
	}

private:
	void OnItemDrag(Component *pSender) { this->DoDragDrop((Control *)pSender); }

	//3. The mouse is over it: what would a drop do?
	void OnDragOver(Component *pSender)
	{
		const bool bCopy = (this->DragModifiers() & KEYMOD_CTRL) != 0;
		this->SetDragEffect(bCopy ? DRAG_COPY : DRAG_MOVE);
		this->Hint.SetText(bCopy ? "Copy it here" : "Move it here");
	}

	void OnDragLeave(Component *pSender) { this->Hint.SetText("Drag an item. Ctrl copies."); }

	//4. The button was released.
	void OnDragDrop(Component *pSender)
	{
		const int iItem = this->From.SelectedIndex();
		const int iPlace = this->To.DropIndex();				//The item under the mouse, or -1.
		this->To.Insert((iPlace >= 0) ? iPlace : this->To.Count(), this->From.ItemText(iItem));
		if(this->DragEffect() == DRAG_MOVE)
		{
			this->From.Remove(iItem);
		}
	}

	ListBox From;
	ListBox To;
	Label Hint;
};

extern "C" int ApplicationMain(void)
{
	DragForm Main;
	return Application::Run(&Main);
}
```

## What happens

1. The user presses a button on an item of a `ListBox` or `TreeView`, and moves the mouse 5 pixels. The control raises `ItemDrag`. The
   handler calls `DoDragDrop()` of the form, or does nothing.
2. While the button is down, the form looks for the control under the mouse with `SetAllowDrop(true)`, or the nearest parent that has it.
3. That control gets `DragOver`, each time the mouse moves. The effect is `DRAG_NONE` before each one: the handler says with
   `SetDragEffect()` what a drop would do. A `ListBox` or `TreeView` then marks the item under the mouse, and scrolls near its edges.
4. When the mouse leaves, it gets `DragLeave`.
5. When the button is released and there is an effect, it gets `DragDrop`, and then `DragLeave`. Without an effect nothing is dropped.
   Escape stops the drag.

Releasing the button after a drag is not a `Click`.

## Files

`DoDragFiles()` drags files and directories to any form on the desktop, like from Explore to the desktop or the other way:

```cpp
void OnItemDrag(Component *pSender)
{
	const char *sPaths[1] = { "C:\\Files\\Notes.txt" };
	this->DoDragFiles((Control *)pSender, sPaths, 1);
}
```

The control under the mouse gets the same events, in whichever form it is, when it has `SetAllowDropFiles(true)`. There, `DragFileCount()` is not 0:

```cpp
void OnDragOver(Component *pSender)
{
	this->SetDragEffect(DRAG_COPY);
	this->SetDragText("Open it here");			//At the pointer.
}

void OnDragDrop(Component *pSender)
{
	for(uint uFile = 0; uFile < this->DragFileCount(); uFile++)
	{
		this->Open(this->DragFiles()[uFile]);
	}
}
```

Nothing happens to the files by themselves: the one that gets them copies or moves them. [FileTools](../Libraries/FileTools.md) does that with the questions and the
menu of Explore. The one that they come from is not told what was done, so it has to look at its directory again. While a dialog of a form is open, nothing can be
dropped on that form.

The kernel sends the mouse to the form under the pointer meanwhile, see [`Desktop::StartDrag()`](../API/Desktop.md).

## Members of Form

| Member | What it does |
|---|---|
| `DoDragDrop(pSource)` | Starts dragging. Only from a handler of `ItemDrag`, while a button is down. It returns at once, the events come later |
| `DoDragFiles(pSource, sPaths, uCount)` | The same for files, with complete paths. It copies them |
| `DragFileCount()`, `DragFiles()` | The files, for the form that they are over. 0 after `DoDragDrop()`. The paths stay until the next drag |
| `SetDragText(sText)` | In `DragOver`: a text at the pointer, displayed while there is an effect |
| `DragSource()` | The control that the drag started from. `NULL` when it is in another form |
| `DragButton()` | `MOUSEBUTTON_LEFT` or `MOUSEBUTTON_RIGHT` |
| `DragX()`, `DragY()` | The mouse, in the control under it |
| `DragModifiers()` | The `KEYMOD_*` that are down: `KEYMOD_CTRL` and `KEYMOD_SHIFT` |
| `SetDragEffect(uEffect)`, `DragEffect()` | `DRAG_NONE`, `DRAG_COPY` or `DRAG_MOVE` |

## Members of the controls

| Member | What it does |
|---|---|
| `Control::SetAllowDrop(bAllow)`, `AllowDrop()` | It takes drops of `DoDragDrop()` |
| `Control::SetAllowDropFiles(bAllow)`, `AllowDropFiles()` | It takes files |
| `ListBox::DropIndex()` | The item under the mouse, or -1 |
| `ListView::DropRow()` | The row under the mouse, or -1 |
| `TreeView::DropNode()` | The node under the mouse, or `NULL` |

## With the right button

The right button drags too. `DragDrop` then usually asks what to do:

```cpp
void OnDragDrop(Component *pSender)
{
	if(this->DragButton() == MOUSEBUTTON_RIGHT)
	{
		this->DropMenu.Show((Control *)pSender, this->DragX(), this->DragY());	//Copy here, Move here.
		return;
	}
	this->DropIt(this->DragEffect());
}
```

The menu is still open when the handler returns, so remember what was dropped, and where.

## Good to know

- There is no special mouse pointer while dragging. `SetDragText()` says what a drop would do.
- With several items selected, pressing one of them keeps the selection, so that all can be dragged.
- A control of your own raises `ItemDrag` when its `OnMouseDown()` sets `bItemPressed`. Override `OnDragOver()` and `OnDragLeave()`, and
  use `DropShown()` in `OnPaint()`, to display where a drop goes.
- Explore (`Source/Apps/Explore`) is the complete example, with files.
