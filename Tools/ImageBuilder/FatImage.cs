using System.Buffers.Binary;
using System.Text;

namespace ImageBuilder
{
    /// <summary>
    /// Creates what UEFI starts from: a small FAT16 partition with the loader for it as \EFI\BOOT\BOOTX64.EFI (EfiLoader.cpp). UEFI can
    /// read no other file system. On a disk it is after the Simple File System, where that has left room for it. A CD has one with also the files
    /// that the loader needs, in the directory TEDIOS: the loader does not know ISO 9660.
    /// </summary>
    internal sealed class FatImage
    {
        /// <summary>SFS_EFI_SECTORS, the size on a disk. Much smaller would be FAT12, which some firmware can not read.</summary>
        public const int DiskSectors = 8192;

        /// <summary>SFS_EFI_MIN_DISK: a smaller disk does not get the partition.</summary>
        public const int MinDiskSectors = 32768;

        /// <summary>Where the part for a disk is on the images, for install.</summary>
        public const string FilePath = @"boot\efiboot.bin";

        private const int SectorSize = 512;
        private const int EntrySize = 32;
        private const int ReservedSectors = 1;
        private const int FatCount = 2;
        private const int RootEntries = 512;
        private const int RootSectors = RootEntries * EntrySize / SectorSize;
        private const int MinClusters = 4085;           //With less it would be FAT12.
        private const int MaxClusters = 65524;
        private const ushort LastCluster = 0xFFFF;
        private const byte AttributeDirectory = 0x10;
        private const byte AttributeArchive = 0x20;

        private readonly int _fatSectors;
        private readonly byte[] _image;
        private int _nextCluster = 2;                   //The first two numbers mean something else.

        /// <summary>The partition of a disk, up to the last sector that is in use. The rest of it is free, so it does not matter what is there.</summary>
        public static byte[] CreateForDisk(byte[] loader)
        {
            var fat = new FatImage(DiskSectors);
            fat.WriteLoader(loader);
            return fat._image.AsSpan(0, fat.GetClusterOffset(fat._nextCluster)).ToArray();
        }

        /// <summary>All of the partition for a CD, with the files for the loader.</summary>
        public static byte[] CreateForCd(byte[] loader, IEnumerable<ImageFile> files)
        {
            int needed = DivideUp(loader.Length, SectorSize) + files.Sum(file => DivideUp(file.Data.Length, SectorSize));
            var fat = new FatImage(Math.Max(DiskSectors, needed + needed / 64 + 256));       //With room for the tables.
            fat.WriteLoader(loader);
            fat.WriteDirectory("TEDIOS", [.. files.Select(file => (Path.GetFileName(file.Path.Replace('\\', '/')), file.Data))]);
            return fat._image;
        }

        /// <summary>One sector per cluster.</summary>
        private FatImage(int sectors)
        {
            _fatSectors = DivideUp((sectors + 2) * sizeof(ushort), SectorSize);
            int clusters = sectors - ReservedSectors - FatCount * _fatSectors - RootSectors;
            if (clusters is < MinClusters or > MaxClusters)
            {
                throw new ImageException("The files do not fit on the partition for UEFI.");
            }
            _image = new byte[sectors * SectorSize];

            var boot = _image.AsSpan(0, SectorSize);
            new byte[] { 0xEB, 0x3C, 0x90 }.CopyTo(boot);
            Encoding.ASCII.GetBytes("TEDIOS  ", boot[3..]);
            BinaryPrimitives.WriteUInt16LittleEndian(boot[11..], SectorSize);
            boot[13] = 1;                               //Sectors per cluster.
            BinaryPrimitives.WriteUInt16LittleEndian(boot[14..], ReservedSectors);
            boot[16] = FatCount;
            BinaryPrimitives.WriteUInt16LittleEndian(boot[17..], RootEntries);
            if (sectors <= ushort.MaxValue)
            {
                BinaryPrimitives.WriteUInt16LittleEndian(boot[19..], (ushort)sectors);
            }
            else
            {
                BinaryPrimitives.WriteInt32LittleEndian(boot[32..], sectors);
            }
            boot[21] = 0xF8;                            //A hard disk.
            BinaryPrimitives.WriteUInt16LittleEndian(boot[22..], (ushort)_fatSectors);
            BinaryPrimitives.WriteUInt16LittleEndian(boot[24..], 63);
            BinaryPrimitives.WriteUInt16LittleEndian(boot[26..], 255);
            boot[36] = 0x80;
            boot[38] = 0x29;                            //There are a number, a label and the type.
            BinaryPrimitives.WriteUInt32LittleEndian(boot[39..], 0x54454449);
            Encoding.ASCII.GetBytes("TEDIOS EFI FAT16   ", boot[43..]);
            new byte[] { 0xEB, 0xFE }.CopyTo(boot[62..]);      //A BIOS does not start this. If one did, it would stop here.
            boot[510] = 0x55;
            boot[511] = 0xAA;

            SetNext(0, 0xFFF8);
            SetNext(1, LastCluster);
        }

        private void WriteLoader(byte[] loader)
        {
            int parent = AddDirectory(_image.AsSpan(GetRootOffset()), "EFI", 0);
            int directory = AddDirectory(_image.AsSpan(GetClusterOffset(parent) + 2 * EntrySize), "BOOT", parent);
            WriteFile(_image.AsSpan(GetClusterOffset(directory) + 2 * EntrySize), "BOOTX64.EFI", loader);
        }

        /// <summary>A second directory in the root, after EFI. Its files must fit in one sector of entries.</summary>
        private void WriteDirectory(string name, (string Name, byte[] Data)[] files)
        {
            int directory = AddDirectory(_image.AsSpan(GetRootOffset() + EntrySize), name, 0);
            int offset = GetClusterOffset(directory) + 2 * EntrySize;
            foreach (var (fileName, data) in files)
            {
                WriteFile(_image.AsSpan(offset, EntrySize), fileName.ToUpperInvariant(), data);
                offset += EntrySize;
            }
        }

        /// <summary>Makes an empty directory. Returns its cluster.</summary>
        private int AddDirectory(Span<byte> entry, string name, int parent)
        {
            int cluster = UseClusters(1);
            WriteEntry(entry, name, AttributeDirectory, cluster, 0);
            int offset = GetClusterOffset(cluster);
            WriteEntry(_image.AsSpan(offset), ".", AttributeDirectory, cluster, 0);
            WriteEntry(_image.AsSpan(offset + EntrySize), "..", AttributeDirectory, parent, 0);
            return cluster;
        }

        private void WriteFile(Span<byte> entry, string name, byte[] data)
        {
            int cluster = UseClusters(DivideUp(data.Length, SectorSize));
            WriteEntry(entry, name, AttributeArchive, cluster, data.Length);
            data.CopyTo(_image, GetClusterOffset(cluster));
        }

        private static void WriteEntry(Span<byte> entry, string name, byte attributes, int cluster, int size)
        {
            string[] parts = name[0] == '.' ? [name, ""] : [.. name.Split('.'), ""];
            if (parts[0].Length > 8 || parts[1].Length > 3)
            {
                throw new ImageException($"The name is too long for the partition for UEFI: {name}");
            }
            Encoding.ASCII.GetBytes(parts[0].PadRight(8) + parts[1].PadRight(3), entry);
            entry[11] = attributes;
            const ushort Date = (2000 - 1980) << 9 | 1 << 5 | 1;
            BinaryPrimitives.WriteUInt16LittleEndian(entry[16..], Date);        //Created, read and changed.
            BinaryPrimitives.WriteUInt16LittleEndian(entry[18..], Date);
            BinaryPrimitives.WriteUInt16LittleEndian(entry[24..], Date);
            BinaryPrimitives.WriteUInt16LittleEndian(entry[26..], (ushort)cluster);
            BinaryPrimitives.WriteInt32LittleEndian(entry[28..], size);
        }

        /// <summary>Chains the next free clusters together. Returns the first one.</summary>
        private int UseClusters(int count)
        {
            int first = _nextCluster;
            if (count < 1 || GetClusterOffset(first + count) > _image.Length)
            {
                throw new ImageException("The files do not fit on the partition for UEFI.");
            }
            for (int cluster = first; cluster < first + count - 1; cluster++)
            {
                SetNext(cluster, (ushort)(cluster + 1));
            }
            SetNext(first + count - 1, LastCluster);
            _nextCluster = first + count;
            return first;
        }

        private void SetNext(int cluster, ushort next)
        {
            for (int fat = 0; fat < FatCount; fat++)
            {
                int offset = (ReservedSectors + fat * _fatSectors) * SectorSize + cluster * sizeof(ushort);
                BinaryPrimitives.WriteUInt16LittleEndian(_image.AsSpan(offset), next);
            }
        }

        private int GetRootOffset()
        {
            return (ReservedSectors + FatCount * _fatSectors) * SectorSize;
        }

        private int GetClusterOffset(int cluster)
        {
            return GetRootOffset() + (RootSectors + cluster - 2) * SectorSize;
        }

        private static int DivideUp(int value, int divisor)
        {
            return (value + divisor - 1) / divisor;
        }
    }
}
