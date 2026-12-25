# SyntaxEditor and Highlighter

`Forms/SyntaxEditor.h` and `Forms/Highlighter.h`. A [TextEditor](TextEditor.md) that gives the parts of the text colors, like comments and
keywords. Everything of `TextEditor` works on it. The control does not know any language: a `Highlighter` does, and there is one for each.

## Example

```cpp
#include "../../../Common/Forms/Forms.h"
#include "../../../Common/STDLib.H"

class IniHighlighter : public Highlighter {
public:
	virtual int HighlightLine(const char *pText, int iLength, int iState, byte *pKinds)
	{
		if(iLength > 0 && pText[0] == ';')
		{
			memset(pKinds, SYNTAX_COMMENT, iLength);
		}
		else if(iLength > 0 && pText[0] == '[')
		{
			memset(pKinds, SYNTAX_KEYWORD, iLength);
		}
		return 0;
	}
};

class IniForm : public Form {
public:
	IniForm(void)
	{
		this->SetText("SyntaxEditor");
		this->SetClientSize(360, 200);
		this->Editor.SetBounds(0, 0, 360, 200);
		this->Editor.SetHighlighter(&this->Ini);
		const char *sText = "; A comment\n[Section]\nName = Value\n";
		this->Editor.LoadText(sText, strlen(sText));
		this->Add(&this->Editor);
	}

private:
	IniHighlighter Ini;
	SyntaxEditor Editor;
};

extern "C" int ApplicationMain(void)
{
	IniForm Main;
	return Application::Run(&Main);
}
```

## SyntaxEditor

| Member | What it does |
|---|---|
| `SetHighlighter(pHighlighter)`, `GetHighlighter()` | The language. The editor does not own it. `NULL`, the default, for black text |

## Highlighter

`HighlightLine(pText, iLength, iState, pKinds)` sets the kind of each byte of one line in `pKinds`. They are all `SYNTAX_TEXT` before. The text
is not ended by a null.

| Kind | For |
|---|---|
| `SYNTAX_TEXT` | Everything else |
| `SYNTAX_KEYWORD` | Words of the language |
| `SYNTAX_STRING` | Text between quotes |
| `SYNTAX_NUMBER` | Numbers |
| `SYNTAX_COMMENT` | Comments |
| `SYNTAX_NAME` | Names that are written in a special way, like a variable with a `$` or a quoted column |

What it returns is the `iState` of the next line, and it is 0 for the first line. That is for what goes on after the end of a line: return 1 when
a comment is still open, for example, and start in the comment when `iState` is 1. Do not remember anything else between calls, any line can
be asked for at any time.

The editor keeps the state of each line, so after a change only the lines from there to the bottom of the view are looked at again.

`Source\Apps\SQLStudio\Source\SQLHighlighter.cpp` is the one for SQL, with comments, strings and names of more than one line.
`Source\Apps\MarkDown\Source\MarkdownHighlighter.cpp` is the one for Markdown, and `Source\Apps\VisualDev\IDE\Source\CodeHighlighter.cpp` has C, C++, assembly and JSON.
