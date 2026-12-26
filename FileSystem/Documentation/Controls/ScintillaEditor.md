# ScintillaEditor

`Scintilla/ScintillaEditor.h`, in a library of its own. An editor for source code: [Scintilla](https://www.scintilla.org/), which many editors on
other systems use too, as a control. It has colors for more than a hundred languages, folding, several cursors, marks, lists of words and call tips.

[TextEditor](TextEditor.md) is the small one, for plain text. An application that only needs that should not use this one: the library is almost 6 MB.

Name `Forms Imaging Scintilla` in `Build.bat`. Add `Fonts` to use `SetFont()`.

## Example

```cpp
#include "../../../Common/STDLib.H"
#include "../../../Common/Forms/Forms.h"
#include "../../../Common/Scintilla/ScintillaEditor.h"

class CodeForm : public Form {
public:
	CodeForm(void)
	{
		this->SetText("ScintillaEditor");
		this->SetClientSize(480, 240);
		this->Editor.SetBounds(0, 0, 480, 240);
		this->Editor.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT | ANCHOR_BOTTOM);
		this->Editor.SetLanguage("cpp");
		this->Editor.SetLineNumbers(true);
		const char *sText = "//An example.\nint main(void)\n{\n\treturn 0;\n}\n";
		this->Editor.LoadText(sText, strlen(sText));
		this->Add(&this->Editor);
	}

private:
	ScintillaEditor Editor;
};

extern "C" int ApplicationMain(void)
{
	if(!Application::Initialize())
	{
		return 1;
	}
	CodeForm *pMain = new CodeForm();
	const int iResult = Application::Run(pMain);
	delete pMain;
	return iResult;
}
```

## Text

A position is a byte from the start of the text. Lines and columns are from 0.

| Member | What it does |
|---|---|
| `LoadText(pText, iLength)` | Replaces the text, and forgets the steps to undo. `false` without memory |
| `LoadFile(sPath, uMaxSize, sWhy)`, `SaveFile(sPath, sWhy)` | The same with a file. `false` if it did not work, with the reason in `sWhy`, like [TextFile](TextEditor.md#textfile) |
| `Text(pLength = NULL)`, `SelectedText(pLength = NULL)` | A copy, with a zero at the end. Free it with `free()` |
| `Length()`, `LineCount()` | How long it is |
| `InsertText(sText)` | In place of the selection. A `\n` becomes the line break that the text has |
| `IsModified()`, `SetSaved()` | Whether it is as it was saved. Undo can make it so again |
| `CursorPosition()`, `CursorLine()`, `CursorColumn()` | Where the cursor is. The column is the one on the screen, with the tabs |
| `Select(iStart, iEnd)`, `SelectAll()`, `HasSelection()` | The selection. The cursor is at its end |
| `GoToLine(iLine)` | Opens the folds that the line is in, and scrolls it to the middle |
| `IsLineVisible(iLine)` | Whether it can be seen without scrolling |
| `Overwrite()` | Typing replaces what is after the cursor. The Insert key changes it |
| `Undo()`, `Redo()`, `CanUndo()`, `CanRedo()` | |
| `Cut()`, `Copy()`, `Paste()`, `CanCut()`, `CanCopy()`, `CanPaste()` | |
| `Find(sText, pWrapped, uFlags = 0)` | Selects the next one, with the `FIND_*` flags of [TextEditor](TextEditor.md). `*pWrapped` is `true` when it started again at the other end |
| `ReplaceAll(sFind, sReplace, uFlags = 0)` | Returns how many. One step to undo |
| `SetReadOnly(bReadOnly)`, `ReadOnly()` | The user can not change it. `LoadText()` still can |

The text has code page 437, like everywhere in TediOS. For UTF-8, call `Send(SCI_SETCODEPAGE, SC_CP_UTF8)` before `LoadText()`. Characters that are not
in the font are not displayed right, but they stay as they are.

## Languages and colors

| Member | What it does |
|---|---|
| `SetLanguage(sName)` | One of the names below, or of any lexer of Lexilla. `NULL` for none. `false` when there is no such language |
| `LanguageOfFile(sFileName)` | The name for a file by its extension, or `NULL`. Static |
| `SetKeywords(iList, sWords)` | With spaces between the words. The lists differ between the languages |
| `SetLineNumbers(bShow)`, `LineNumbers()` | |
| `SetFont(pFont)` | `NULL`, as at first, is the font of the user if it has a fixed width, or else the one of the BIOS |
| `SetStyleColors(iStyle, uFore, uBack)`, `SetStyleBold(iStyle, bBold)` | Another look for one style, until the next `SetLanguage()`. `SCE_*` of `Scintilla/Original/lexilla/include/SciLexer.h`, or `STYLE_*` |

These have keywords: `cpp`, `csharp`, `java`, `javascript`, `json`, `sql`, `markdown`, `yaml`, `html`, `xml`, `css`, `python`, `lua`, `rust`, `bash`,
`batch`, `asm` (NASM), `gas` (the assembler of GNU), `makefile`, `diff` and `ini`. The colors are those of the [theme](../Forms/README.md), and change with it.

## Marks

Bookmarks, errors and what a debugger needs, at the left of the lines:

| Member | What it does |
|---|---|
| `SetMarks(bShow)` | Room for them. `false` by default |
| `SetMark(iLine, uMarks)`, `Mark(iLine)` | All marks of this line, added together. 0 for none |
| `ClearMarks(uMarks)` | These, of all lines |
| `FindMark(iLine, uMarks, bForward = true)` | The first line with one of these, from this line on. -1 if there is none |

| Mark | What it looks like |
|---|---|
| `LINEMARK_BOOKMARK` | A blue ribbon |
| `LINEMARK_WARNING`, `LINEMARK_ERROR` | A yellow or a red bar |
| `LINEMARK_BREAKPOINT` | A red circle |
| `LINEMARK_CURRENT`, `LINEMARK_CALLER` | A yellow or a green arrow, and the line has a color too |

A mark moves with its line. `LoadText()` and `LoadFile()` remove all of them. They are the markers 0 to 7 of Scintilla, so use others for your own.

## Events

| Event | When |
|---|---|
| `CursorMoved` | The cursor or the selection, or whether typing overwrites |
| `Changed` | The text, or whether it is modified |
| `MarkClicked` | A click where the marks are, at the left of the line `ClickedLine()` |
| `Notified` | Everything that Scintilla tells: `Notification()` has it, with the `SCN_*` in `nmhdr.code`. The text can not be changed in this one |

All but the last come when Scintilla is done, so the handler can do everything.

Enter gives the new line the indentation of the one before. Override `IndentLine()` to change that, like Visual Dev does after a `{`.

## Everything else

`Send(uMessage, uFirst, iSecond)` sends a message of Scintilla. They are in `Scintilla/Original/scintilla/include/Scintilla.h`, and
[its documentation](https://www.scintilla.org/ScintillaDoc.html) says what they do:

```cpp
this->Editor.Send(SCI_SETWRAPMODE, SC_WRAP_WORD);
this->Editor.Send(SCI_SETMULTIPLESELECTION, true);				//Ctrl and a click for another cursor.
this->Editor.Send(SCI_AUTOCSHOW, 3, "print printf private");	//A list of words. 3 letters are there already.
this->Editor.Send(SCI_CALLTIPSHOW, this->Editor.CursorPosition(), "int abs(int iValue)");
```

`Source\Apps\EditorTest` has examples of folding, a list of words, a call tip and a wavy line under a word. SQL Studio, MarkDown and Visual Dev use the control too.

What differs from other systems:

- Lists of words and call tips are controls of the form, so they can not be larger than it.
- Text can be dragged in the editor, but not to another control or application.
- In SQL, names like `[this]` and parameters like `:this` have no color of their own. In Markdown, comments and addresses without a link have none.
- There are no bidirectional text and no input methods.
- A color of Scintilla is `0xBBGGRR`, but `SetStyleColors()` has those of TediOS.

## Keys

Those of [TextEditor](TextEditor.md), and these:

| Key | What it does |
|---|---|
| Alt+Shift and an arrow, Alt and the mouse | Selects a rectangle |
| Ctrl and `+`, `-` or `/` of the number block, Ctrl and the wheel | Zooms in, out, or back to 100% |
| Tab, Shift+Tab | With several lines selected: more or less indentation |
| Ctrl+D | The line again, under it |
| Ctrl+L, Ctrl+T | Cuts the line, or swaps it with the one above |
| Ctrl+Left, Ctrl+Right | To the previous or next word |

## How it is made

Scintilla is C++20 with exceptions and the C++ library. All of that stays in `SCINTILLA.BXL`: `Bridge.h` divides the control, which is like the rest
of the Forms library, from the engine. `README.txt` in `Source\Common\Scintilla` says what each file is, and how to update it.

`editortest /test` tests it, and writes the result to `AppData\EditorTest\Results.txt`. `editortest [file]` is for trying it by hand.
