using System.Buffers.Binary;
using System.Security.Cryptography;
using System.Text;

namespace ImageBuilder
{
    /// <summary>
    /// Creates a bootable USB stick: a disk with the Simple File System of TediOS, like a hard disk after "install" (see
    /// Documentation/Kernel/SFS-Format.md and Documentation/Kernel/Boot.md). The loader reads the file system, like on a hard disk. Once
    /// TediOS runs, it reads the stick with its own USB driver, like any other disk. Windows can not read it.
    /// PCs with UEFI start it from a small partition at the end, see FatImage.
    /// Every file and directory has the date 2000-01-01, and the UID of the disk comes from the contents of the files.
    /// </summary>
    internal sealed class UsbImage
    {
        private const int SectorSize = 512;
        private const int SectorsPerMegabyte = 2048;
        private const int ReservedSectors = 64;         //SFS_RESERVED_SECTORS: the superblock, then the loader.
        private const int MaxSectors = 8388607;         //SFS_MAX_SECTORS, just below 4 GB.
        private const int EntrySize = 128;              //INDEXENTRY.
        private const int NameSize = 96;                //Including the null.
        private const uint MapReserved = 0xFFFFFFFE;    //SFSMAP_RESERVED: the boot area and the map itself.
        private const uint MapEnd = 0xFFFFFFFF;         //SFSMAP_END: the last block of a file.
        private const int LoaderCodeSize = 404;         //The code in the first sector. The fields of the superblock follow it.
        private const string LoaderPath = @"boot\diskboot.bin";

        private readonly ImageFiles _files;
        private readonly int _megabytes;
        private readonly int _diskSectors;
        private readonly int _sectors;                  //Of the Simple File System, without the partition for UEFI.
        private readonly int _blockSize;
        private readonly int _totalBlocks;
        private readonly int _mapStart;
        private readonly int _rootBlock;
        private readonly uint[] _map;                   //For each block, the next one of the same file.
        private int _nextBlock;

        public static void Create(string imagePath, int megabytes, string[] sourceDirectories)
        {
            if (megabytes < 2)
            {
                throw new ImageException("The disk must be at least 2 MB.");
            }
            var files = new ImageFiles(sourceDirectories, false);
            files.GetFile(ImageFiles.KernelPath);
            foreach (string path in ImageFiles.BootFilePaths)
            {
                files.GetFile(path);
            }
            byte[] loader = files.GetFile(LoaderPath).Data;
            if (loader.Length < SectorSize || loader.Length > ReservedSectors * SectorSize || loader.Length % SectorSize != 0
                || loader[510] != 0x55 || loader[511] != 0xAA)
            {
                throw new ImageException("The boot loader is not valid.");
            }

            byte[] efi = files.GetFile(FatImage.FilePath).Data;
            if (efi.Length > FatImage.DiskSectors * SectorSize)
            {
                throw new ImageException("The partition for UEFI is too large.");
            }

            var usb = new UsbImage(files, megabytes);
            usb.PlaceFiles();
            using (var stream = new FileStream(imagePath, FileMode.Create, FileAccess.Write))
            {
                usb.Write(stream, loader, efi);
            }
            long used = (long)(usb._nextBlock - usb._rootBlock) * usb._blockSize / 1024;
            Console.WriteLine($"  {usb._megabytes} MB, blocks of {usb._blockSize} bytes, {used:N0} KB used.");
        }

        /// <summary>Chooses the layout, like BuildSuperBlock() in SimpleFileSystem.cpp.</summary>
        private UsbImage(ImageFiles files, int megabytes)
        {
            _files = files;
            _diskSectors = (int)Math.Min((long)megabytes * SectorsPerMegabyte, MaxSectors);
            _sectors = _diskSectors >= FatImage.MinDiskSectors ? _diskSectors - FatImage.DiskSectors : _diskSectors;
            _megabytes = _diskSectors / SectorsPerMegabyte;
            _blockSize = (_sectors / SectorsPerMegabyte) switch
            {
                > 3072 => 8192,
                > 100 => 4096,
                > 10 => 2048,
                _ => 1024
            };
            int sectorsPerBlock = _blockSize / SectorSize;
            _totalBlocks = _sectors / sectorsPerBlock;
            _mapStart = ReservedSectors / sectorsPerBlock;
            int mapBlocks = DivideUp(_totalBlocks * sizeof(uint), _blockSize);
            _rootBlock = _mapStart + mapBlocks;
            _nextBlock = _rootBlock;

            //As the formatter writes it. The end of the last map block can be past the end of the disk.
            _map = new uint[mapBlocks * _blockSize / sizeof(uint)];
            _map.AsSpan(0, _rootBlock).Fill(MapReserved);
            _map.AsSpan(_totalBlocks).Fill(MapReserved);
        }

        /// <summary>
        /// Gives everything its blocks, one after the other: each directory, then its files. The root comes first, so it gets the
        /// block that the superblock says. Empty files have no blocks.
        /// </summary>
        private void PlaceFiles()
        {
            foreach (var directory in _files.Directories)
            {
                int blocks = Math.Max(1, DivideUp(directory.Items.Count * EntrySize, _blockSize));
                directory.Size = blocks * _blockSize;
                directory.Start = UseBlocks(blocks);
                foreach (var file in directory.Items.OfType<ImageFile>())
                {
                    file.Start = UseBlocks(DivideUp(file.Data.Length, _blockSize));
                }
            }
        }

        /// <summary>Chains the next free blocks together in the map. Returns the first one.</summary>
        private int UseBlocks(int count)
        {
            if (count == 0)
            {
                return 0;
            }
            if (count > _totalBlocks - _nextBlock)
            {
                throw new ImageException($"The files do not fit on {_megabytes} MB, make the image larger.");
            }
            int first = _nextBlock;
            int last = first + count - 1;
            for (int block = first; block < last; block++)
            {
                _map[block] = (uint)(block + 1);
            }
            _map[last] = MapEnd;
            _nextBlock = last + 1;
            return first;
        }

        /// <summary>Everything that is not written stays zero.</summary>
        private void Write(FileStream stream, byte[] loader, byte[] efi)
        {
            stream.SetLength((long)_diskSectors * SectorSize);

            using var hash = IncrementalHash.CreateHash(HashAlgorithmName.SHA1);
            foreach (var directory in _files.Directories)
            {
                byte[] entries = new byte[directory.Size];
                int offset = 0;
                foreach (var item in directory.Items)
                {
                    WriteEntry(entries.AsSpan(offset, EntrySize), item);
                    offset += EntrySize;
                    if (item is ImageFile file)
                    {
                        WriteBlocks(stream, file.Start, file.Data);
                        hash.AppendData(Encoding.ASCII.GetBytes(file.Path));
                        hash.AppendData(file.Data);
                    }
                }
                WriteBlocks(stream, directory.Start, entries);
            }

            byte[] map = new byte[_map.Length * sizeof(uint)];
            Buffer.BlockCopy(_map, 0, map, 0, map.Length);
            WriteBlocks(stream, _mapStart, map);

            //The first sector of the loader is in the superblock, the rest comes after it.
            stream.Position = 0;
            stream.Write(GetSuperBlock(loader, hash.GetHashAndReset()));
            stream.Write(loader.AsSpan(SectorSize));

            if (_sectors < _diskSectors)
            {
                stream.Position = (long)_sectors * SectorSize;
                stream.Write(efi);
            }
        }

        private void WriteBlocks(FileStream stream, int block, byte[] data)
        {
            if (data.Length > 0)
            {
                stream.Position = (long)block * _blockSize;
                stream.Write(data);
            }
        }

        /// <summary>A directory entry, like INDEXENTRY.</summary>
        private static void WriteEntry(Span<byte> entry, ImageItem item)
        {
            if (item.DisplayName.Length >= NameSize)
            {
                throw new ImageException($"The name is too long: {item.Path}");
            }
            const short Used = 1;           //FILEATTRIB_USED.
            const short Directory = 2;         //FILEATTRIB_DIRECTORY.
            var file = item as ImageFile;
            Encoding.ASCII.GetBytes(item.DisplayName, entry);
            BinaryPrimitives.WriteInt16LittleEndian(entry[96..], (short)(file != null ? Used : Used | Directory));
            BinaryPrimitives.WriteInt32LittleEndian(entry[100..], item.Start);
            BinaryPrimitives.WriteInt64LittleEndian(entry[104..], file?.Data.Length ?? 0);
            WriteDate(entry[112..]);        //Created.
            WriteDate(entry[120..]);        //Modified.
        }

        /// <summary>2000-01-01 like SYSFILETIME: the year, then a byte each for month, day, hour, minute and second.</summary>
        private static void WriteDate(Span<byte> target)
        {
            BinaryPrimitives.WriteInt16LittleEndian(target, 2000);
            target[2] = 1;
            target[3] = 1;
        }

        /// <summary>The superblock, with the code of the first sector of the loader.</summary>
        private byte[] GetSuperBlock(byte[] loader, byte[] hash)
        {
            byte[] sector = new byte[SectorSize];
            loader.AsSpan(0, LoaderCodeSize).CopyTo(sector);

            var fields = sector.AsSpan(LoaderCodeSize);
            BinaryPrimitives.WriteInt32LittleEndian(fields, _rootBlock - _mapStart);        //The size of the map.
            BinaryPrimitives.WriteInt32LittleEndian(fields[4..], _rootBlock);
            BinaryPrimitives.WriteInt16LittleEndian(fields[8..], 128);                      //The magic number.
            BinaryPrimitives.WriteInt16LittleEndian(fields[10..], 3);                       //The version, SFS_CURRENTVERSION.
            BinaryPrimitives.WriteInt32LittleEndian(fields[12..], _totalBlocks);
            BinaryPrimitives.WriteInt32LittleEndian(fields[16..], _mapStart);
            BinaryPrimitives.WriteInt16LittleEndian(fields[20..], (short)_blockSize);
            BinaryPrimitives.WriteInt16LittleEndian(fields[22..], (short)(_blockSize / SectorSize));
            hash.AsSpan(0, 4).CopyTo(fields[26..]);                                         //The UID, after the checksum.
            Encoding.ASCII.GetBytes("TediSFS", fields[34..]);

            //One active partition over the Simple File System makes BIOSes start a USB stick as a hard disk. TediOS does not use
            //it, and its type (0xDA, "not a file system") keeps Windows from offering to format it. UEFI looks for the other one.
            WritePartition(sector.AsSpan(446), true, 0xDA, 1, _sectors - 1);
            if (_sectors < _diskSectors)
            {
                WritePartition(sector.AsSpan(462), false, 0xEF, _sectors, _diskSectors - _sectors);
            }
            sector[510] = 0x55;
            sector[511] = 0xAA;

            //The sum of all 256 words, with the checksum itself as 0.
            ushort checksum = 0;
            for (int offset = 0; offset < SectorSize; offset += 2)
            {
                checksum += BinaryPrimitives.ReadUInt16LittleEndian(sector.AsSpan(offset));
            }
            BinaryPrimitives.WriteUInt16LittleEndian(fields[24..], checksum);
            return sector;
        }

        /// <summary>An entry of the partition table, like SetPartition() in SimpleFileSystem.cpp.</summary>
        private static void WritePartition(Span<byte> partition, bool active, byte type, int start, int count)
        {
            partition[0] = (byte)(active ? 0x80 : 0);
            WriteOldAddress(partition[1..], start);
            partition[4] = type;
            WriteOldAddress(partition[5..], start + count - 1);
            BinaryPrimitives.WriteInt32LittleEndian(partition[8..], start);
            BinaryPrimitives.WriteInt32LittleEndian(partition[12..], count);
        }

        /// <summary>
        /// Head, sector and cylinder, as the partition table needs them. BIOSes pretend that disks have 255 heads and 63
        /// sectors. Past 1023 cylinders, the sector numbers in the entry are what counts.
        /// </summary>
        private static void WriteOldAddress(Span<byte> target, int sector)
        {
            int cylinder = sector / (255 * 63);
            if (cylinder > 1023)
            {
                new byte[] { 254, 0xFF, 0xFF }.CopyTo(target);
                return;
            }
            target[0] = (byte)(sector / 63 % 255);
            target[1] = (byte)((sector % 63 + 1) | (cylinder >> 8 << 6));
            target[2] = (byte)cylinder;
        }

        private static int DivideUp(int value, int divisor)
        {
            return (value + divisor - 1) / divisor;
        }
    }
}
