namespace ApplicationBuilder
{
    /// <summary>
    /// Library.txt in the directory of a library, for code from others that is in several directories, like mbedTLS. A library
    /// without it only has the sources of its own directory. Each line is one of these, with a path from the directory of the library:
    ///     sources Original\library       Compiles the sources in that directory too. Options for the compiler can follow.
    ///     exclude Original\library\a.c   Does not compile that file: another one includes it.
    ///     include Original\include       Where #include looks, in this order.
    ///     define NAME=value              A macro.
    /// For a C library that applications can use instead of CRuntime:
    ///     separate                       Only what names it uses it: its functions have the same names as those of CRuntime.
    ///     user-include Include           Where #include looks in the applications that use it. Also in the library itself.
    ///     user-option -fhosted           An option for the compiler, for the applications that use it.
    ///     user-sources Application       Compiled once, and linked into each application that uses it, like the start of a C application.
    /// And for a library that needs that one:
    ///     uses Newlib
    /// An empty line and a line that starts with # are nothing.
    /// </summary>
    internal sealed class LibraryFile
    {
        private const string FileName = "Library.txt";

        private readonly string _commonDirectory;
        private readonly string _library;

        /// <summary>From Source\Common, like Tls\Original\library.</summary>
        public List<SourceDirectory> SourceDirectories { get; } = [];

        /// <summary>Starts with a space, unless there are none.</summary>
        public string CompilerOptions { get; private set; } = "";

        /// <summary>From Source\Common.</summary>
        public HashSet<string> ExcludedFiles { get; } = new(StringComparer.OrdinalIgnoreCase);

        public bool IsSeparate { get; private set; }

        /// <summary>From Source\Common.</summary>
        public List<string> UserIncludeDirectories { get; } = [];

        /// <summary>For the compiler, starts with a space unless there are none.</summary>
        public string UserOptions { get; private set; } = "";

        /// <summary>From Source\Common.</summary>
        public List<SourceDirectory> UserSourceDirectories { get; } = [];

        /// <summary>The names of the separate libraries that this one uses.</summary>
        public List<string> UsedLibraries { get; } = [];

        /// <param name="commonDirectory">Source\Common, where the compiler runs.</param>
        /// <param name="library">The name of the directory of the library.</param>
        public LibraryFile(string commonDirectory, string library)
        {
            _commonDirectory = commonDirectory;
            _library = library;
            string path = Path.Combine(commonDirectory, library, FileName);
            if (!File.Exists(path))
            {
                return;
            }
            foreach (string line in File.ReadLines(path).Select(line => line.Trim()).Where(line => line.Length > 0 && line[0] != '#'))
            {
                if (line == "separate")
                {
                    IsSeparate = true;
                    continue;
                }
                string[] words = line.Split(' ', 2, StringSplitOptions.RemoveEmptyEntries | StringSplitOptions.TrimEntries);
                Add(words[0], words.Length == 2 ? words[1] : throw new BuildException($"This line of {path} has only one word: {line}"));
            }
        }

        private void Add(string keyword, string value)
        {
            switch (keyword)
            {
                case "sources":
                    SourceDirectories.Add(GetSourceDirectory(value));
                    break;
                case "exclude":
                    string file = Path.Combine(_library, value);
                    ExcludedFiles.Add(File.Exists(Path.Combine(_commonDirectory, file)) ? file
                        : throw new BuildException($"{FileName} of {_library} has a file that does not exist: {value}"));
                    break;
                case "include":
                    CompilerOptions += GetIncludeOption(GetDirectory(value));
                    break;
                case "define":
                    CompilerOptions += $" \"-D{value.Replace("\"", "\\\"")}\"";
                    break;
                case "user-include":
                    string directory = GetDirectory(value);
                    UserIncludeDirectories.Add(directory);
                    CompilerOptions += GetIncludeOption(directory);
                    UserOptions += GetIncludeOption(directory);
                    break;
                case "user-option":
                    UserOptions += $" {value}";
                    break;
                case "user-sources":
                    UserSourceDirectories.Add(GetSourceDirectory(value));
                    break;
                case "uses":
                    UsedLibraries.Add(value);
                    break;
                default:
                    throw new BuildException($"{FileName} of {_library} has a line that starts with {keyword}, which means nothing.");
            }
        }

        /// <summary>With the full path: applications are compiled in another directory.</summary>
        private string GetIncludeOption(string directory)
        {
            return $" -I\"{Path.Combine(_commonDirectory, directory)}\"";
        }

        private SourceDirectory GetSourceDirectory(string value)
        {
            string[] words = value.Split(' ', 2, StringSplitOptions.RemoveEmptyEntries | StringSplitOptions.TrimEntries);
            return new SourceDirectory(GetDirectory(words[0]), words.Length == 2 ? $" {words[1]}" : "");
        }

        private string GetDirectory(string name)
        {
            string directory = Path.Combine(_library, name);
            return Directory.Exists(Path.Combine(_commonDirectory, directory)) ? directory
                : throw new BuildException($"{FileName} of {_library} has a directory that does not exist: {name}");
        }
    }

    /// <param name="Path">From Source\Common.</param>
    /// <param name="Options">For the compiler, only for the files in it. Starts with a space, unless there are none.</param>
    internal sealed record SourceDirectory(string Path, string Options = "");
}
