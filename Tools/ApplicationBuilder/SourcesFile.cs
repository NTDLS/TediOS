namespace ApplicationBuilder
{
    /// <summary>
    /// Library.txt in the directory of a library, or Application.txt in that of an application, for code from others that is in several
    /// directories, like mbedTLS. A library without it only has the sources of its own directory, and an application those in Source. Each
    /// line is one of these, with a path from the directory that the file is in:
    ///     sources Original\library       Compiles the sources in that directory too. Options for the compiler can follow.
    ///     source Original\library\a.c -O2  Compiles that file. When its directory is also here, only the options are for this file.
    ///     exclude Original\library\a.c   Does not compile that file: another one includes it.
    ///     include Original\include       Where #include looks, in this order.
    ///     define NAME=value              A macro.
    ///     option -O2                     An option for the compiler, after those of the libraries that it uses.
    ///     cpp-option -std=gnu++14        The same, but only for C++.
    ///     copy Original\include Development\X  What is in it also goes to that directory of TediOS, except files that an
    ///                                    earlier line has put there. It can also be one file.
    ///     copy-headers ..\Forms Development\X  The same, but only the headers, and not those of the directories in it.
    /// Only for an application:
    ///     output Development\X           Goes to that directory of TediOS instead of Apps.
    /// Only for a library:
    ///     archive                        What uses it gets its own copy of the parts that it needs. There is no file for it in TediOS.
    ///     archive Development\X\libx.a   The same, and the linker in TediOS finds it there.
    /// Only for a library that applications have to name, like a C library that they can use instead of CRuntime:
    ///     separate                       Only what names it uses it: its functions have the same names as those of CRuntime.
    ///     user-include Include           Where #include looks in the applications that use it. Also in the library itself.
    ///     user-option -fhosted           An option for the compiler, for the applications that use it.
    ///     user-cpp-option -frtti         The same, but only for C++.
    ///     user-sources Application       Compiled once, and linked into each application that uses it, like the start of a C application.
    /// And for a library that needs that one:
    ///     uses Newlib
    ///     constructors                   It can have global objects with a constructor, and calls those itself. In all others nothing would.
    /// An empty line and a line that starts with # are nothing.
    /// </summary>
    internal sealed class SourcesFile
    {
        private const string LibraryFileName = "Library.txt";
        private const string ApplicationFileName = "Application.txt";
        private const string DriverFileName = "Driver.txt";

        private readonly string _baseDirectory;
        private readonly string _name;
        private readonly string _path;

        /// <summary>From the base directory, like Tls\Original\library.</summary>
        public List<SourceDirectory> SourceDirectories { get; } = [];

        /// <summary>Starts with a space, unless there are none.</summary>
        public string CompilerOptions { get; private set; } = "";

        /// <summary>Single files with their options, from the base directory. They are not compiled again with their directory.</summary>
        public Dictionary<string, string> SourceFiles { get; } = new(StringComparer.OrdinalIgnoreCase);

        /// <summary>After those of the libraries that it uses. Starts with a space, unless there are none.</summary>
        public string LastOptions { get; private set; } = "";

        /// <summary>The same, but only for C++.</summary>
        public string LastCppOptions { get; private set; } = "";

        /// <summary>Where the application goes, from FileSystem. Null for Apps.</summary>
        public string? OutputDirectory { get; private set; }

        public bool IsArchive { get; private set; }

        /// <summary>Where the archive goes for the linker in TediOS, from FileSystem. Null when it does not.</summary>
        public string? ArchivePath { get; private set; }

        /// <summary>From the base directory.</summary>
        public HashSet<string> ExcludedFiles { get; } = new(StringComparer.OrdinalIgnoreCase);

        public List<CopiedDirectory> CopiedDirectories { get; } = [];

        public bool IsSeparate { get; private set; }

        /// <summary>The library calls the constructors of its global objects.</summary>
        public bool HasConstructors { get; private set; }

        /// <summary>From Source\Common.</summary>
        public List<string> UserIncludeDirectories { get; } = [];

        /// <summary>For the compiler, starts with a space unless there are none.</summary>
        public string UserOptions { get; private set; } = "";

        /// <summary>The same, but only for C++.</summary>
        public string UserCppOptions { get; private set; } = "";

        /// <summary>From Source\Common.</summary>
        public List<SourceDirectory> UserSourceDirectories { get; } = [];

        /// <summary>The names of the separate libraries that this one uses.</summary>
        public List<string> UsedLibraries { get; } = [];

        /// <param name="commonDirectory">Source\Common, where the compiler runs.</param>
        /// <param name="name">The name of the directory of the library.</param>
        public static SourcesFile ForLibrary(string commonDirectory, string name)
        {
            return new SourcesFile(commonDirectory, name, LibraryFileName);
        }

        /// <param name="appsDirectory">Source\Apps, where the compiler runs.</param>
        /// <param name="name">The name of the directory of the application.</param>
        public static SourcesFile ForApplication(string appsDirectory, string name)
        {
            return new SourcesFile(appsDirectory, name, ApplicationFileName);
        }

        /// <param name="driversDirectory">Source\Drivers, where the compiler runs.</param>
        /// <param name="name">The name of the directory of the driver.</param>
        public static SourcesFile ForDriver(string driversDirectory, string name)
        {
            return new SourcesFile(driversDirectory, name, DriverFileName);
        }

        private SourcesFile(string baseDirectory, string name, string fileName)
        {
            _baseDirectory = baseDirectory;
            _name = name;
            _path = Path.Combine(baseDirectory, name, fileName);
            if (!File.Exists(_path))
            {
                return;
            }
            foreach (string line in File.ReadLines(_path).Select(line => line.Trim()).Where(line => line.Length > 0 && line[0] != '#'))
            {
                if (line == "separate")
                {
                    IsSeparate = true;
                    continue;
                }
                if (line == "constructors")
                {
                    HasConstructors = true;
                    continue;
                }
                if (line == "archive")
                {
                    IsArchive = true;
                    continue;
                }
                string[] words = line.Split(' ', 2, StringSplitOptions.RemoveEmptyEntries | StringSplitOptions.TrimEntries);
                Add(words[0], words.Length == 2 ? words[1] : throw new BuildException($"This line of {_path} has only one word: {line}"));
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
                    ExcludedFiles.Add(GetFile(value));
                    break;
                case "source":
                    string[] words = value.Split(' ', 2, StringSplitOptions.RemoveEmptyEntries | StringSplitOptions.TrimEntries);
                    SourceFiles[GetFile(words[0])] = words.Length == 2 ? $" {words[1]}" : "";
                    break;
                case "include":
                    CompilerOptions += GetIncludeOption(GetDirectory(value));
                    break;
                case "define":
                    CompilerOptions += $" \"-D{value.Replace("\"", "\\\"")}\"";
                    break;
                case "option":
                    LastOptions += $" {value}";
                    break;
                case "cpp-option":
                    LastCppOptions += $" {value}";
                    break;
                case "output":
                    OutputDirectory = value;
                    break;
                case "archive":
                    IsArchive = true;
                    ArchivePath = value;
                    break;
                case "copy":
                case "copy-headers":
                    string[] paths = value.Split(' ', 2, StringSplitOptions.RemoveEmptyEntries | StringSplitOptions.TrimEntries);
                    string source = Path.Combine(_baseDirectory, GetRelativePath(paths[0]));
                    CopiedDirectories.Add(new CopiedDirectory(File.Exists(source) ? source : Path.Combine(_baseDirectory, GetDirectory(paths[0])),
                        paths.Length == 2 ? paths[1] : throw new BuildException($"{_path} does not say where to copy {value}"), keyword == "copy-headers"));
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
                case "user-cpp-option":
                    UserCppOptions += $" {value}";
                    break;
                case "user-sources":
                    UserSourceDirectories.Add(GetSourceDirectory(value));
                    break;
                case "uses":
                    UsedLibraries.Add(value);
                    break;
                default:
                    throw new BuildException($"{_path} has a line that starts with {keyword}, which means nothing.");
            }
        }

        /// <summary>With the full path: applications are compiled in another directory.</summary>
        private string GetIncludeOption(string directory)
        {
            return $" -I\"{Path.Combine(_baseDirectory, directory)}\"";
        }

        private SourceDirectory GetSourceDirectory(string value)
        {
            string[] words = value.Split(' ', 2, StringSplitOptions.RemoveEmptyEntries | StringSplitOptions.TrimEntries);
            return new SourceDirectory(GetDirectory(words[0]), words.Length == 2 ? $" {words[1]}" : "");
        }

        private string GetDirectory(string name)
        {
            string directory = GetRelativePath(name);
            return Directory.Exists(Path.Combine(_baseDirectory, directory)) ? directory
                : throw new BuildException($"{_path} has a directory that does not exist: {name}");
        }

        private string GetFile(string name)
        {
            string file = GetRelativePath(name);
            return File.Exists(Path.Combine(_baseDirectory, file)) ? file
                : throw new BuildException($"{_path} has a file that does not exist: {name}");
        }

        /// <summary>From the base directory. An application can also use files of a library, with ..\ at the start.</summary>
        private string GetRelativePath(string name)
        {
            return Path.GetRelativePath(_baseDirectory, Path.GetFullPath(Path.Combine(_baseDirectory, _name, name)));
        }
    }

    /// <param name="Path">From Source\Common, or from Source\Apps.</param>
    /// <param name="Options">For the compiler, only for the files in it. Starts with a space, unless there are none.</param>
    internal sealed record SourceDirectory(string Path, string Options = "");

    /// <param name="Source">The full path. It can also be a file.</param>
    /// <param name="Target">From FileSystem.</param>
    /// <param name="HeadersOnly">Only the headers, and not those of the directories in it.</param>
    internal sealed record CopiedDirectory(string Source, string Target, bool HeadersOnly);
}
