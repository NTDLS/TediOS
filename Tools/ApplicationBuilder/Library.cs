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

        /// <summary>Files in its directories that are not compiled, from Library.txt.</summary>
        public HashSet<string> ExcludedFiles { get; init; } = [];

        /// <summary>Only used by what names it: a C library has the same names as CRuntime. See LibraryFile.</summary>
        public bool IsSeparate { get; init; }

        /// <summary>The separate libraries that it uses, by name.</summary>
        public List<string> NamedLibraries { get; init; } = [];

        /// <summary>For the compiler, when it compiles an application that uses this library.</summary>
        public string UserOptions { get; init; } = "";

        public List<SourceDirectory> UserDirectories { get; init; } = [];

        /// <summary>Linked into each application that uses this library.</summary>
        public List<string> UserObjects { get; } = [];

        public List<string> Objects { get; } = [];

        /// <summary>The libraries that it uses itself.</summary>
        public List<Library> Libraries { get; } = [];

        /// <summary>Its functions and variables, and where they are from its start. Known once it is linked.</summary>
        public Dictionary<string, uint> Exports { get; set; } = [];

        /// <summary>
        /// Changes with every change in a header, also in those of the libraries that it uses. A class can have another size then, so
        /// the kernel does not let an application use a library with another number than the one it was built with.
        /// </summary>
        public ulong Interface { get; set; }
    }
}
