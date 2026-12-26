namespace ApplicationBuilder
{
    /// <summary>
    /// A library that applications share: a directory in Source\Common, like Forms. The files in Common itself and the application library
    /// are together, as TEDIOS: every application uses that one.
    /// </summary>
    internal sealed class Library
    {
        public const string SystemName = "TEDIOS";
        public const string Extension = ".BXL";

        /// <summary>The name of its file without the extension, in upper case.</summary>
        public required string Name { get; init; }

        /// <summary>In Source\Common. Empty for Common itself.</summary>
        public required SourceDirectory[] Directories { get; init; }

        /// <summary>What applications include from it.</summary>
        public required string[] HeaderDirectories { get; init; }

        /// <summary>More options for the compiler, from Library.txt.</summary>
        public string CompilerOptions { get; init; } = "";

        /// <summary>From Library.txt, and those of the libraries that it uses are before them.</summary>
        public CompilerOptions LastOptions { get; init; } = new();

        /// <summary>Single files with their options.</summary>
        public Dictionary<string, string> SourceFiles { get; init; } = [];

        /// <summary>What uses it gets a copy of the parts that it needs, instead of sharing it. Its file is an archive, .a.</summary>
        public bool IsArchive { get; init; }

        /// <summary>Where the archive goes for the linker in TediOS, from FileSystem. Null when it does not.</summary>
        public string? ArchivePath { get; init; }

        /// <summary>Files in its directories that are not compiled, from Library.txt.</summary>
        public HashSet<string> ExcludedFiles { get; init; } = [];

        /// <summary>Only used by what names it: a C library has the same names as CRuntime. See SourcesFile.</summary>
        public bool IsSeparate { get; init; }

        /// <summary>It calls the constructors of its global objects itself. In all others nothing would.</summary>
        public bool HasConstructors { get; init; }

        /// <summary>The separate libraries that it uses, by name.</summary>
        public List<string> NamedLibraries { get; init; } = [];

        /// <summary>For the compiler, when it compiles an application that uses this library.</summary>
        public CompilerOptions UserOptions { get; init; } = new();

        public List<SourceDirectory> UserDirectories { get; init; } = [];

        /// <summary>Linked into each application that uses this library.</summary>
        public List<string> UserObjects { get; } = [];

        public List<string> Objects { get; } = [];

        /// <summary>The libraries that it uses itself.</summary>
        public List<Library> Libraries { get; } = [];

        /// <summary>
        /// Changes with every change in a header, also in those of the libraries that it uses. A class can have another size then. It is the
        /// version of the library for the linker, which puts it in everything that uses the library: the kernel does not let an application
        /// use a library with another version than the one it was built with.
        /// </summary>
        public string Interface { get; set; } = "";
    }

    /// <summary>For the compiler. Each starts with a space, unless there are none.</summary>
    /// <param name="All">For C and C++.</param>
    /// <param name="Cpp">Only for C++, after the others.</param>
    internal sealed record CompilerOptions(string All = "", string Cpp = "")
    {
        public static CompilerOptions operator +(CompilerOptions first, CompilerOptions second)
        {
            return new CompilerOptions(first.All + second.All, first.Cpp + second.Cpp);
        }
    }
}
