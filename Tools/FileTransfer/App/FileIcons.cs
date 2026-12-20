using System.Runtime.InteropServices;

namespace FileTransfer
{
    /// <summary>The icons and type names that Windows displays for files, by their extension, and for disks and directories.</summary>
    internal sealed class FileIcons : IDisposable
    {
        private readonly Dictionary<string, (int Index, string TypeName)> _byExtension = new(StringComparer.OrdinalIgnoreCase);

        public FileIcons(Size size)
        {
            Images = new ImageList { ColorDepth = ColorDepth.Depth32Bit, ImageSize = size };
            Directory = AddStock(StockIconId.Folder);
            File = AddStock(StockIconId.DocumentNoAssociation);
            HardDisk = AddStock(StockIconId.DriveFixed);
            CD = AddStock(StockIconId.DriveCD);
            BootDisk = AddStock(StockIconId.DriveRemovable);
            Computer = AddStock(StockIconId.World);
        }

        public ImageList Images { get; }
        public int Directory { get; }
        public int File { get; }
        public int HardDisk { get; }
        public int CD { get; }
        public int BootDisk { get; }
        public int Computer { get; }

        private int AddStock(StockIconId id)
        {
            using var icon = SystemIcons.GetStockIcon(id, StockIconOptions.SmallIcon);
            Images.Images.Add(icon);
            return Images.Images.Count - 1;
        }

        public (int Index, string TypeName) ForFile(string name)
        {
            string extension = Path.GetExtension(name);
            if (_byExtension.TryGetValue(extension, out var known))
            {
                return known;
            }
            var info = new SHFILEINFO();
            uint flags = SHGFI_ICON | SHGFI_SMALLICON | SHGFI_USEFILEATTRIBUTES | SHGFI_TYPENAME;
            var result = (File, extension.Length > 1 ? extension[1..].ToUpperInvariant() + " File" : "File");
            if (SHGetFileInfo(extension.Length > 0 ? extension : "file", FILE_ATTRIBUTE_NORMAL, ref info, (uint)Marshal.SizeOf<SHFILEINFO>(), flags) != IntPtr.Zero)
            {
                if (info.hIcon != IntPtr.Zero)
                {
                    using (var icon = Icon.FromHandle(info.hIcon))
                    {
                        Images.Images.Add(icon);
                    }
                    DestroyIcon(info.hIcon);
                    result.Item1 = Images.Images.Count - 1;
                }
                if (!string.IsNullOrEmpty(info.szTypeName))
                {
                    result.Item2 = info.szTypeName;
                }
            }
            _byExtension[extension] = result;
            return result;
        }

        public void Dispose() => Images.Dispose();

        private const uint SHGFI_ICON = 0x100;
        private const uint SHGFI_SMALLICON = 0x1;
        private const uint SHGFI_USEFILEATTRIBUTES = 0x10;
        private const uint SHGFI_TYPENAME = 0x400;
        private const uint FILE_ATTRIBUTE_NORMAL = 0x80;

        [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
        private struct SHFILEINFO
        {
            public IntPtr hIcon;
            public int iIcon;
            public uint dwAttributes;
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 260)]
            public string szDisplayName;
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 80)]
            public string szTypeName;
        }

        [DllImport("shell32.dll", CharSet = CharSet.Unicode)]
        private static extern IntPtr SHGetFileInfo(string pszPath, uint dwFileAttributes, ref SHFILEINFO psfi, uint cbFileInfo, uint uFlags);

        [DllImport("user32.dll")]
        private static extern bool DestroyIcon(IntPtr hIcon);
    }
}
