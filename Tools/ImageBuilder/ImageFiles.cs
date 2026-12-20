using System.Text.RegularExpressions;

namespace ImageBuilder
{
    /// <summary>Everything that belongs on an image.</summary>
    internal sealed partial class ImageFiles
    {
        public const string KernelPath = @"kernel.bin";
        public const string ShellPath = @"apps\shell.bxe";
        private const int MaxNameLength = 30;

        /// <summary>The root comes first. The others are by depth, then by name, like the CD needs them.</summary>
        public List<ImageFolder> Folders { get; } = [];

        public ImageFolder Root => Folders[0];

        /// <summary>The files of all directories, in the order of the directories.</summary>
        public IEnumerable<ImageFile> Files => Folders.SelectMany(folder => folder.Items).OfType<ImageFile>();

        /// <summary>Reads all files. The contents of the directories are combined into the root of the image.</summary>
        public ImageFiles(IEnumerable<string> sourceFolders)
        {
            var root = new ImageFolder { Name = "", DisplayName = "", Path = "", Number = 1 };
            root.Sources.AddRange(sourceFolders);
            Folders.Add(root);

            //The list grows while this reads the directories.
            for (int index = 0; index < Folders.Count; index++)
            {
                ReadFolder(Folders[index]);
                foreach (var folder in Folders[index].Items.OfType<ImageFolder>())
                {
                    Folders.Add(folder);
                    folder.Number = Folders.Count;
                }
            }
        }

        /// <summary>Finds a file by its path, like "apps\shell.bxe".</summary>
        public ImageFile GetFile(string path)
        {
            return Files.FirstOrDefault(file => file.Path == path)
                ?? throw new ImageException($"The boot loader needs {path}, which is not there.");
        }

        private static void ReadFolder(ImageFolder folder)
        {
            var items = new SortedDictionary<string, ImageItem>(StringComparer.Ordinal);
            foreach (string source in folder.Sources)
            {
                foreach (var info in new DirectoryInfo(source).GetFileSystemInfos())
                {
                    string name = info.Name.ToLowerInvariant();
                    string path = folder.Parent == null ? name : $@"{folder.Path}\{name}";
                    bool isFolder = info is DirectoryInfo;
                    CheckName(name, path, isFolder);

                    if (items.TryGetValue(name, out var existing))
                    {
                        //The same directory in two places becomes one directory.
                        if (!isFolder || existing is not ImageFolder same)
                        {
                            throw new ImageException($"There are two files with this name: {path}");
                        }
                        same.Sources.Add(info.FullName);
                    }
                    else if (isFolder)
                    {
                        var added = new ImageFolder { Name = name, DisplayName = info.Name, Path = path, Parent = folder };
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
            folder.Items.AddRange(items.Values);
        }

        /// <summary>ISO 9660 level 2: up to 30 characters, a dot counted, of letters, digits and "_".</summary>
        private static void CheckName(string name, string path, bool isFolder)
        {
            var pattern = isFolder ? FolderName() : FileName();
            if (name.Length > MaxNameLength || !pattern.IsMatch(name))
            {
                throw new ImageException($"The name is not valid on the CD: {path}");
            }
        }

        [GeneratedRegex(@"^[a-z0-9_]+\z")]
        private static partial Regex FolderName();

        [GeneratedRegex(@"^[a-z0-9_]+(\.[a-z0-9_]+)?\z")]
        private static partial Regex FileName();
    }
}
