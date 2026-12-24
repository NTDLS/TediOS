using System.Buffers.Binary;
using System.Text;

namespace ApplicationBuilder
{
    /// <summary>
    /// Reads what the compiler and the linker make: 64-bit ELF files for x86-64. For an object that is only its symbols, for a linked file
    /// also its memory and its relocations, which the linker keeps with --emit-relocs.
    /// </summary>
    internal sealed class ElfFile
    {
        private const int SectionHeaderSize = 64;
        private const int SymbolSize = 24;
        private const int RelocationSize = 24;
        private const uint SectionSymbols = 2;
        private const uint SectionRelocations = 4;
        private const uint SectionNoData = 8;
        private const ulong FlagInMemory = 2;
        private const ushort IndexAbsolute = 0xFFF1;

        private readonly string _path;
        private readonly byte[] _data;
        private readonly List<Section> _sections = [];

        public ElfFile(string path)
        {
            _path = path;
            _data = File.ReadAllBytes(path);
            if (_data.Length < SectionHeaderSize || !_data.AsSpan(0, 5).SequenceEqual("\u007fELF\u0002"u8))
            {
                throw new BuildException($"This is not a 64-bit ELF file: {path}");
            }
            EntryAddress = ReadUInt64(24);
            ReadSections();
            ReadSymbols();
        }

        public ulong EntryAddress { get; }

        public List<ElfSymbol> Symbols { get; } = [];

        /// <summary>The sections that are in memory when it runs.</summary>
        public IEnumerable<Section> MemorySections => _sections.Where(section => (section.Flags & FlagInMemory) != 0 && section.Size > 0);

        public Section? FindSection(string name)
        {
            return _sections.Find(section => section.Name == name);
        }

        /// <summary>What the file has for a section that is in memory. Empty for one that starts out as zeros.</summary>
        public ReadOnlySpan<byte> GetData(Section section)
        {
            return section.Type == SectionNoData ? [] : _data.AsSpan((int)section.Offset, (int)section.Size);
        }

        /// <summary>The relocations of everything that is in memory.</summary>
        public IEnumerable<ElfRelocation> GetRelocations()
        {
            foreach (var section in _sections.Where(section => section.Type == SectionRelocations))
            {
                if ((_sections[(int)section.Info].Flags & FlagInMemory) == 0)
                {
                    continue;
                }
                for (ulong offset = section.Offset; offset < section.Offset + section.Size; offset += RelocationSize)
                {
                    ulong info = ReadUInt64(offset + 8);
                    yield return new ElfRelocation(ReadUInt64(offset), (RelocationType)(uint)info, Symbols[(int)(info >> 32)],
                        (long)ReadUInt64(offset + 16));
                }
            }
        }

        private void ReadSections()
        {
            ulong table = ReadUInt64(40);
            int count = ReadUInt16(60);
            for (int index = 0; index < count; index++)
            {
                ulong header = table + (ulong)(index * SectionHeaderSize);
                _sections.Add(new Section
                {
                    NameOffset = ReadUInt32(header),
                    Type = ReadUInt32(header + 4),
                    Flags = ReadUInt64(header + 8),
                    Address = ReadUInt64(header + 16),
                    Offset = ReadUInt64(header + 24),
                    Size = ReadUInt64(header + 32),
                    Link = ReadUInt32(header + 40),
                    Info = ReadUInt32(header + 44)
                });
            }
            var names = _sections[ReadUInt16(62)];
            foreach (var section in _sections)
            {
                section.Name = ReadText(names.Offset + section.NameOffset);
            }
        }

        private void ReadSymbols()
        {
            var table = _sections.Find(section => section.Type == SectionSymbols) ?? throw new BuildException($"There are no symbols in {_path}");
            ulong texts = _sections[(int)table.Link].Offset;
            for (ulong offset = table.Offset; offset < table.Offset + table.Size; offset += SymbolSize)
            {
                ushort section = ReadUInt16(offset + 6);
                Symbols.Add(new ElfSymbol(
                    ReadText(texts + ReadUInt32(offset)),
                    ReadUInt64(offset + 8),
                    IsGlobal: _data[offset + 4] >> 4 != 0,
                    IsDefined: section != 0,
                    IsAbsolute: section == IndexAbsolute));
            }
        }

        private string ReadText(ulong offset)
        {
            var text = _data.AsSpan((int)offset);
            return Encoding.ASCII.GetString(text[..text.IndexOf((byte)0)]);
        }

        private ushort ReadUInt16(ulong offset)
        {
            return BinaryPrimitives.ReadUInt16LittleEndian(_data.AsSpan((int)offset));
        }

        private uint ReadUInt32(ulong offset)
        {
            return BinaryPrimitives.ReadUInt32LittleEndian(_data.AsSpan((int)offset));
        }

        private ulong ReadUInt64(ulong offset)
        {
            return BinaryPrimitives.ReadUInt64LittleEndian(_data.AsSpan((int)offset));
        }

        internal sealed class Section
        {
            public string Name { get; set; } = "";
            public uint NameOffset { get; init; }
            public uint Type { get; init; }
            public ulong Flags { get; init; }
            public ulong Address { get; init; }
            public ulong Offset { get; init; }
            public ulong Size { get; init; }
            public uint Link { get; init; }
            public uint Info { get; init; }
        }
    }

    /// <param name="IsAbsolute">Not in a section: in a linked file, these come from the libraries that it was linked with.</param>
    internal sealed record ElfSymbol(string Name, ulong Address, bool IsGlobal, bool IsDefined, bool IsAbsolute);

    /// <param name="Address">The place that has the address of the symbol.</param>
    internal sealed record ElfRelocation(ulong Address, RelocationType Type, ElfSymbol Symbol, long Addend);

    /// <summary>The numbers are those of the ELF format for x86-64.</summary>
    internal enum RelocationType : uint
    {
        Absolute64 = 1,
        Relative32 = 2,
        Call32 = 4,
        OtherTableEntry = 9,//R_X86_64_GOTPCREL, for an instruction that can not be changed.
        TableEntry = 42     //R_X86_64_REX_GOTPCRELX
    }
}
