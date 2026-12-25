using System.Buffers.Binary;
using System.Text;

namespace ImageBuilder
{
    /// <summary>
    /// Creates a bootable CD: ISO 9660 with an El Torito boot record, which has an entry for a BIOS and one for UEFI (see FatImage). File names can have more characters than ISO 9660 allows (see ImageFiles),
    /// and have the case that they have on this PC, which TediOS also displays: "AppData\Desktop\Menu\Games" is not shown in lower case. The standard asks for
    /// upper case, but the CD driver of TediOS ignores the case. The directories are still sorted by the name in lower case.
    /// </summary>
    internal sealed class CdImage
    {
        private const int SectorSize = 2048;
        private const string VolumeName = "TEDIOS";
        private const string BootFilePath = @"boot\cdboot.bin";
        private const string EfiLoaderPath = @"boot\bootx64.efi";

        //Sectors 0 - 15 are not used.
        private const int VolumeSector = 16;
        private const int BootRecordSector = 17;
        private const int EndSector = 18;
        private const int CatalogSector = 19;
        private const int LittleTableSector = 20;       //The other table comes after it, and then the directories.

        private readonly ImageFiles _files;
        private readonly ImageFile _bootFile;
        private readonly int _bigTableSector;
        private readonly byte[] _efi;
        private readonly int _efiSector;                //After all files, it is not one of them.
        private readonly int _sectorCount;
        private readonly byte[] _image;

        public static void Create(string imagePath, string[] sourceDirectories)
        {
            var cd = new CdImage(new ImageFiles(sourceDirectories, true));
            cd.WriteFiles();
            int tableSize = cd.WritePathTables();
            cd.WriteVolume(tableSize);
            cd.WriteBootRecord();
            cd.WriteBootInformation();

            try
            {
                File.WriteAllBytes(imagePath, cd._image);
            }
            catch (IOException ex)
            {
                throw new ImageException($"{ex.Message} Close Bochs first if it is running.");
            }
        }

        private CdImage(ImageFiles files)
        {
            _files = files;
            _bootFile = files.GetFile(BootFilePath);
            ImageFile[] loaded = [files.GetFile(ImageFiles.KernelPath), .. ImageFiles.BootFilePaths.Select(files.GetFile)];
            _efi = FatImage.CreateForCd(files.GetFile(EfiLoaderPath).Data, loaded);
            _bigTableSector = LittleTableSector + GetSectorCount(GetPathTable(false).Count);
            _efiSector = PlaceFiles();
            _sectorCount = _efiSector + GetSectorCount(_efi.Length);
            _image = new byte[_sectorCount * SectorSize];
            BootLoader.SetFiles(_bootFile, SectorSize, loaded[0], loaded[1..]);
        }

        /// <summary>Gives every directory and then every file its sectors. Returns the next free one.</summary>
        private int PlaceFiles()
        {
            int next = _bigTableSector + (_bigTableSector - LittleTableSector);
            foreach (var directory in _files.Directories)
            {
                //What is in it does not matter yet, only how large it is.
                directory.Size = GetDirectoryData(directory).Length;
                directory.Start = next;
                next += GetSectorCount(directory.Size);
            }
            foreach (var file in _files.Files)
            {
                file.Start = next;
                next += GetSectorCount(file.Data.Length);
            }
            return next;
        }

        private void WriteFiles()
        {
            foreach (var file in _files.Files)
            {
                file.Data.CopyTo(GetSector(file.Start));
            }
            foreach (var directory in _files.Directories)
            {
                GetDirectoryData(directory).CopyTo(GetSector(directory.Start));
            }
            _efi.CopyTo(GetSector(_efiSector));
        }

        /// <summary>The list of all directories, once in each byte order. Returns the size of one.</summary>
        private int WritePathTables()
        {
            var little = GetPathTable(false);
            little.CopyTo(_image, LittleTableSector * SectorSize);
            GetPathTable(true).CopyTo(_image, _bigTableSector * SectorSize);
            return little.Count;
        }

        /// <summary>Its size does not depend on where the directories are.</summary>
        private List<byte> GetPathTable(bool bigEndian)
        {
            var table = new List<byte>();
            byte[] sector = new byte[4];
            byte[] parent = new byte[2];
            foreach (var directory in _files.Directories)
            {
                short parentNumber = (short)(directory.Parent ?? directory).Number;
                byte[] name = directory.Parent == null ? [0] : Encoding.ASCII.GetBytes(directory.DisplayName);
                byte[] padding = name.Length % 2 != 0 ? [0] : [];

                if (bigEndian)
                {
                    BinaryPrimitives.WriteInt32BigEndian(sector, directory.Start);
                    BinaryPrimitives.WriteInt16BigEndian(parent, parentNumber);
                }
                else
                {
                    BinaryPrimitives.WriteInt32LittleEndian(sector, directory.Start);
                    BinaryPrimitives.WriteInt16LittleEndian(parent, parentNumber);
                }
                table.AddRange([(byte)name.Length, 0, .. sector, .. parent, .. name, .. padding]);
            }
            return table;
        }

        /// <summary>The primary volume descriptor, and the end of the descriptors.</summary>
        private void WriteVolume(int tableSize)
        {
            var volume = GetSector(VolumeSector);
            WriteDescriptor(volume, 1);
            WriteText(volume[8..], "", 32);
            WriteText(volume[40..], VolumeName, 32);
            WriteBoth32(volume[80..], _sectorCount);
            WriteBoth16(volume[120..], 1);
            WriteBoth16(volume[124..], 1);
            WriteBoth16(volume[128..], SectorSize);
            WriteBoth32(volume[132..], tableSize);
            BinaryPrimitives.WriteInt32LittleEndian(volume[140..], LittleTableSector);
            BinaryPrimitives.WriteInt32BigEndian(volume[148..], _bigTableSector);
            GetRecord([0], _files.Root.Start, _files.Root.Size, true).CopyTo(volume[156..]);
            WriteText(volume[190..], "", 623);                  //Publisher, copyright and so on.
            for (int date = 0; date < 4; date++)
            {
                volume.Slice(813 + date * 17, 16).Fill((byte)'0');      //Not set.
            }
            volume[881] = 1;

            WriteDescriptor(GetSector(EndSector), 255);
        }

        /// <summary>The boot record, which points to the boot catalog, which points to the boot file and the partition for UEFI.</summary>
        private void WriteBootRecord()
        {
            var record = GetSector(BootRecordSector);
            WriteDescriptor(record, 0);
            WriteText(record[7..], "EL TORITO SPECIFICATION", 23);
            BinaryPrimitives.WriteInt32LittleEndian(record[71..], CatalogSector);

            //The words of the first entry must add up to 0.
            var catalog = GetSector(CatalogSector);
            catalog[0] = 1;
            new byte[] { 0xAA, 0x55, 0x55, 0xAA }.CopyTo(catalog[28..]);
            catalog[32] = 0x88;                                             //Bootable, without pretending to be another disk.
            BinaryPrimitives.WriteInt16LittleEndian(catalog[38..], 4);      //Load 4 * 512 bytes.
            BinaryPrimitives.WriteInt32LittleEndian(catalog[40..], _bootFile.Start);

            //The last section, with one entry, for UEFI.
            int sectors = _efi.Length / 512;
            catalog[64] = 0x91;
            catalog[65] = 0xEF;
            BinaryPrimitives.WriteInt16LittleEndian(catalog[66..], 1);
            catalog[96] = 0x88;
            BinaryPrimitives.WriteUInt16LittleEndian(catalog[102..], (ushort)sectors);
            BinaryPrimitives.WriteInt32LittleEndian(catalog[104..], _efiSector);
        }

        /// <summary>The boot information table in the boot file, see CDBoot.asm.</summary>
        private void WriteBootInformation()
        {
            byte[] data = _bootFile.Data;
            byte[] word = new byte[4];
            uint checksum = 0;
            for (int offset = 64; offset < data.Length; offset += 4)
            {
                Array.Clear(word);
                data.AsSpan(offset, Math.Min(4, data.Length - offset)).CopyTo(word);
                checksum += BinaryPrimitives.ReadUInt32LittleEndian(word);
            }

            var table = GetSector(_bootFile.Start)[8..];
            BinaryPrimitives.WriteInt32LittleEndian(table, VolumeSector);
            BinaryPrimitives.WriteInt32LittleEndian(table[4..], _bootFile.Start);
            BinaryPrimitives.WriteInt32LittleEndian(table[8..], data.Length);
            BinaryPrimitives.WriteUInt32LittleEndian(table[12..], checksum);
        }

        /// <summary>The entries of a directory, in whole sectors. An entry must not cross the end of a sector.</summary>
        private static byte[] GetDirectoryData(ImageDirectory directory)
        {
            //A name of 0 is the directory itself, and 1 the directory that contains it.
            var parent = directory.Parent ?? directory;
            var data = new List<byte>();
            data.AddRange(GetRecord([0], directory.Start, directory.Size, true));
            data.AddRange(GetRecord([1], parent.Start, parent.Size, true));

            foreach (var item in directory.Items)
            {
                byte[] record = GetRecord(item);
                int left = SectorSize - data.Count % SectorSize;
                if (record.Length > left)
                {
                    data.AddRange(new byte[left]);
                }
                data.AddRange(record);
            }

            byte[] sectors = new byte[GetSectorCount(data.Count) * SectorSize];
            data.CopyTo(sectors);
            return sectors;
        }

        private static byte[] GetRecord(ImageItem item)
        {
            if (item is ImageDirectory directory)
            {
                return GetRecord(Encoding.ASCII.GetBytes(directory.DisplayName), directory.Start, directory.Size, true);
            }

            //The standard wants a dot and a version in every file name.
            var file = (ImageFile)item;
            string name = file.DisplayName.Contains('.') ? $"{file.DisplayName};1" : $"{file.DisplayName}.;1";
            return GetRecord(Encoding.ASCII.GetBytes(name), file.Start, file.Data.Length, false);
        }

        /// <summary>An entry in a directory.</summary>
        private static byte[] GetRecord(byte[] name, int sector, int size, bool isDirectory)
        {
            int length = 33 + name.Length;
            byte[] record = new byte[length + length % 2];
            record[0] = (byte)record.Length;
            WriteBoth32(record.AsSpan(2), sector);
            WriteBoth32(record.AsSpan(10), size);
            new byte[] { 100, 1, 1 }.CopyTo(record, 18);        //The date: 2000-01-01.
            record[25] = (byte)(isDirectory ? 2 : 0);
            WriteBoth16(record.AsSpan(28), 1);
            record[32] = (byte)name.Length;
            name.CopyTo(record, 33);
            return record;
        }

        private Span<byte> GetSector(int sector)
        {
            return _image.AsSpan(sector * SectorSize);
        }

        private static int GetSectorCount(int bytes)
        {
            return (bytes + SectorSize - 1) / SectorSize;
        }

        private static void WriteDescriptor(Span<byte> sector, byte type)
        {
            sector[0] = type;
            WriteText(sector[1..], "CD001", 5);
            sector[6] = 1;
        }

        /// <summary>Text with spaces up to a fixed length.</summary>
        private static void WriteText(Span<byte> target, string text, int length)
        {
            Encoding.ASCII.GetBytes(text.PadRight(length), target);
        }

        //ISO 9660 stores most numbers twice, once in each byte order.

        private static void WriteBoth16(Span<byte> target, short value)
        {
            BinaryPrimitives.WriteInt16LittleEndian(target, value);
            BinaryPrimitives.WriteInt16BigEndian(target[2..], value);
        }

        private static void WriteBoth32(Span<byte> target, int value)
        {
            BinaryPrimitives.WriteInt32LittleEndian(target, value);
            BinaryPrimitives.WriteInt32BigEndian(target[4..], value);
        }
    }
}
