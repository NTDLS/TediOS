# TextEditor and TextDocument

`Forms/TextEditor.h` and `Forms/TextDocument.h`. Text of many lines, with a cursor, a selection, scroll bars, undo and redo, line
numbers, find and replace, and a clipboard. Notepad is this control with a menu. Everything of [Control](Control.md) works on it, but
the text is not `Text()`: use `LoadText()` and `Document()`. [SyntaxEditor](SyntaxEditor.md) is a `TextEditor` with colors.

## Example

```cpp
#include "../../../Common/Forms/Forms.h"
#include "../../../Common/STDLib.H"

class EditorForm : public Form {
public:
	EditorForm(void)
	{
		this->SetText("TextEditor");
		this->SetClientSize(480, 300);

		ContextMenu *pEdit = this->Menu.Add("&Edit");
		this->pUndo = pEdit->Add("&Undo", this, &EditorForm::OnUndo);
		this->pPaste = pEdit->Add("&Paste", this, &EditorForm::OnPaste);
		pEdit->AddSeparator();
		pEdit->Add("&Find...", this, &EditorForm::OnFind)->SetShortcut(KEY_F, KEYMOD_CTRL);
		pEdit->Opening.Add(this, &EditorForm::OnOpening);
		this->SetMainMenu(&this->Menu);

		const Rect rContent = this->ContentRect();
		this->Editor.SetBounds(rContent.iX, rContent.iY, rContent.iWidth, rContent.iHeight);
		this->Editor.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT | ANCHOR_BOTTOM);
		this->Editor.SetLineNumbers(true);
		this->Editor.Changed.Add(this, &EditorForm::OnChanged);
		this->Add(&this->Editor);

		const char *sText = "First line\nSecond line\n";
		this->Editor.LoadText(sText, strlen(sText));
	}

private:
	void OnOpening(Component *pSender)
	{
		this->pUndo->SetEnabled(this->Editor.CanUndo());
		this->pPaste->SetEnabled(TextEditor::CanPaste());
	}

	void OnUndo(Component *pSender) { this->Editor.Undo(); }
	void OnPaste(Component *pSender) { this->Editor.Paste(); }

	void OnFind(Component *pSender)
	{
		char sFind[64] = "";
		bool bWrapped;
		if(InputBox::Show(this, "Find", "Text to find:", sFind, sizeof(sFind)) && !this->Editor.Find(sFind, &bWrapped))
		{
			MessageBox::Show(this, "It was not found.", "Find", MB_OK, ICON_INFORMATION);
		}
	}

	void OnChanged(Component *pSender)
	{
		this->SetText(this->Editor.IsModified() ? "TextEditor *" : "TextEditor");
	}

	MainMenu Menu;
	TextEditor Editor;
	MenuItem *pUndo;
	MenuItem *pPaste;
};

extern "C" int ApplicationMain(void)
{
	EditorForm Main;
	return Application::Run(&Main);
}
```

## TextEditor

### The text

| Member | What it does |
|---|---|
| `LoadText(pText, iLength)` | Replaces everything, and forgets the steps to undo. `false` without memory |
| `Document()` | The [TextDocument](#textdocument) with the lines |
| `IsModified()`, `SetSaved()` | Whether it changed since it was loaded, or since `SetSaved()`. Undoing back to that point makes it unmodified again |

### Cursor and selection

| Member | What it does |
|---|---|
| `CursorPosition()` | A `TEXTPOS`, with `iLine` and `iColumn` from 0 |
| `HasSelection()`, `SelectAll()` | The selection |
| `Select(Start, End)`, `SelectionStart()` | Selects from one `TEXTPOS` to another, and scrolls there. The start is the cursor when nothing is selected |
| `SelectedText(&iLength)` | A copy of it, with a null at the end. `NULL` without a selection or memory. Free it with `free()` |
| `GoToLine(iLine)` | Goes to a line, counted from 1, and puts it in the middle |
| `IsLineVisible(iLine)` | Whether this line, counted from 1, can be seen without scrolling |

### Changes

| Member | What it does |
|---|---|
| `Undo()`, `Redo()`, `CanUndo()`, `CanRedo()` | One step at a time. Typing a word is one step |
| `Cut()`, `Copy()`, `Paste()`, `Delete()` | `Delete()` removes the selection, or the character after the cursor |
| `CanCut()`, `CanCopy()`, `CanPaste()` | Whether that would do something. The [clipboard](../API/Clipboard.md) is that of all applications |
| `InsertText(sText)` | Puts it in place of the selection, as if it was pasted |
| `Find(sText, &bWrapped, uFlags)` | Finds the text after the selection, and selects it. `bWrapped`: it started again at the top. `false` if it is not there. `uFlags`: `FIND_CASE`, capitals matter; `FIND_WORD`, not a part of a longer word; `FIND_UP`, backwards. 0 by default |
| `ReplaceAll(sFind, sReplace, uFlags)` | Returns how many. One step to undo |

### Looks

| Member | What it does |
|---|---|
| `SetReadOnly(bReadOnly)`, `ReadOnly()` | The user can select and copy, but not change the text. Tab goes to the next control then. `false` by default |
| `SetOverwrite(bOverwrite)`, `Overwrite()` | Typing replaces the characters after the cursor. `false` by default |
| `SetFont(pFont)`, `TextFont()` | A [font](../Libraries/Fonts.md) with a fixed width. `false` for another one. `NULL`, the default, is the font of all windows if that has a fixed width, or else the one of the BIOS |
| `SetLineNumbers(bShow)`, `LineNumbers()` | Numbers at the left. `false` by default |
| `SetMarks(bShow)` | Room at the left for marks. `false` by default |
| `SetMark(iLine, uMark)`, `Mark(iLine)` | `TEXTMARK_BOOKMARK` (blue), `TEXTMARK_ERROR` (red), `TEXTMARK_WARNING` (yellow), or 0. For a debugger: `TEXTMARK_BREAKPOINT` (a red circle), `TEXTMARK_CURRENT` and `TEXTMARK_CALLER` (a yellow and a green arrow, and the line has a color too). `iLine` is from 0. A mark moves with its line |
| `ClearMarks(uMarks)` | These, of all lines |

### Events

| Event | When |
|---|---|
| `CursorMoved` | The cursor or the selection changed |
| `Changed` | The text changed, or whether it is modified |
| `MarkClicked` | A click where the marks are, at the left of the line `ClickedLine()`. Without a handler it is one into the line |

### Keys and mouse

| Input | What it does |
|---|---|
| The arrows, Page Up, Page Down | Move the cursor |
| Home | The start of the text of the line, and then the start of the line |
| End | The end of the line |
| Ctrl+Left, Ctrl+Right | By a word |
| Ctrl+Up, Ctrl+Down | Scroll, the cursor stays |
| Ctrl+Home, Ctrl+End | The start and the end of the text |
| Shift with any of these | Selects |
| Ctrl+A | Selects all |
| Ctrl+Z, Ctrl+Y | Undo, redo |
| Ctrl+X or Shift+Delete | Cut |
| Ctrl+C or Ctrl+Insert | Copy |
| A right click | A menu to cut, copy and paste, unless `SetContextMenu()` was called |
| Ctrl+V or Shift+Insert | Paste |
| Insert | Overwrite on or off |
| Tab, Shift+Tab | With lines selected: indents them, or takes an indent away. Tab without a selection types one |
| Escape | Removes the selection. Without one, the key goes to the form |
| A click, dragging, a double click | Places the cursor, selects, selects a word |
| The wheel | Scrolls [`wheelLines`](../API/Preferences.md), 3 by default |

Tab does not go to the next control here.

### In a class of your own

`IndentLine()` can be overridden to change the start of the line that Enter makes, like Visual Dev does after a `{`. `PaintText()` draws a part of a line that is not selected, and can be overridden. `SyntaxEditor` does that for its colors.

### Defaults

320 x 200 pixels, a tab stop, `COLOR_WINDOW`.

### Constants

| Constant | Where | Value | Meaning |
|---|---|---|---|
| `TEXTEDITOR_TAB_SIZE` | `TextEditor.h` | 4 | Columns from one tab stop to the next |
| `TEXT_MARGIN` | `TextEditor.cpp` | 4 | Pixels at the left of the text |
| `MAX_VISIBLE` | `TextEditor.cpp` | 512 | The most columns of one line that are drawn |
| `COLOR_GUTTER` | `TextEditor.cpp` | | Behind the line numbers |
| `LASTEDIT_*` | `TextEditor.cpp` | | What the last key did, so that typing a word is one step to undo |

## TextFile

`Forms/TextFile.h`, part of `Forms.h`. Loads a file into a `TextEditor` or `SyntaxEditor`, and saves it. Notepad, MarkDown and SQL Studio use it.

```cpp
char sWhy[TEXTFILE_WHY_SIZE];
if(!TextFile::Load(&this->Editor, "C:\\Notes.txt", 8 * 1024 * 1024, sWhy))
{
	MessageBox::Show(this, sWhy, "Open", MB_OK, ICON_ERROR);
}
```

| Function | What it does |
|---|---|
| `Load(pEditor, sPath, uMaxSize, sWhy)` | Replaces the text. `false` if the file can not be read or is larger, with the reason in `sWhy` |
| `Save(pEditor, sPath, sWhy, &uBytes)` | Writes the text with the line breaks that the file had, and the text is not modified anymore. The size is optional |

`Save()` writes a temporary file first, so that the old one is not lost, see [Files](../API/Files.md#saving-without-losing-the-old-file).
After a `Load()` that failed, the editor has its old text. Only without memory it is empty: do not save that in place of the old file.

## TextDocument

The text without the control: a list of lines, with undo and redo. Get it with `TextEditor::Document()`. A position is a `TEXTPOS`: a
line and a byte in that line, both from 0. Lines do not include their line break. Text that goes in or comes out has `\n` between lines.

### Members

| Member | What it does |
|---|---|
| `Initialize()`, `Destroy()` | Only for a document without a `TextEditor`: call the first before anything else, and the second at the end |
| `SetText(pText, iLength)` | Replaces everything, and forgets the steps to undo |
| `UsesCRLF()` | The text that was loaded had `\r\n` at the end of its lines |
| `LineCount()`, `LineText(iLine)`, `LineLength(iLine)` | The lines. There is always at least one |
| `Clamp(Pos)` | The nearest position that exists |
| `Compare(A, B)` | Static: less than 0, 0 or more than 0, like `strcmp()` |
| `BeginGroup()` | Starts an action: all changes until the next `BeginGroup()` are undone at once |
| `Insert(At, pText, iLength, &End, Merge)` | Inserts text, and says where it ends |
| `Delete(Start, End, Merge)` | Deletes from one position to another |
| `GetText(Start, End, &iLength)` | A copy of that part, `NULL` without memory. Free it with `free()` |
| `CanUndo()`, `CanRedo()`, `Undo(&Cursor)`, `Redo(&Cursor)` | The steps. `Cursor` gets the place of the change |
| `IsModified()`, `SetSaved()` | As in `TextEditor` |
| `TakeFirstChanged()` | The first line that was changed since the last call, or a number after the last line. `SyntaxEditor` uses it |
| `Find(sText, From, &Start, &End, &bWrapped, uFlags)` | Finds a text in one line, from a position. The flags are those of the editor |
| `LineMark(iLine)`, `SetLineMark(iLine, uMark)` | A number that stays with the line |

After changing the document of a `TextEditor` directly, the control does not know it. Use the functions of the control for that.

### Merging

How a change can become part of the last step to undo, instead of a new one:

| Constant | When it merges |
|---|---|
| `MERGE_NONE` | Never. The default |
| `MERGE_TYPING` | Text inserted right after the last inserted text |
| `MERGE_BACKSPACE` | Text deleted right before the last deleted text |
| `MERGE_DELETE` | Text deleted at the same place as the last deleted text |

### Types and constants

| Name | Meaning |
|---|---|
| `TEXTPOS` | `iLine` and `iColumn`. A tab is one column here, and up to four on the screen |
| `TEXTLINE` | How a line is kept: `pText`, `iLength`, `iCapacity`, `uMark` |
| `UNDOSTEP` | How a step to undo is kept |
| `MAX_UNDO_STEPS` (2000) | The most steps. The oldest ones are forgotten |
| `NO_SAVED_STATE` | In `TextDocument.cpp`: the saved text can not be reached any more with undo and redo |
