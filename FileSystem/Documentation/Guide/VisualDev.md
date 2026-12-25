# Visual Dev

Visual Dev writes, builds and runs applications for TediOS, in TediOS. It is in the menu *Tools*, and has two parts:

| Part | What it is |
|---|---|
| `\Apps\VisualDev\IDE\VisualDev.bxe` | The window: the project at the left, the files in tabs, and the output at the bottom |
| `\Apps\VisualDev\Compiler\VdBuild.bxe` | [`vdbuild`](#vdbuild): builds a project. Visual Dev starts it, and a batch file can too |

The compilers are [`gcc` and `g++`](../Libraries/GCC.md), and [`nasm`](../Libraries/Nasm.md) for assembly. The headers and libraries are those of [the SDK](SDK.md), in `\Development`, without any settings.
Compiling C++ needs memory: give a virtual machine 1 GB or more.

## The first application

1. *File*, *New project...*, and choose *Application with windows*. It gets a directory with its name, normally in `C:\Projects`.
2. F7 builds it. The messages are in *Build*, at the bottom.
3. F5 builds what has changed and starts it. What it prints with `printf()` is in *Debug*.

After an error, F4 goes to its line. A double click on a message does that too. The lines with errors have a red mark at the left, and those with
warnings a yellow one.

`visualdev <file>` opens a project or a file. Without one it opens the last project, with the tabs that it had.

## Keys

They are those of Visual C++ 6.0. F1 displays them.

| Key | What it does |
|---|---|
| F7 | Build: compiles what has changed, and links |
| Ctrl+F7 | Compiles only this file |
| Ctrl+Break | Stops the build |
| F4, Shift+F4 | The next and previous error, or the next line that *Find in Files* found |
| Ctrl+F5 | Execute: builds, and starts the application on its own |
| F5 | Go: the same, but its text goes to *Debug*, with its exit code at the end |
| Shift+F5 | Stops the application |
| Alt+F7 | The settings of the project |
| Alt+0, Alt+2 | The project and the output. Again hides it |
| Ctrl+N, Ctrl+O, Ctrl+S, Ctrl+Shift+S | A new file, open, save, save all |
| Ctrl+Shift+N, Ctrl+Shift+O | A new project, another project |
| Ctrl+Tab, Ctrl+F6 | The next tab. With Shift the previous one |
| Ctrl+F4 | Closes the tab. The middle mouse button on a tab does that too |
| Ctrl+F | Find, with the word at the cursor |
| F3, Shift+F3 | The next and previous one |
| Ctrl+F3, Ctrl+Shift+F3 | The next and previous place of the word at the cursor |
| Ctrl+H | Replace |
| Ctrl+Shift+F | Find in Files: all files of the project, and the headers of the SDK if you want |
| Ctrl+G | Go to a line |
| Ctrl+] | The matching brace |
| Ctrl+F2 | Sets or removes a bookmark, a blue mark |
| F2, Shift+F2, Ctrl+Shift+F2 | The next bookmark, the previous one, remove all |
| Ctrl+Shift+G | Opens the header of the `#include` in this line |
| Ctrl+L, Ctrl+Shift+L | Cuts or deletes the line |
| Ctrl+U, Ctrl+Shift+U | Lower or upper case, of what is selected |

Enter keeps the indentation, with a tab more after a `{`. A `}` gets the indentation of the line with its `{`.

**There is no debugger.** F5 is only another way to run: no breakpoints, and no steps.

## Building

- A build first saves all files that have a name.
- A console application gets a window of its own, which stays until a key is pressed. That is also the case with F5: it can ask for input there.
- The linker can not replace an application that runs. Visual Dev asks to stop it when it started it.
- A file that another application changed is read again. If it has changes here too, Visual Dev asks.

## The project pane

The right button adds, renames and removes files and folders. **Removing a file only takes it out of the project**: it stays on the disk. Del does the same. The
folders are only there: they are no directories. A file can be dragged to another one.

## The settings

| Page | What is in it |
|---|---|
| *General* | The name, the output file, the directory for the objects, and the arguments that the application gets |
| *C/C++* | The directories with headers, the defines, more options, the standard of C++, and how to optimize |
| *Link* | Libraries of your own, the directories that they are in, and more options |

An output that ends in `.bxl` makes a library, which applications load when they start. To use one:

- *Header directories* has the directory with its header.
- *Libraries* has its name without the end, like `MYLIB` for `MYLIB.BXL`, and *Directories with libraries* the place where it is.
- The library must be next to the application when it runs, or in `\System\Libraries`.

All [libraries of TediOS](../Libraries/README.md) are there without any setting. An application only gets those that it uses.

## The project file

The `.vdproj` file is JSON. Paths are from its directory, with `/`:

```json
{
  "name": "Hello",
  "output": "Bin/Hello.bxe",
  "intermediate": "Obj",
  "headers": ["Include", "../Shared/Include"],
  "arguments": "",
  "compiler": {
    "standard": "gnu++17",
    "optimize": "speed",
    "warnings": true,
    "debug": true,
    "defines": ["DEBUG", "SIZE=10"],
    "options": ""
  },
  "linker": {
    "libraries": [],
    "directories": [],
    "options": ""
  },
  "layout": [
    {
      "folder": "Source Files",
      "files": [
        "Source/Main.cpp"
      ]
    },
    {
      "folder": "Header Files",
      "files": []
    }
  ]
}
```

| Name | What it is | Without it |
|---|---|---|
| `name` | The name of the project | That of the file |
| `output` | The application (`.bxe`) or library (`.bxl`) | The name with `.bxe`, next to the project |
| `intermediate` | The directory for the objects. It can always be deleted | `Obj` |
| `headers` | Where `#include` looks, besides the SDK | None |
| `arguments` | For running it | None |
| `compiler.standard` | `-std`, for C++ | `gnu++17` |
| `compiler.optimize` | `none`, `speed` or `size` | `speed` |
| `compiler.warnings` | `-Wall` | `true` |
| `compiler.debug` | `-g1`: a message of the linker has the line | `true` |
| `compiler.defines` | `NAME` or `NAME=value`. For `nasm` too | None |
| `compiler.options`, `linker.options` | As they are typed. Not for `nasm` | None |
| `linker.libraries`, `linker.directories` | `-l` and `-L` | None |
| `layout` | The folders of the pane, with their files | None |

The end of a file says what happens to it: `.cpp`, `.cc` and `.cxx` are C++, `.c` is C, `.s` is assembly for `as`, and `.asm` is for `nasm`. The others are not
compiled. Visual Dev writes the whole file again when something changes, so other names in it are lost.

## vdbuild

```
vdbuild [project.vdproj] [/rebuild | /clean | /compile <file>]
```

Without a project, it is the only one in the current directory. The exit code is 0, or 1 after an error, so `vdbuild Hello.vdproj && Bin\Hello` works.

- It compiles a file when the file, a header that it includes, or the command has changed. It links when an object, the settings or a library has changed.
- Several files are compiled at the same time: one on each CPU, but only as many as there is memory for, 256 MB for each. After an error the others are still compiled, so that you see all errors at once.
- `/clean` deletes the objects and the output, and nothing else.

## Templates

Each directory in `\AppData\VisualDev\Templates` is a kind of project in *New project*. It has a `Project.vdproj`, with three more names: `title`, `description` and
`order`, the place in the list. The files in its `layout` are copied, and `$name$` in them becomes the name of the project. In the name of a file
that is `$name$` in the `layout`, and `_name_` on the disk.

## In the source

`Source\Apps\VisualDev`:

| Directory | What is in it |
|---|---|
| `Project` | `Project`: reads and writes the `.vdproj` file. Both applications compile it |
| `Compiler` | `ProjectBuilder`. It uses the classes of `Source\Apps\ApplicationBuilder` that run compilers and know what has changed |
| `IDE` | `MainForm`, in four files, `CodeEditor`, `CodeHighlighter`, `OutputPane`, `ProjectPane`, and the dialogs |

Its settings and the list of recent projects are in `\AppData\VisualDev`. The tabs that were open are in the directory for the objects.
