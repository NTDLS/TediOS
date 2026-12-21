namespace ImageBuilder
{
    /// <summary>A file or directory on the image.</summary>
    internal abstract class ImageItem
    {
        /// <summary>In lower case: to find and sort items, and to see that two are not the same.</summary>
        public required string Name { get; init; }

        /// <summary>As it is on the disk of this PC: the name that the CD and the USB stick show.</summary>
        public required string DisplayName { get; init; }

        /// <summary>From the root of the image, in lower case, like "apps\shell.bxe". Empty for the root.</summary>
        public required string Path { get; init; }

        /// <summary>Where it starts on the image: a sector of the CD, or a block of the USB stick.</summary>
        public int Start { get; set; }
    }

    internal sealed class ImageFile : ImageItem
    {
        public required byte[] Data { get; init; }
    }

    internal sealed class ImageDirectory : ImageItem
    {
        /// <summary>Null for the root.</summary>
        public ImageDirectory? Parent { get; init; }

        /// <summary>The directories on this PC with the contents.</summary>
        public List<string> Sources { get; } = [];

        /// <summary>Sorted by name.</summary>
        public List<ImageItem> Items { get; } = [];

        /// <summary>The place in the list of all directories, the root is 1.</summary>
        public int Number { get; set; }

        /// <summary>The size of the list of its items on the image, in bytes.</summary>
        public int Size { get; set; }
    }
}
