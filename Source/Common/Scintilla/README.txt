Scintilla 5.7.0 and Lexilla 5.6.0, from https://www.scintilla.org/. License: see Original/scintilla/License.txt and
Original/lexilla/License.txt, which must stay there.
SHA-256 3c295e5d84694b35e5cb7094b78fad617fcc0287390935e381ec2b66d09bb32e scintilla570.zip
SHA-256 141f6b226e537205ae42ebbc847d912884aff7b6dc3a0b2b63a1225348ac2fb9 lexilla560.zip

The files in Original are unchanged. Not there: the tests, the documents, the scripts, the files to build them, and the parts for
Windows, GTK, Qt and macOS.

Ours are:
  ScintillaEditor        The control, the only thing that applications use.
  Languages              The keywords, the extensions, and which kind of text each style of each lexer is.
  ScintillaEngine        Scintilla with the keys, the mouse, the clipboard and the timers of TediOS.
  ScintillaPlatform      What Scintilla draws with, and its lists.
  Bridge.h               What the control and the engine know of each other. The control has no exceptions and no type information,
                         like the Forms library. The engine has both. No exception goes through a function of Bridge.h.
  LexGas.cpp             The lexer "gas", for the assembler of GNU. The one of Lexilla, "as", only knows comments with "#", and needs lists of all
                         instructions and directives.
  Start.cpp              Calls the constructors of the global objects, before the first editor is made.
  Include                std::mutex, std::future and std::async for one thread, because our C++ library has none.
  Library.txt            Tells the build where the files are.

The table of styles in Languages.cpp comes from the comments in Original/lexilla/include/LexicalStyles.iface. The keywords of SQL are
those of SQLite.

To update: replace the directories in Original with those of a newer release, compare Original/lexilla/include/LexicalStyles.iface
for new styles, and run "editortest /test" in TediOS.
