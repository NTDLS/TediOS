# TabStrip

`Forms/TabStrip.h`. A row of tabs, one of them selected. It is only the tabs: the form displays what belongs to the selected one. Everything
of [Control](Control.md) works on it.

## Example

```cpp
#include "../../../Common/Forms/Forms.h"

class TabForm : public Form {
public:
	TabForm(void)
	{
		this->SetText("TabStrip");
		this->SetClientSize(300, 160);
		this->Tabs.SetBounds(8, 8, 284, TABSTRIP_HEIGHT);
		this->Tabs.Add("List");
		this->Tabs.Add("Text");
		this->Tabs.SelectedIndexChanged.Add(this, &TabForm::OnTab);
		this->Add(&this->Tabs);

		this->List.SetBounds(8, 8 + TABSTRIP_HEIGHT, 284, 120);
		this->List.Add("Apple");
		this->Add(&this->List);
		this->Editor.SetBounds(8, 8 + TABSTRIP_HEIGHT, 284, 120);
		this->Add(&this->Editor);
		this->OnTab(this);
	}

private:
	void OnTab(Component *pSender)
	{
		this->List.SetVisible(this->Tabs.SelectedIndex() == 0);
		this->Editor.SetVisible(this->Tabs.SelectedIndex() == 1);
	}

	TabStrip Tabs;
	ListBox List;
	TextEditor Editor;
};

extern "C" int ApplicationMain(void)
{
	TabForm Main;
	return Application::Run(&Main);
}
```

For pages with more than one control, put the controls of each page on a [Panel](Panel.md).

## Members

| Member | What it does |
|---|---|
| `Add(sText)` | Returns its index, -1 without memory. Up to 63 characters |
| `Remove(iIndex)` | If it was selected, the one after it is, or the last one. That raises `SelectedIndexChanged` |
| `SetTabText(iIndex, sText)`, `TabText(iIndex)` | |
| `SetCloseButtons(bShow)` | The selected tab and the one under the mouse have a "x". `false` by default |
| `ClosingIndex()` | During `CloseClicked`: which one |
| `Clear()` | Removes all tabs. The first one that is added after it is selected |
| `Count()` | How many there are |
| `TabsWidth()` | Of all tabs together, in pixels |
| `SetSelectedIndex(iIndex)`, `SelectedIndex()` | The selected tab |

| Event | When |
|---|---|
| `SelectedIndexChanged` | Another tab was selected, also by `SetSelectedIndex()` |
| `CloseClicked` | The "x" of a tab was clicked, or the tab with the middle button. The form decides: `Remove(ClosingIndex())` |

When there is no room for all tabs, there are two arrows at the right, and the wheel moves the tabs too. A right click also selects the tab, before the menu.

Left and Right select another tab while it has the focus. `TABSTRIP_HEIGHT` is 24 pixels.
