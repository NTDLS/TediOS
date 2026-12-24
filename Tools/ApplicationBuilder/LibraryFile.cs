namespace ApplicationBuilder
{
    /// <summary>
    /// Library.txt in the directory of a library, for code from others that is in several directories, like mbedTLS. A library
    /// without it only has the sources of its own directory. Each line is one of these, with a path from the directory of the library:
    ///     sources Original\library       Compiles the sources in that directory too.
    ///     include Original\include       Where #include looks, in this order.
    ///     define NAME=value              A macro.
    /// An empty line and a line that starts with # are nothing.
    /// </summary>
    internal sealed class LibraryFile
    {
        private const string FileName = "Library.txt";

        /// <summary>From Source\Common, like Tls\Original\library.</summary>
        public List<string> SourceDirectories { get; } = [];

        /// <summary>Starts with a space, unless there are none.</summary>
        public string CompilerOptions { get; } = "";

        /// <param name="commonDirectory">Source\Common, where the compiler runs.</param>
        /// <param name="library">The name of the directory of the library.</param>
        public LibraryFile(string commonDirectory, string library)
        {
            string path = Path.Combine(commonDirectory, library, FileName);
            if (!File.Exists(path))
            {
                return;
            }
            foreach (string line in File.ReadLines(path).Select(line => line.Trim()).Where(line => line.Length > 0 && line[0] != '#'))
            {
                string[] words = line.Split(' ', 2, StringSplitOptions.RemoveEmptyEntries | StringSplitOptions.TrimEntries);
                string value = words.Length == 2 ? words[1] : throw new BuildException($"This line of {path} has only one word: {line}");
                switch (words[0])
                {
                    case "sources":
                        SourceDirectories.Add(GetDirectory(commonDirectory, library, value));
                        break;
                    case "include":
                        CompilerOptions += $" -I\"{GetDirectory(commonDirectory, library, value)}\"";
                        break;
                    case "define":
                        CompilerOptions += $" \"-D{value.Replace("\"", "\\\"")}\"";
                        break;
                    default:
                        throw new BuildException($"This line of {path} starts with something else than sources, include or define: {line}");
                }
            }
        }

        private static string GetDirectory(string commonDirectory, string library, string name)
        {
            string directory = Path.Combine(library, name);
            return Directory.Exists(Path.Combine(commonDirectory, directory)) ? directory
                : throw new BuildException($"{FileName} of {library} has a directory that does not exist: {name}");
        }
    }
}
