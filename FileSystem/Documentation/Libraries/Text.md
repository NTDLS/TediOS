# Text: JSON, YAML and XML

`Source/Common/Text` reads settings and other small files in JSON, YAML or XML into one simple tree, to get values
out of it by a path. It only reads: there is no writing, no schema and no validation beyond what reading needs. A
application names the directory in its `Build.bat`: `BuildApplication.bat "%~dp0" NAME Text`.

```yaml
server:
  name: Files
  port: 2424
users:
  - name: Ann
    admin: yes
  - name: Ben
```

```cpp
#include "../../../Common/Application/API.h"
#include "../../../Common/Text/Text.h"
#include "../../../Common/sprintf.H"

extern "C" int ApplicationMain(void)
{
	DataDocument Settings;
	if(!Settings.Load("C:\\System\\Settings.yaml"))
	{
		printf("\n%s, line %u", Settings.ErrorText(), Settings.ErrorLine());
		return 1;
	}
	printf("\n%s on port %d", Settings.GetText("server.name", "TediOS"), Settings.GetInt("server.port", 80));

	//Each item of a list.
	const DataNode *pUsers = Settings.Find("users");
	for(const DataNode *pUser = pUsers ? pUsers->First() : NULL; pUser; pUser = pUser->Next())
	{
		const DataNode *pName = pUser->Child("name");
		printf("\n%s", (pName && pName->Text()) ? pName->Text() : "?");
	}

	//Or one of them, by its path.
	return Settings.GetBool("users[0].admin") ? 0 : 1;
}
```

`Load()` picks the format by the extension (`.json`, `.yaml` or `.yml`, `.xml`), and otherwise by the text like
`Parse()`: `<` first is XML, `{` or `[` is JSON, anything else YAML. Both can also be given the format:
`DATA_FORMAT_AUTO` (0), `DATA_FORMAT_JSON` (1), `DATA_FORMAT_YAML` (2) or `DATA_FORMAT_XML` (3).

## The tree

Every value is a `DataNode` with a name, a text and children:

| | `Kind()` | `Name()` | `Text()` |
|---|---|---|---|
| A JSON object, a YAML mapping | `DATA_OBJECT` | its key | NULL |
| A JSON array, a YAML sequence | `DATA_LIST` | its key | NULL |
| A value | `DATA_VALUE` | its key, `""` in a list | as written: `"8080"`, `"true"`, `"1.5e3"`; NULL for null |
| An XML element | `DATA_OBJECT` with attributes or elements, otherwise `DATA_VALUE` | its name, like `x:item` | its text |
| An XML attribute | `DATA_VALUE` | `@` and its name | its value |

The document itself is `Root()`, with no name. It has the members of the object or the items of the list at the top,
or the root element in XML. A single value alone at the top is its only child, `[0]`. Numbers and true stay text
until `GetInt()` or `GetBool()` reads them, so nothing is lost or rounded. There are no floating-point values.

`First()`, `Next()` and `Parent()` walk the tree, `Item(n)` and `Child("name")` pick a child, and `Find(path)` works
from any node.

## Paths

| Path | Is |
|---|---|
| `server.port` | `port` in `server` |
| `ports[1]` | the second item of the list `ports`, or in XML the second element named `ports` |
| `users[0].name` | `name` of the first user |
| `matrix[1][0]` | a list in a list |
| `[2]` | the third child, whatever its name: an item of a list at the top |
| `config.server.@port` | the attribute `port` of the element `server` in the root element `config` |
| `version\.major` | the name `version.major`: `\` makes the next character part of the name |

Names are compared with case. `""` is the document.

- `Find(path)` gives the node, or NULL.
- `GetText(path, default)` gives the text, or the default when there is nothing there, it is null, or it is a list
  or a JSON or YAML object.
- `GetInt(path, default)` takes a whole number, also `-12` and `0x1F`. Anything else, or one that does not fit in an
  `int`, gives the default.
- `GetBool(path, default)` takes `true`, `yes`, `on`, `1` and `false`, `no`, `off`, `0`, in any case.
- `Count(path)` is how many `path[n]` there are: the items of a list, or the XML elements of that name. With `[n]` at
  the end it is the children of that one.

## What each format reads

**JSON**: all of RFC 8259. `\u` escapes become UTF-8, also pairs of them for characters above `0xFFFF`.

**YAML**, the part that settings files use:
- mappings and sequences, nested by indenting with spaces, also a sequence at the same indent as its key, and
  `- key: value` items;
- values plain, in `'single'` or `"double"` quotes with their escapes, or block text after `|` or `>`, with `-` or
  `+` after it for the line breaks at the end;
- `[a, b]` and `{a: 1, b: 2}` on one line, also nested;
- comments, `%` directives and `---` before the document, and `---` or `...` after it. Only the first document is read.

Not read: anchors (`&a`), aliases (`*a`) and tags (`!tag`), which fail with `DATA_ERROR_UNSUPPORTED` instead of
giving a wrong value; `?` keys; plain values that go on over more lines, quotes or brackets over more lines, and an
indent given after `|`. Tabs can not indent, as in YAML itself. `~`, `null` and an empty value have no text.

**XML**: elements, attributes, text, CDATA, and the entities `&lt;` `&gt;` `&amp;` `&quot;` `&apos;` and `&#...;`.
The declaration `<?xml ...?>`, other `<?...?>`, comments and `<!DOCTYPE ...>` are skipped; nothing a DOCTYPE defines
is used, and an entity that is not known stays as it was written. There are no namespaces: `x:item` is just a name.
The text of an element is all of its text that is not in a child element, with the spaces and line breaks at both
ends removed, and `""` when there is none.

## DataDocument

| Member | What it does |
|---|---|
| `Load(sPath, uFormat = DATA_FORMAT_AUTO)` | Reads a file. `false` if it failed, and the document is empty |
| `Parse(sText, uLength, uFormat = DATA_FORMAT_AUTO)` | Reads a text |
| `Root()` | The document, `NULL` when it is empty |
| `Find(sPath)`, `GetText()`, `GetInt()`, `GetBool()`, `Count()` | See [Paths](#paths) |
| `Format()` | Which format it was |
| `Error()`, `ErrorLine()`, `ErrorText()` | See [Errors](#errors) |
| `Clear()` | Empties it |

## DataNode

| Member | What it does |
|---|---|
| `Name()`, `Text()`, `Kind()` | See [the tree](#the-tree). `DATA_VALUE` is 0, `DATA_OBJECT` 1 and `DATA_LIST` 2 |
| `Count()` | How many children it has |
| `First()`, `Next()`, `Parent()` | Around it in the tree, `NULL` if there is none |
| `Item(uIndex)`, `Child(sName)`, `Find(sPath)` | A child by its place or name, or anything below it by a path |

Nodes belong to the document, and are gone when it loads something else or is destroyed.

## Errors

`Load()` and `Parse()` return false and leave the document empty. `ErrorText()` is a message, and `ErrorLine()` the line, from 1, or 0
when the error is not on a line. `Error()` is one of these:

| Error | Value | Meaning |
|---|---|---|
| `DATA_OK` | 0 | It worked |
| `DATA_ERROR_FILE` | 1 | The file could not be read |
| `DATA_ERROR_SYNTAX` | 2 | There is a mistake in it |
| `DATA_ERROR_UNSUPPORTED` | 3 | It uses something that is not read, like YAML anchors |
| `DATA_ERROR_DEPTH` | 4 | Nested deeper than `DATA_MAX_DEPTH` (64) |
| `DATA_ERROR_SIZE` | 5 | Larger than `DATA_MAX_SIZE` (16 MB) |
| `DATA_ERROR_MEMORY` | 6 | Not enough memory |

## Memory

Each node, name and text is a block of the heap, freed when the document is destroyed or loads another. A file is
read whole first, so `Load()` needs its size once more while it reads.

## TextBuffer and Charset

`Text/TextBuffer.h` is part of the library too. The Browser and MarkDown use it.

`TextBuffer` is text or bytes that grow, always with a null at the end:

| Member | What it does |
|---|---|
| `Add(cChar)`, `Add(sText)`, `Add(pText, uLength)`, `AddNumber(uValue)` | Adds to the end |
| `AddHtml(sText)` | Adds text for HTML, with entities for `<`, `>`, `&`, `"` and what is not ASCII |
| `Text()`, `Length()` | What is in it |
| `Clear()`, `Cut(uLength)` | Empties it, or makes it shorter |
| `Take()` | The text, for the caller to `free()`. The buffer is empty then |
| `Reserve(uMore)`, `Data()`, `SetLength(uLength)` | Room to write into directly |

`Charset` converts text. The fonts of TediOS have the characters of code page 437, and most files are UTF-8:

| Function | What it does |
|---|---|
| `UTF8ToFont(&Out, sText)`, `FontToUTF8(&Out, sText)` | A whole text |
| `NextUTF8(&pText, pEnd)` | The next character of UTF-8, and moves past it. A byte that is not UTF-8 is taken as Windows-1252 |
| `AddForFont(&Out, uCode)`, `AddUTF8(&Out, uCode)` | Adds a character. For the font it is the closest one, or more than one, like `...` |
| `Entity(&pText, pEnd)` | The character of an entity of HTML, like `&eacute;` or `&#233;`, and moves past it. 0 if it is none |
| `FromWindows(uByte)`, `FromFont(uByte)` | A byte of Windows-1252 or code page 437 as Unicode |

## Testing

`datatest` runs the tests that are built in, in `Source/Apps/DataTest/Source/Entry.cpp`, and displays the ones that fail.
`datatest <file>` displays the tree of a file, and `datatest <file> <path>` the value at the path.
