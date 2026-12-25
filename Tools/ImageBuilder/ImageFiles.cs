using System.Text.RegularExpressions;

namespace ImageBuilder
{
    /// <summary>Everything that belongs on an image.</summary>
    internal sealed partial class ImageFiles
    {
        public const string KernelPath = @"kernel.bin";

        /// <summary>What the boot loader puts on disk X:, the same as in Loader.asm: the shell, and the library that it uses.</summary>
        public static readonly string[] BootFilePaths = [@"apps\shell.bxe", @"system\libraries\tedios.bxl"];

        private const int MaxCdNameLength = 95;     //FILE_MAX_NAME in TediOS.

        private readonly bool _forCd;

        /// <summary>The root comes first. The others are by depth, then by name, like the CD needs them.</summary>
        public List<ImageDirectory> Directories { get; } = [];

        public ImageDirectory Root => Directories[0];

        /// <summary>The files of all directories, in the order of the directories.</summary>
        public IEnumerable<ImageFile> Files => Directories.SelectMany(directory => directory.Items).OfType<ImageFile>();

        /// <summary>
        /// Reads all files. The contents of the directories are combined into the root of the image. A USB stick can have every
        /// name that the Simple File System allows, like with spaces, but only ASCII: TediOS has no other characters. UsbImage checks the
        /// length. A CD allows fewer names, and what has another one is left out with a warning.
        /// </summary>
        public ImageFiles(IEnumerable<string> sourceDirectories, bool forCd)
        {
            _forCd = forCd;
            var root = new ImageDirectory { Name = "", DisplayName = "", Path = "", Number = 1 };
            root.Sources.AddRange(sourceDirectories);
            Directories.Add(root);

            //The list grows while this reads the directories.
            for (int index = 0; index < Directories.Count; index++)
            {
                ReadDirectory(Directories[index]);
                foreach (var directory in Directories[index].Items.OfType<ImageDirectory>())
                {
                    Directories.Add(directory);
                    directory.Number = Directories.Count;
                }
            }
        }

        /// <summary>Finds a file by its path, like "apps\shell.bxe".</summary>
        public ImageFile GetFile(string path)
        {
            return Files.FirstOrDefault(file => file.Path == path)
                ?? throw new ImageException($"The boot loader needs {path}, which is not there.");
        }

        private void ReadDirectory(ImageDirectory directory)
        {
            var items = new SortedDictionary<string, ImageItem>(StringComparer.Ordinal);
            foreach (string source in directory.Sources)
            {
                foreach (var info in new DirectoryInfo(source).GetFileSystemInfos())
                {
                    string name = info.Name.ToLowerInvariant();
                    string path = directory.Parent == null ? name : $@"{directory.Path}\{name}";
                    bool isDirectory = info is DirectoryInfo;
                    if (_forCd && !IsCdName(name))
                    {
                        string what = isDirectory ? "directory and everything in it" : "file";
                        Console.WriteLine($"  Warning: the CD does not have this {what}, the name is not valid on it: {path}");
                        continue;
                    }
                    if (!_forCd && !UsbName().IsMatch(name))
                    {
                        throw new ImageException($"The name is not valid on the USB stick, it has characters that are not ASCII: {path}");
                    }

                    if (items.TryGetValue(name, out var existing))
                    {
                        //The same directory in two places becomes one directory.
                        if (!isDirectory || existing is not ImageDirectory same)
                        {
                            throw new ImageException($"There are two files with this name: {path}");
                        }
                        same.Sources.Add(info.FullName);
                    }
                    else if (isDirectory)
                    {
                        var added = new ImageDirectory { Name = name, DisplayName = info.Name, Path = path, Parent = directory };
                        added.Sources.Add(info.FullName);
                        items.Add(name, added);
                    }
                    else
                    {
                        byte[] data = File.ReadAllBytes(info.FullName);
                        items.Add(name, new ImageFile { Name = name, DisplayName = info.Name, Path = path, Data = data });
                    }
                }
            }
            directory.Items.AddRange(items.Values);
        }

        /// <summary>Letters, digits, "_", "-", "+" and dots. ISO 9660 has none of the last three and only 30 characters, but the CD driver of TediOS and other systems read them.</summary>
        private static bool IsCdName(string name)
        {
            return name.Length <= MaxCdNameLength && CdName().IsMatch(name);
        }

        /// <summary>Windows does not allow the others that are not valid, like ":".</summary>
        [GeneratedRegex(@"^[ -~]+\z")]
        private static partial Regex UsbName();

        [GeneratedRegex(@"^[a-z0-9_+.-]+\z")]
        private static partial Regex CdName();
    }
}
