# Menus: MenuItem, ContextMenu and MainMenu

| Class | Header | What it is |
|---|---|---|
| `MenuItem` | `Forms/Menu.h` | One line of a menu, with its own `Click` event |
| `ContextMenu` | `Forms/Menu.h` | A menu that pops up: on a right click, below a menu bar, or wherever the application displays it |
| `MainMenu` | `Forms/MainMenu.h` | The menu bar at the top of a form. Each of its menus is a `ContextMenu` |

`MenuItem` and `ContextMenu` are [components](../Forms/Events.md), not controls: they have no bounds, and are not added to a form.
`MainMenu` is a [control](Control.md), which `Form::SetMainMenu()` adds and places.

## Example

```cpp
#include "../../../Common/Forms/Forms.h"
#include "../../../Common/Imaging/Icons.h"

class MenuForm : public Form {
public:
	MenuForm(void)
	{
		this->SetText("Menus");
		this->SetClientSize(360, 200);

		//The menu bar.
		ContextMenu *pFile = this->Bar.Add("&File");
		MenuItem *pOpen = pFile->Add("&Open...", this, &MenuForm::OnOpen);
		pOpen->SetShortcut(KEY_O, KEYMOD_CTRL);
		pOpen->SetImage(Icons::Get("Folder"));
		ContextMenu *pRecent = pFile->AddSubMenu("&Recent");
		pRecent->Add("Notes.txt", this, &MenuForm::OnRecent);
		pRecent->Add("Todo.txt", this, &MenuForm::OnRecent);
		pFile->AddSeparator();
		pFile->Add("E&xit", this, &MenuForm::OnExit);

		ContextMenu *pView = this->Bar.Add("&View");
		this->pStatusItem = pView->Add("&Status bar", this, &MenuForm::OnStatus);
		pView->Opening.Add(this, &MenuForm::OnViewOpening);

		this->SetMainMenu(&this->Bar);
		this->SetStatusBar(&this->Status);
		this->Status.SetText("Right click for a context menu.");

		//A context menu for the whole form.
		this->Popup.Add("Open...", this, &MenuForm::OnOpen);
		this->Popup.Add("Exit", this, &MenuForm::OnExit);
		this->SetContextMenu(&this->Popup);
	}

private:
	void OnOpen(Component *pSender) { this->Status.SetText("Open was chosen."); }
	void OnRecent(Component *pSender) { this->Status.SetText(((MenuItem *)pSender)->Text()); }
	void OnExit(Component *pSender) { this->Close(); }
	void OnStatus(Component *pSender) { this->Status.SetVisible(!this->Status.Visible()); }

	//The menu is about to be displayed: the time to check, enable or disable its items.
	void OnViewOpening(Component *pSender) { this->pStatusItem->SetChecked(this->Status.Visible()); }

	MainMenu Bar;
	StatusBar Status;
	ContextMenu Popup;
	MenuItem *pStatusItem;
};

extern "C" int ApplicationMain(void)
{
	MenuForm Main;
	return Application::Run(&Main);
}
```

## Text of an item

- A `&` underlines the letter after it: `"E&xit"`. That letter chooses the item while the menu is open. `&&` draws one `&`.
- The shortcut is not part of the text. `SetShortcut()` adds it at the right.
- `"Open..."` with three dots is the convention for an item that asks for more before it does something.

## MenuItem

| Member | What it does |
|---|---|
| `MenuItem(const char *sText)` | Usually not called: `ContextMenu::Add()` makes items. `NULL` makes a separator |
| `SetText(sText)`, `Text()` | The text, with the `&` |
| `SetEnabled(bEnabled)`, `Enabled()` | A disabled item is gray and can not be chosen. `true` by default |
| `SetChecked(bChecked)`, `Checked()` | Displays a check mark (`CHECK_MARK`) at the left. The application changes it, a click does not |
| `IsSeparator()` | `true` for a line made by `AddSeparator()` |
| `SetShortcut(uKey, uModifiers)` | A key that chooses the item while the menu is closed: `SetShortcut(KEY_S, KEYMOD_CTRL)`. `0, 0` for none. The keys are in [Keyboard](../API/Keyboard.md) |
| `IsShortcut(pKey)` | `true` if this `KEYPRESS` is its shortcut |
| `ShortcutText(sOut)` | Writes it like `Ctrl+S`, `""` if there is none. `sOut` needs room for 24 characters |
| `SetTag(pTag)`, `Tag()` | Anything, for the application |
| `SetImage(pImage)`, `GetImage()` | A picture of 16 x 16 pixels at the left, like `Icons::Get("Folder")`. The item does not own it, so it must stay until the item is gone. `NULL` for none. With an image, no check mark is drawn |
| `SubMenu()` | The menu that the item opens, `NULL` if it is a normal item |
| `Click` | Event: the item was chosen. The sender is the `MenuItem` |

A shortcut can be `Ctrl+`, `Alt+` and `Shift+` with a letter, `F1` to `F12`, an arrow, `Home`, `End`,
`PgUp`, `PgDn`, `Ins`, `Del`, `Space` or `Enter`.

## ContextMenu

| Member | What it does |
|---|---|
| `Add(sText)` | Adds an item at the end and returns it. The menu owns it |
| `Add(sText, pObject, &Class::Method)` | The same, and adds the method to its `Click` |
| `AddSubMenu(sText)` | Adds an item that opens another menu, and returns that menu, empty. The item owns it |
| `AddSeparator()` | Adds a line between groups of items |
| `Clear()` | Deletes every item, to build the menu again |
| `First()`, `Next(pItem)` | Walks over the items. `NULL` after the last one |
| `Show(pControl, iX, iY, bSelectFirst = false)` | Opens it at this place in the control. `bSelectFirst` selects the first item, for a menu opened with the keyboard |
| `Close()` | Closes it. For a submenu: the whole menu that it is part of |
| `IsOpen()` | It is displayed now |
| `CloseAll()` | Static: closes the menu that is open, if any |
| `HandleShortcut(pKey)` | Chooses the item with this shortcut, also in a submenu, `false` if there is none. `MainMenu` calls it. Call it yourself from `OnKeyDown()` to give a context menu working shortcuts |
| `WasJustClosed()` | The click that is being handled now closed this menu. A button that opens a menu uses it to not open it again |
| `Opening` | Event: before it is displayed, and before a shortcut looks for its item. The time to enable, disable or check items |

`Control::SetContextMenu(&this->Menu)` displays a menu on a right click of that control. A control without one uses the menu of its parent.

A menu without items is not displayed. Only one menu is open at a time (with its submenus).

### A button that opens a menu

```cpp
void OnMore(Component *pSender)
{
	if(!this->Menu.WasJustClosed())
	{
		this->Menu.Show(&this->MoreButton, 0, this->MoreButton.Height());
	}
}
```

### Which item was clicked

Several items can share one handler. The sender is the item, and `Tag()` tells them apart:

```cpp
void OnZoomItem(Component *pSender)
{
	const int iPercent = (int)((MenuItem *)pSender)->Tag();
	this->SetZoom(iPercent);
}
```

## MainMenu

| Member | What it does |
|---|---|
| `Add(sText)` | Adds a menu to the bar and returns it. The bar owns it. `NULL` if there are `MAINMENU_MAX_MENUS` already |
| `Menu(iIndex)` | A menu by its position |
| `Count()` | How many there are |
| `HandleKey(pKey)` | For `Form`: Alt with a letter, F10 and the shortcuts. An application does not call it |
| `OpenNext(pFrom, bForward)` | For the open menu: what Left and Right do. An application does not call it |

`Form::SetMainMenu()` puts the bar at the top of the client area, as wide as the form. `Form::ContentRect()` is the room that is left
for other controls.

## Keys and mouse

| Input | What it does |
|---|---|
| Alt + letter | Opens the menu of the bar with that `&` letter |
| F10 | Opens the first menu of the bar |
| Up, Down | The previous or next item. Separators are skipped |
| Right | Opens a submenu. Otherwise, in a menu bar, the next menu |
| Left | Closes a submenu. Otherwise, in a menu bar, the previous menu |
| Enter, Space | Chooses the item |
| The `&` letter | Chooses that item |
| Escape | Closes the menu, or only the submenu |
| A click outside of it | Closes the menu |
| The mouse on another menu of the bar | Opens that one, while one is open |

A shortcut of a disabled item does nothing, but the key is used up: it does not go to the control with the focus.

## Constants

Public ones, in the headers:

| Constant | Value | Meaning |
|---|---|---|
| `MAINMENU_HEIGHT` | 22 | The height of the menu bar |
| `MAINMENU_MAX_MENUS` | 12 | The most menus in one bar |

Private ones in `Menu.cpp`. They say how an open menu is laid out. Change them there to change every menu of every application:

| Constant | Value | Meaning |
|---|---|---|
| `ITEM_HEIGHT` | 22 | The height of one item, in pixels |
| `SEPARATOR_HEIGHT` | 9 | The height of a separator, with the line in the middle |
| `TEXT_LEFT` | 26 | Where the text of an item starts, from the left edge of the menu. The room before it is for the check mark or the image |
| `TEXT_RIGHT` | 20 | The room at the right of the text, where the arrow of a submenu is drawn |
| `MIN_MENU_WIDTH` | 120 | A menu is never narrower than this |
| `CHECK_MARK` | `(char)251` | The character drawn for a checked item: the √ of the BIOS font. It is at 9 pixels from the left, when the item has no image |
| `SHORTCUT_GAP` | 24 | The least room between the text and the shortcut |
| `REOPEN_TIME` | 250 | Milliseconds. `WasJustClosed()` is true for this long after the menu closed |
| `SUBMENU_OVERLAP` | 3 | How many pixels a submenu covers of the menu that opened it |

An image is drawn at 5 pixels from the left, 16 x 16, and half transparent when the item is disabled. The width of a menu is that of
its widest item: `TEXT_LEFT` + text + (`SHORTCUT_GAP` + shortcut) + `TEXT_RIGHT`. Its height is all items, plus a border of one pixel
above and below.

```
  0    5       21   26                                         width
  |    | image |    | text            SHORTCUT_GAP   Ctrl+S  TEXT_RIGHT |   ITEM_HEIGHT
  |       CHECK_MARK at 9                                          >    |
```

Private ones in `MainMenu.cpp`:

| Constant | Value | Meaning |
|---|---|---|
| `ITEM_PADDING` | 10 | The room at each side of the text of a menu in the bar |
| `FIRST_LEFT` | 2 | Where the first menu starts |
