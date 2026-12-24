using System.Buffers.Binary;
using System.Security.Cryptography;
using System.Text;

namespace ApplicationBuilder
{
    /// <summary>
    /// Makes an application (.BXE) or a library (.BXL) from what the linker made. The format is in Source\Common\SysCall.H: the header, the
    /// tables, and then the memory as it is when it starts. Each use of something in a library becomes a place that the kernel fills in.
    /// </summary>
    internal sealed class BinaryFile
    {
        //The same as in SysCall.H.
        private const uint Magic = 0x49444554;
        private const int HeaderSize = 72;
        private const int LibraryNameSize = 32;
        private const int MaxLibraries = 32;
        private const uint SiteAbsolute = 0x80000000;

        /// <summary>link.ld links everything for this address: PROCESS_IMAGE_ADDRESS.</summary>
        private const ulong LinkAddress = 0x8000000000;

        private const byte MoveFromMemory = 0x8B;
        private const byte LoadAddress = 0x8D;

        private readonly string _name;
        private readonly ElfFile _elf;
        private readonly IReadOnlyList<Library> _available;
        private readonly Library? _library;
        private readonly byte[] _memory;
        private readonly uint _memorySize;
        private readonly uint _sharedSize;
        private readonly SortedDictionary<string, List<uint>> _sites = new(StringComparer.Ordinal);
        private readonly List<uint> _rebases = [];

        /// <summary>Those of the linker's table that are done.</summary>
        private readonly HashSet<uint> _tableEntries = [];

        /// <param name="available">The libraries that it was linked with.</param>
        /// <param name="library">What it is itself, or null for an application.</param>
        /// <param name="runsConstructors">It has code that calls the constructors of its global objects.</param>
        public BinaryFile(string name, string elfPath, IReadOnlyList<Library> available, Library? library, bool runsConstructors = false)
        {
            _name = name;
            _elf = new ElfFile(elfPath);
            _available = available;
            _library = library;

            var sections = _elf.MemorySections.ToList();
            if (sections.Count == 0)
            {
                throw new BuildException($"{name} has no code.");
            }
            if (!runsConstructors && _elf.FindSection(".init_array") is { Size: > 0 })
            {
                throw new BuildException($"{name} has a global object with a constructor. Nothing calls those, make it a pointer.");
            }
            _sharedSize = library == null ? 0 : (uint)(_elf.Symbols.Find(symbol => symbol.Name == "_data")!.Address - LinkAddress);
            uint dataSize = _sharedSize;
            _memorySize = _sharedSize;
            foreach (var section in sections)
            {
                uint end = (uint)(section.Address + section.Size - LinkAddress);
                _memorySize = Math.Max(_memorySize, end);
                dataSize = _elf.GetData(section).Length > 0 ? Math.Max(dataSize, end) : dataSize;
            }
            _memory = new byte[dataSize];
            foreach (var section in sections.Where(section => _elf.GetData(section).Length > 0))
            {
                _elf.GetData(section).CopyTo(_memory.AsSpan((int)(section.Address - LinkAddress)));
            }
            foreach (var relocation in _elf.GetRelocations())
            {
                AddRelocation(relocation);
            }
        }

        /// <summary>The functions and variables of a library, and where they are in it.</summary>
        public static Dictionary<string, uint> GetExports(ElfFile elf)
        {
            return elf.Symbols.Where(symbol => symbol.IsGlobal && symbol.IsDefined && !symbol.IsAbsolute)
                .ToDictionary(symbol => symbol.Name, symbol => (uint)(symbol.Address - LinkAddress), StringComparer.Ordinal);
        }

        /// <param name="version">SYSCALL_VERSION.</param>
        /// <param name="flags">BINARYFLAG_*.</param>
        public void Save(string path, uint version, uint flags)
        {
            //Only those that it really uses. The kernel loads what those use too.
            var owners = _sites.Keys.ToDictionary(symbol => symbol, symbol => _available.First(library => library.Exports.ContainsKey(symbol)));
            var used = owners.Values.Distinct().OrderBy(library => library.Name, StringComparer.Ordinal).ToList();
            if (used.Count > MaxLibraries)
            {
                throw new BuildException($"{_name} uses more than {MaxLibraries} libraries.");
            }

            var tables = new MemoryStream();
            var writer = new BinaryWriter(tables);
            foreach (var library in used)
            {
                byte[] name = new byte[LibraryNameSize];
                if (Encoding.ASCII.GetBytes(library.Name, name) >= LibraryNameSize)
                {
                    throw new BuildException($"The name is too long: {library.Name}");
                }
                writer.Write(name);
                writer.Write(library.Interface);
            }
            foreach (var (symbol, sites) in _sites)
            {
                writer.Write(HashName(symbol));
                writer.Write((uint)used.IndexOf(owners[symbol]));
                writer.Write((uint)sites.Count);
            }
            var exports = GetSortedExports();
            foreach (var (hash, address) in exports)
            {
                writer.Write(hash);
                writer.Write(address);
                writer.Write(0u);
            }
            uint siteCount = 0;
            foreach (uint site in _sites.Values.SelectMany(sites => sites))
            {
                writer.Write(site);
                siteCount++;
            }
            _rebases.ForEach(writer.Write);

            var file = new MemoryStream();
            var header = new BinaryWriter(file);
            header.Write(Magic);
            header.Write(version);
            header.Write(flags);
            header.Write((uint)(HeaderSize + tables.Length));
            header.Write(_library?.Interface ?? 0);
            header.Write(GetBuildNumber(tables.ToArray()));
            header.Write(_sharedSize);
            header.Write((uint)_memory.Length);
            header.Write(_memorySize);
            header.Write(_library == null ? (uint)(_elf.EntryAddress - LinkAddress) : 0);
            header.Write((uint)used.Count);
            header.Write((uint)_sites.Count);
            header.Write((uint)exports.Count);
            header.Write(siteCount);
            header.Write((uint)_rebases.Count);
            header.Write(0u);
            header.Write(tables.ToArray());
            header.Write(_memory);
            File.WriteAllBytes(path, file.ToArray());
        }

        private void AddRelocation(ElfRelocation relocation)
        {
            uint place = (uint)(relocation.Address - LinkAddress);
            var symbol = relocation.Symbol;
            bool isImport = symbol.IsAbsolute && symbol.IsGlobal;
            if (isImport && !_available.Any(library => library.Exports.ContainsKey(symbol.Name)))
            {
                throw new BuildException($"{_name} uses {symbol.Name}, which is in none of its libraries.");
            }

            switch (relocation.Type)
            {
                case RelocationType.Absolute64 when isImport:
                    BinaryPrimitives.WriteInt64LittleEndian(_memory.AsSpan((int)place), relocation.Addend);
                    AddSite(symbol.Name, place | SiteAbsolute);
                    break;

                case RelocationType.Absolute64:
                    //The address is right for an application. The kernel decides where a library goes, so that one counts from its start.
                    if (_library != null)
                    {
                        var value = _memory.AsSpan((int)place);
                        BinaryPrimitives.WriteUInt64LittleEndian(value, BinaryPrimitives.ReadUInt64LittleEndian(value) - LinkAddress);
                        _rebases.Add(place);
                    }
                    break;

                case RelocationType.OtherTableEntry:
                    AddTableEntry(place, symbol, isImport);
                    break;

                case RelocationType.TableEntry:
                    //The compiler reads the address from a table, if it does not know how far away it is. Everything is near here, so that
                    //instruction can calculate it instead.
                    if (_memory[place - 2] != MoveFromMemory)
                    {
                        AddTableEntry(place, symbol, isImport);
                        break;
                    }
                    _memory[place - 2] = LoadAddress;
                    int distance = isImport ? (int)relocation.Addend : (int)((long)symbol.Address + relocation.Addend - (long)relocation.Address);
                    BinaryPrimitives.WriteInt32LittleEndian(_memory.AsSpan((int)place), distance);
                    if (isImport)
                    {
                        AddSite(symbol.Name, place);
                    }
                    break;

                case RelocationType.Relative32 or RelocationType.Call32:
                    if (isImport)
                    {
                        BinaryPrimitives.WriteInt32LittleEndian(_memory.AsSpan((int)place), (int)relocation.Addend);
                        AddSite(symbol.Name, place);
                    }
                    break;

                default:
                    throw new BuildException($"{_name} uses {symbol.Name} with the relocation {(uint)relocation.Type}. Was it compiled with -fpie?");
            }
        }

        /// <summary>
        /// For an instruction that does more with the address than reading it, like comparing it. It keeps using the table, which
        /// the linker has made without saying which addresses are in it.
        /// </summary>
        /// <param name="place">The last 4 bytes of the instruction: how far the entry is from its end.</param>
        private void AddTableEntry(uint place, ElfSymbol symbol, bool isImport)
        {
            uint entry = (uint)(place + sizeof(int) + BinaryPrimitives.ReadInt32LittleEndian(_memory.AsSpan((int)place)));
            if (!_tableEntries.Add(entry))
            {
                return;
            }
            var value = _memory.AsSpan((int)entry);
            if (isImport)
            {
                BinaryPrimitives.WriteUInt64LittleEndian(value, 0);
                AddSite(symbol.Name, entry | SiteAbsolute);
            }
            else if (BinaryPrimitives.ReadUInt64LittleEndian(value) != symbol.Address)
            {
                throw new BuildException($"{_name} uses {symbol.Name} in a way that ApplicationBuilder does not know.");
            }
            else if (_library != null)
            {
                BinaryPrimitives.WriteUInt64LittleEndian(value, symbol.Address - LinkAddress);
                _rebases.Add(entry);
            }
        }

        private void AddSite(string symbol, uint site)
        {
            if (!_sites.TryGetValue(symbol, out var sites))
            {
                _sites.Add(symbol, sites = []);
            }
            sites.Add(site);
        }

        /// <summary>By the number of the name, so that the kernel can find one quickly.</summary>
        private List<(ulong Hash, uint Address)> GetSortedExports()
        {
            var exports = (_library?.Exports ?? []).Select(export => (Hash: HashName(export.Key), export.Value)).OrderBy(export => export.Hash).ToList();
            for (int index = 1; index < exports.Count; index++)
            {
                if (exports[index].Hash == exports[index - 1].Hash)
                {
                    throw new BuildException($"Two names in {_name} have the same number, rename one of them.");
                }
            }
            return exports;
        }

        /// <summary>Two files with the same number are the same, so the kernel only needs one of them in memory.</summary>
        private ulong GetBuildNumber(byte[] tables)
        {
            return BinaryPrimitives.ReadUInt64LittleEndian(SHA256.HashData([.. tables, .. BitConverter.GetBytes(_memorySize), .. _memory]));
        }

        /// <summary>A function is found by this number of its name, with its parameters (FNV-1a).</summary>
        private static ulong HashName(string name)
        {
            return Encoding.ASCII.GetBytes(name).Aggregate(0xCBF29CE484222325ul, (hash, letter) => (hash ^ letter) * 0x100000001B3ul);
        }
    }
}
