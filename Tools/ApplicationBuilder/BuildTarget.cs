namespace ApplicationBuilder
{
    /// <summary>An application to build, or the kernel.</summary>
    internal sealed class BuildTarget
    {
        /// <summary>Like C:\TediOS\Source\Apps\Notepad.</summary>
        public required string Directory { get; init; }

        /// <summary>Like Notepad: the name of its file without the extension.</summary>
        public required string Name { get; init; }

        /// <summary>The directories in Common that it uses besides the application library, like Forms.</summary>
        public required string[] Libraries { get; init; }

        public bool IsKernel => Name.Equals("Kernel", StringComparison.OrdinalIgnoreCase);

        public string SourceDirectory => Path.Combine(Directory, "Source");

        /// <summary>From Application.txt: where it goes, from FileSystem.</summary>
        public string OutputDirectory { get; set; } = "Apps";

        /// <summary>The objects to link, in this order.</summary>
        public List<string> Objects { get; } = [];

        /// <summary>From a line like: "C:\TediOS\Source\Apps\Notepad\" Notepad Forms Imaging</summary>
        public static BuildTarget Parse(string line)
        {
            int quote = line.LastIndexOf('"');
            string[] words = line[(quote + 1)..].Split(' ', StringSplitOptions.RemoveEmptyEntries);
            if (quote < 2 || line[0] != '"' || words.Length == 0)
            {
                throw new BuildException($"This is not an application: {line}");
            }
            return new BuildTarget
            {
                Directory = Path.TrimEndingDirectorySeparator(line[1..quote]),
                Name = words[0],
                Libraries = words[1..]
            };
        }
    }
}
