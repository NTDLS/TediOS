using System.Buffers.Binary;
using System.Text;

namespace ImageBuilder
{
    /// <summary>
    /// Fills in the list of files in the header of the boot loader of the CD, see Loader.asm: the kernel, then the files for
    /// disk X:. The loader reads them by sector, it does not know ISO 9660.
    /// </summary>
    internal static class BootLoader
    {
        private const int KernelStart = 0x100000;
        private const int MemoryLimit = 0x400000;   //BASE_MEMORY_ADDRESS in MemoryManager.h, the kernel uses the memory from there up.
        private const int PageSize = 4096;
        private const int HeaderSize = 8;
        private const int EntrySize = 64;
        private const int NameSize = 56;

        /// <summary>Changes the boot file. The other files must have their sectors already.</summary>
        public static void SetFiles(ImageFile bootFile, int sectorSize, ImageFile kernel, params ImageFile[] others)
        {
            CheckMemory(kernel, others);

            ImageFile[] files = [kernel, .. others];
            var header = bootFile.Data.AsSpan(FindText(bootFile.Data, "TLDR", "The loader was not found in the boot file."));
            BinaryPrimitives.WriteUInt16LittleEndian(header[4..], (ushort)sectorSize);
            BinaryPrimitives.WriteUInt16LittleEndian(header[6..], (ushort)files.Length);

            var entry = header[HeaderSize..];
            foreach (var file in files)
            {
                string name = file.Path.Replace('\\', '/');
                if (name.Length >= NameSize)
                {
                    throw new ImageException($"The name is too long for the loader: {name}");
                }
                BinaryPrimitives.WriteInt32LittleEndian(entry, file.Start);
                BinaryPrimitives.WriteInt32LittleEndian(entry[4..], file.Data.Length);
                Encoding.ASCII.GetBytes(name, entry[8..]);
                entry = entry[EntrySize..];
            }
        }

        /// <summary>
        /// The loader puts the files after the memory of the kernel, each at the start of a page. Like it, this checks that
        /// they end below MemoryLimit.
        /// </summary>
        private static void CheckMemory(ImageFile kernel, ImageFile[] others)
        {
            //The header of the kernel (see Start.asm) says where its memory ends.
            const string NotValid = "The header of the kernel is not valid.";
            var start = kernel.Data.AsSpan(0, Math.Min(64 + 4, kernel.Data.Length));
            long end = BinaryPrimitives.ReadUInt32LittleEndian(start[(FindText(start, "KRNL", NotValid) + 4)..]);
            if (end < KernelStart || end > MemoryLimit)
            {
                throw new ImageException(NotValid);
            }

            end = RoundUp(end);
            foreach (var file in others)
            {
                end = RoundUp(end + file.Data.Length);
            }
            if (end > MemoryLimit)
            {
                throw new ImageException($"The files that the loader loads are {end - MemoryLimit} bytes too large for the memory below 4 MB.");
            }
        }

        private static long RoundUp(long address)
        {
            return (address + PageSize - 1) / PageSize * PageSize;
        }

        /// <summary>Finds 4 letters that are at a multiple of 4, with at least 4 bytes after them.</summary>
        private static int FindText(ReadOnlySpan<byte> data, string text, string error)
        {
            byte[] letters = Encoding.ASCII.GetBytes(text);
            for (int offset = 0; offset + 8 <= data.Length; offset += 4)
            {
                if (data.Slice(offset, 4).SequenceEqual(letters))
                {
                    return offset;
                }
            }
            throw new ImageException(error);
        }
    }
}
