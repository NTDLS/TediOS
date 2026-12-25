using System.Buffers.Binary;
using System.Text;

namespace ApplicationBuilder
{
    /// <summary>
    /// The sections and symbols of what the compiler and the linker make: 64-bit ELF files for x86-64.
    /// </summary>
    internal sealed class ElfFile
    {
        private const int SectionHeaderSize = 64;
        private const int SymbolSize = 24;
        private const uint SectionSymbols = 2;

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
            ReadSections();
            ReadSymbols();
        }

        public List<ElfSymbol> Symbols { get; } = [];

        public Section? FindSection(string name)
        {
            return _sections.Find(section => section.Name == name);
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
                    Offset = ReadUInt64(header + 24),
                    Size = ReadUInt64(header + 32),
                    Link = ReadUInt32(header + 40)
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
                Symbols.Add(new ElfSymbol(
                    ReadText(texts + ReadUInt32(offset)),
                    IsGlobal: _data[offset + 4] >> 4 != 0,
                    IsDefined: ReadUInt16(offset + 6) != 0));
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
            public ulong Offset { get; init; }
            public ulong Size { get; init; }
            public uint Link { get; init; }
        }
    }

    internal sealed record ElfSymbol(string Name, bool IsGlobal, bool IsDefined);
}
