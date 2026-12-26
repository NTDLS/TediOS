# Controls

Every control of the Forms library, with an example that can be copied into `Source\Apps\<Name>\Source\Entry.cpp` and built as it is
(see [Your first app](../Guide/FirstApp.md)). Include all of them with:

```cpp
#include "../../../Common/Forms/Forms.h"
```

Start with [Control](Control.md): what is there works on every other control.

| Page | What it is for |
|---|---|
| [Control](Control.md) | The base class: position, size, text, colors, focus, events |
| [Label](Label.md) | Text that the user can not change |
| [Button](Button.md) | Does something when it is clicked |
| [CheckBox](CheckBox.md) | Something that is on or off |
| [TextBox](TextBox.md) | One line of text to type |
| [TextEditor](TextEditor.md) | Many lines of text, with undo, find and a clipboard. `TextDocument` is its text |
| [ScintillaEditor](ScintillaEditor.md) | An editor for source code, with much more. In a library of its own, `Scintilla` |
| [ListBox](ListBox.md) | A list to choose one or more items from |
| [ListView](ListView.md) | A list with columns |
| [DataGrid](DataGrid.md) | Rows and columns of data, like the result of a query. Any number of them |
| [ComboBox](ComboBox.md) | One of several items, with a list that drops down |
| [TreeList](TreeList.md) | A tree with columns |
| [TreeView](TreeView.md) | Items in a tree |
| [Menus](Menu.md) | `MainMenu`, the menu bar; `ContextMenu`, a menu that pops up; `MenuItem` |
| [StatusBar](StatusBar.md) | The line at the bottom of a form |
| [ToolBar](ToolBar.md) | Buttons with small pictures, under the menu bar |
| [ColorPicker](ColorPicker.md) | Squares to choose a color, and a text box to type one |
| [TabStrip](TabStrip.md) | A row of tabs, one of them selected |
| [Splitter](Splitter.md) | A bar between two controls, to give one of them more room |
| [Panel](Panel.md) | Holds other controls, with or without a border |
| [ProgressBar](ProgressBar.md) | How far something is |
| [LineChart](LineChart.md) | A value that changes with the time |
| [ScrollBar](ScrollBar.md) | For a control that displays a part of something larger |
| [Slider](Slider.md) | A value that does not have to be exact, like a volume |
| [Picture](Picture.md) | An image on a form |
| [ImageBox](ImageBox.md) | A large image, with zoom and scroll bars |
| [ConsoleView](ConsoleView.md) | The console of a process that it starts |
| [Timer](Timer.md) | Does something every so many milliseconds. Not a control, it can not be seen |

Forms that are ready to use, like message boxes and the dialogs to open and save a file, are in [Dialogs](../Forms/Dialogs.md).

`formtest` displays nearly all of these at work, `taskman` has a `ListView` and `LineChart`s, `sqlstudio` has `DataGrid`s, a `ScintillaEditor`, `TabStrip`s and `Splitter`s, and `visualdev` a `ToolBar`. The source
of `formtest`, `Source\Apps\FormTest`, is the largest example.

## Which ones can have the focus

Tab stops at `Button`, `CheckBox`, `TextBox`, `TextEditor`, `ScintillaEditor`, `ListBox`, `ListView`, `DataGrid`, `TabStrip`, `ComboBox`, `TreeView`, `TreeList`, `Slider`, `ImageBox` and `ConsoleView`. The others
do not get keys, unless `SetTabStop(true)` says so and a class of your own handles them.
