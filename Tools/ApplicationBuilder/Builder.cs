using System.Diagnostics;
using System.Security.Cryptography;
using System.Text.RegularExpressions;

namespace ApplicationBuilder
{
    /// <summary>
    /// Compiles and links the libraries and the applications. Each file is compiled once, and only when something has changed (see
    /// ObjectState). The objects stay in the directory Obj, which can always be deleted. Assembling and linking take no time, so they are
    /// always done, and for all libraries: also for one application.
    /// </summary>
    internal sealed partial class Builder
    {
        private static readonly string[] KernelDirectories = ["Core", "Drivers", "FileSystems", "HyperV", "VirtualBox", "Network", "Desktop", "USB"];
        private static readonly string[] KernelLibraries = ["", "Crypto"];
        private static readonly string[] KernelAssemblies = ["Start", "BIOS", "ApStart"];   //The start comes first: it has the header.

        //BINARYFLAG_* in SysCall.H.
        private const uint FlagWindows = 1;
        private const uint FlagLibrary = 2;

        private readonly Toolchain _applicationTools;
        private readonly Toolchain _kernelTools;
        private readonly string _commonDirectory;
        private readonly string _objectsDirectory;
        private readonly string _systemDirectory;
        private readonly string _appsDirectory;
        private readonly string _librariesDirectory;
        private readonly string _importDirectory;
        private readonly List<Library> _libraries = [];
        private readonly Dictionary<string, Job> _compile = new(StringComparer.OrdinalIgnoreCase);      //By the path of the object.
        private readonly List<Job> _assemble = [];

        /// <param name="root">The directory of TediOS.</param>
        public Builder(string root, Toolchain applicationTools, Toolchain kernelTools)
        {
            _applicationTools = applicationTools;
            _kernelTools = kernelTools;
            _commonDirectory = Path.Combine(root, @"Source\Common");
            _objectsDirectory = Path.Combine(root, "Obj");
            _systemDirectory = Path.Combine(root, "FileSystem");
            _appsDirectory = Path.Combine(_systemDirectory, "Apps");
            _librariesDirectory = Path.Combine(_systemDirectory, @"System\Libraries");
            _importDirectory = Path.Combine(_objectsDirectory, "Libraries");
        }

        /// <param name="all">The targets are all applications that exist, others in FileSystem are deleted.</param>
        /// <param name="clean">Compiles everything again.</param>
        public void Build(List<BuildTarget> targets, bool all, bool clean)
        {
            var timer = Stopwatch.StartNew();
            DeleteApplications(targets, all);

            string version = GetSystemCallVersion();
            bool hasApplications = targets.Any(target => !target.IsKernel);
            if (hasApplications)
            {
                AddLibraries();
                AddAssembly(_applicationTools, StartObject, Path.Combine(_commonDirectory, @"Application\Start.asm"));
            }
            foreach (var target in targets)
            {
                AddTarget(target);
            }

            var state = new ObjectState();
            var changed = _compile.Values.Where(job => clean || !state.IsCurrent(job)).OrderBy(job => job.Name).ToList();
            if (changed.Count > 0)
            {
                Console.WriteLine($"Compiling {changed.Count} of {_compile.Count} files...");
            }
            changed.ForEach(ObjectState.Remove);
            Job.RunAll(changed, ObjectState.Save);
            Job.RunAll(_assemble);

            Console.WriteLine("Linking...");
            uint versionNumber = uint.Parse(version);
            LinkLibraries(versionNumber);
            Job.RunAll(targets.Select(GetLinkJob));
            Parallel.ForEach(targets.Where(target => !target.IsKernel), target => SaveApplication(target, versionNumber));

            string what = targets.Count == 1 ? Path.GetFileName(GetOutput(targets[0]))
                : $"the kernel, {targets.Count - 1} applications and {_libraries.Count} libraries";
            Console.WriteLine($"Build succeeded: {what}, {timer.Elapsed.TotalSeconds:0.0} seconds");
        }

        /// <summary>Never leave a stale application behind to be mistaken for a good build.</summary>
        private void DeleteApplications(List<BuildTarget> targets, bool all)
        {
            Directory.CreateDirectory(_appsDirectory);
            Directory.CreateDirectory(_librariesDirectory);
            Directory.CreateDirectory(_importDirectory);
            if (all)
            {
                foreach (string file in Directory.GetFiles(_appsDirectory, "*.BXE").Concat(Directory.GetFiles(_librariesDirectory, "*" + Library.Extension)))
                {
                    File.Delete(file);
                }
            }
            foreach (var target in targets)
            {
                File.Delete(GetOutput(target));
            }
        }

        private string GetOutput(BuildTarget target)
        {
            return target.IsKernel ? Path.Combine(_systemDirectory, "KERNEL.BIN") : Path.Combine(_appsDirectory, target.Name + ".BXE");
        }

        /// <summary>The same for every application, and linked first.</summary>
        private string StartObject => Path.Combine(_objectsDirectory, "start.obj");

        /// <summary>What the linker makes of an application. SaveApplication() makes the .BXE from it.</summary>
        private string GetLinkedPath(BuildTarget target)
        {
            return Path.Combine(_objectsDirectory, target.Name, target.Name + ".elf");
        }

        /// <summary>What applications are linked with: the import library.</summary>
        private string GetImportPath(Library library)
        {
            return Path.Combine(_importDirectory, library.Name + ".elf");
        }

        /// <summary>The version comes from SysCall.H, so that the applications cannot get out of step with it.</summary>
        private string GetSystemCallVersion()
        {
            var match = SystemCallVersion().Match(File.ReadAllText(Path.Combine(_commonDirectory, "SysCall.H")));
            return match.Success ? match.Groups[1].Value : throw new BuildException("SysCall.H has no SYSCALL_VERSION.");
        }

        /// <summary>
        /// Each directory in Common with sources is a library. The files in Common itself and the application library are one.
        /// Library.txt in the directory can add more, see LibraryFile.
        /// </summary>
        private void AddLibraries()
        {
            const string api = @"Application\API";
            AddLibrary(new Library { Name = Library.SystemName, Directories = [new(""), new(api)], HeaderDirectories = ["", "Application", api] });
            foreach (string path in Directory.GetDirectories(_commonDirectory).Order(StringComparer.OrdinalIgnoreCase))
            {
                string name = Path.GetFileName(path);
                var file = new LibraryFile(_commonDirectory, name);
                var library = new Library
                {
                    Name = name.ToUpperInvariant(),
                    Directories = [new(name), .. file.SourceDirectories],
                    HeaderDirectories = [name, .. file.UserIncludeDirectories.SelectMany(GetWithSubdirectories)],
                    CompilerOptions = file.CompilerOptions,
                    ExcludedFiles = file.ExcludedFiles,
                    IsSeparate = file.IsSeparate,
                    NamedLibraries = file.UsedLibraries,
                    UserOptions = file.UserOptions,
                    UserDirectories = file.UserSourceDirectories
                };
                if (Directory.GetFiles(path).Any(IsSource))
                {
                    AddLibrary(library);
                }
            }
            _libraries.ForEach(AddLibrarySources);
        }

        private void AddLibrary(Library library)
        {
            _libraries.Add(library);
        }

        /// <summary>Once all libraries are known: the options can come from another one.</summary>
        private void AddLibrarySources(Library library)
        {
            string options = library.CompilerOptions + GetCLibraryOptions(library.NamedLibraries, library.IsSeparate);
            library.Objects.AddRange(SortByName(library.Directories.SelectMany(directory =>
                AddCommon(_applicationTools, "Common", directory.Path, options + directory.Options, library.ExcludedFiles))));
            library.UserObjects.AddRange(SortByName(library.UserDirectories.SelectMany(directory =>
                AddCommon(_applicationTools, "Common", directory.Path, library.UserOptions + directory.Options))));
        }

        /// <summary>The path of a directory in Common, and those of all in it.</summary>
        private IEnumerable<string> GetWithSubdirectories(string name)
        {
            return Directory.GetDirectories(Path.Combine(_commonDirectory, name), "*", SearchOption.AllDirectories)
                .Select(path => Path.GetRelativePath(_commonDirectory, path)).Prepend(name);
        }

        /// <summary>
        /// Where code from others finds the headers of the C library: those of the separate one that it names, otherwise CRuntime.
        /// </summary>
        /// <param name="names">Libraries, also those that are not a C library.</param>
        /// <param name="isCLibrary">It is one itself, and only uses its own headers.</param>
        private string GetCLibraryOptions(IEnumerable<string> names, bool isCLibrary = false)
        {
            string options = string.Concat(FindSeparate(names).Select(library => library.UserOptions));
            return isCLibrary || options.Length > 0 ? options : $" -I\"{Path.Combine(_commonDirectory, "CRuntime")}\"";
        }

        private IEnumerable<Library> FindSeparate(IEnumerable<string> names)
        {
            return names.Select(FindLibrary).OfType<Library>().Where(library => library.IsSeparate);
        }

        private Library? FindLibrary(string name)
        {
            return _libraries.Find(library => library.Name.Equals(name, StringComparison.OrdinalIgnoreCase));
        }

        /// <summary>Links the libraries, first those that others use.</summary>
        private void LinkLibraries(uint version)
        {
            FindUsedLibraries();
            var linked = new HashSet<Library>();
            while (linked.Count < _libraries.Count)
            {
                var ready = _libraries.Where(library => !linked.Contains(library) && library.Libraries.All(linked.Contains)).ToList();
                if (ready.Count == 0)
                {
                    var rest = _libraries.Where(library => !linked.Contains(library));
                    throw new BuildException("These libraries use each other: "
                        + string.Join(", ", rest.Select(library => $"{library.Name} ({string.Join(", ", library.Libraries.Select(used => used.Name))})")));
                }
                Job.RunAll(ready.Select(library => GetBinaryLinkJob(library.Name, GetImportPath(library), library.Objects, library.Libraries, "0",
                    library.IsSeparate || library.NamedLibraries.Count > 0)));
                Parallel.ForEach(ready, library =>
                {
                    library.Exports = BinaryFile.GetExports(new ElfFile(GetImportPath(library)));
                    library.Interface = GetInterface(library);
                    new BinaryFile(library.Name, GetImportPath(library), library.Libraries, library)
                        .Save(Path.Combine(_librariesDirectory, library.Name + Library.Extension), version, FlagLibrary);
                });
                linked.UnionWith(ready);
            }
        }

        /// <summary>A library uses another one when its objects need something that only the other one has.</summary>
        private void FindUsedLibraries()
        {
            var symbols = _libraries.AsParallel().AsOrdered()
                .Select(library => library.Objects.SelectMany(path => new ElfFile(path).Symbols).Where(symbol => symbol.IsGlobal).ToList()).ToList();
            var defined = symbols.Select(list => list.Where(symbol => symbol.IsDefined).Select(symbol => symbol.Name).ToHashSet()).ToList();
            for (int index = 0; index < _libraries.Count; index++)
            {
                var needed = symbols[index].Where(symbol => !symbol.IsDefined).Select(symbol => symbol.Name).ToHashSet();
                needed.ExceptWith(defined[index]);
                var library = _libraries[index];
                var named = FindSeparate(library.NamedLibraries).ToList();
                library.Libraries.AddRange(named);
                named.ForEach(used => needed.ExceptWith(defined[_libraries.IndexOf(used)]));
                library.Libraries.AddRange(_libraries.Where((other, number) => number != index && !other.IsSeparate && defined[number].Overlaps(needed)));
            }
        }

        /// <summary>See Library.Interface.</summary>
        private ulong GetInterface(Library library)
        {
            using var hash = IncrementalHash.CreateHash(HashAlgorithmName.SHA256);
            var headers = library.HeaderDirectories.SelectMany(name => Directory.GetFiles(Path.Combine(_commonDirectory, name)))
                .Where(path => Path.GetExtension(path).Equals(".h", StringComparison.OrdinalIgnoreCase));
            foreach (string path in headers.Order(StringComparer.OrdinalIgnoreCase))
            {
                hash.AppendData(File.ReadAllBytes(path));
            }
            library.Libraries.ForEach(used => hash.AppendData(BitConverter.GetBytes(used.Interface)));
            return BitConverter.ToUInt64(hash.GetHashAndReset());
        }

        /// <summary>The libraries that an application is linked with: those in its Build.bat, and the one that all of them use.</summary>
        private List<Library> GetLibraries(BuildTarget target)
        {
            return target.Libraries.Append(Library.SystemName)
                .Select(name => FindLibrary(name)
                    ?? throw new BuildException($"{target.Name} uses the library {name}, which is not in Source\\Common."))
                .ToList();
        }

        private void SaveApplication(BuildTarget target, uint version)
        {
            uint flags = target.Libraries.Contains("Forms", StringComparer.OrdinalIgnoreCase) ? FlagWindows : 0;
            new BinaryFile(target.Name, GetLinkedPath(target), GetLibraries(target), null, GetUserObjects(target).Count > 0).Save(GetOutput(target), version, flags);
        }

        /// <summary>
        /// Finds all sources of a target. The objects with the start come first. The others are by name, so that the same files always give
        /// exactly the same application.
        /// </summary>
        private void AddTarget(BuildTarget target)
        {
            string directory = Path.Combine(_objectsDirectory, target.Name);
            Directory.CreateDirectory(directory);

            if (target.IsKernel)
            {
                foreach (string name in KernelAssemblies)
                {
                    string output = Path.Combine(directory, name.ToLowerInvariant() + ".obj");
                    AddAssembly(_kernelTools, output, Path.Combine(target.SourceDirectory, "Core", name + ".asm"));
                    target.Objects.Add(output);
                }

                var objects = KernelDirectories.SelectMany(name => AddSources(_kernelTools, target.SourceDirectory, name, directory));
                target.Objects.AddRange(SortByName(objects.Concat(KernelLibraries.SelectMany(name => AddCommon(_kernelTools, "KernelCommon", name)))));
            }
            else
            {
                target.Objects.Add(StartObject);

                //From the directory Apps, so that errors say which application they are in.
                string apps = Path.GetDirectoryName(target.Directory)!;
                target.Objects.AddRange(GetUserObjects(target));
                target.Objects.AddRange(SortByName(AddSources(_applicationTools, apps, Path.GetRelativePath(apps, target.SourceDirectory), directory,
                    GetCLibraryOptions(target.Libraries))));
            }
        }

        /// <summary>What its libraries add to it, like the start of a C application.</summary>
        private List<string> GetUserObjects(BuildTarget target)
        {
            return target.Libraries.Select(FindLibrary).OfType<Library>().SelectMany(library => library.UserObjects).ToList();
        }

        private static IEnumerable<string> SortByName(IEnumerable<string> paths)
        {
            return paths.OrderBy(Path.GetFileName, StringComparer.OrdinalIgnoreCase);
        }

        private void AddAssembly(Toolchain tools, string output, string source)
        {
            _assemble.Add(new Job
            {
                Name = source,
                Executable = tools.Assembler,
                Arguments = $"{tools.AssemblerOptions} -o \"{output}\" \"{source}\"",
                Directory = Path.GetDirectoryName(source)!,
                Output = output
            });
        }

        /// <summary>
        /// A directory in Common, or Common itself without a name. The kernel has objects of its own, which do not use the registers of the
        /// FPU and SSE.
        /// </summary>
        private IEnumerable<string> AddCommon(Toolchain tools, string objectDirectory, string name, string options = "", HashSet<string>? excluded = null)
        {
            string directory = Path.Combine(_objectsDirectory, objectDirectory, name);
            Directory.CreateDirectory(directory);
            return AddSources(tools, _commonDirectory, name, directory, options, excluded);
        }

        private static bool IsSource(string path)
        {
            string extension = Path.GetExtension(path);
            return extension.Equals(".cpp", StringComparison.OrdinalIgnoreCase) || extension is ".S" or ".c";
        }

        /// <summary>Adds the sources in a directory, and returns their objects.</summary>
        /// <param name="baseDirectory">Where the compiler runs: __FILE__ and errors have the path from there.</param>
        /// <param name="options">For the compiler, after those of the toolchain.</param>
        /// <param name="excluded">Files that are not compiled, from baseDirectory.</param>
        private List<string> AddSources(Toolchain tools, string baseDirectory, string subDirectory, string objectDirectory, string options = "",
            HashSet<string>? excluded = null)
        {
            var objects = new List<string>();
            foreach (string path in Directory.GetFiles(Path.Combine(baseDirectory, subDirectory)))
            {
                string source = Path.GetRelativePath(baseDirectory, path);
                if (!IsSource(path) || excluded?.Contains(source) == true)
                {
                    continue;
                }
                bool isC = Path.GetExtension(path) == ".c";
                string output = Path.Combine(objectDirectory, Path.GetFileNameWithoutExtension(path) + ".o");
                if (_compile.TryGetValue(output, out var existing) && existing.Name != source)
                {
                    throw new BuildException($"Two files make the same object: {existing.Name} and {source}");
                }
                _compile[output] = new Job
                {
                    Name = source,
                    Executable = isC ? tools.CCompiler : tools.Compiler,
                    Arguments = $"-c \"{source}\" {(isC ? tools.CCompilerOptions : tools.CompilerOptions)}{options} -MMD -MF \"{ObjectState.GetListPath(output)}\" -o \"{output}\"",
                    Directory = baseDirectory,
                    Output = output
                };
                objects.Add(output);
            }
            return objects;
        }

        private Job GetLinkJob(BuildTarget target)
        {
            return target.IsKernel
                ? GetLinkJob(target.Name, GetOutput(target), Path.Combine(target.SourceDirectory, "link.ld"), "", target.Objects, [])
                : GetBinaryLinkJob(target.Name, GetLinkedPath(target), target.Objects, GetLibraries(target), "start", FindSeparate(target.Libraries).Any());
        }

        /// <summary>For an application or a library. BinaryFile needs the relocations, so the linker keeps them.</summary>
        /// <param name="entry">Where an application starts. A library does not start, that has 0.</param>
        /// <param name="forOthers">It has code from others, which can need functions of the compiler. The linker only takes those that it uses.</param>
        private Job GetBinaryLinkJob(string name, string output, List<string> objects, List<Library> libraries, string entry, bool forOthers)
        {
            return GetLinkJob(name, output, Path.Combine(_commonDirectory, @"Application\link.ld"),
                $"-e {entry} --emit-relocs --no-warn-rwx-segments ", objects, libraries, forOthers ? $" \"{_applicationTools.CompilerLibrary}\"" : "");
        }

        /// <param name="libraries">The linker only takes the addresses from these, nothing of them gets into the output.</param>
        private Job GetLinkJob(string name, string output, string script, string options, List<string> objects, List<Library> libraries, string last = "")
        {
            var files = objects.Select(path => $"\"{Path.GetRelativePath(_objectsDirectory, path)}\"")
                .Concat(libraries.Select(library => $"-R \"{Path.GetRelativePath(_objectsDirectory, GetImportPath(library))}\""));
            return new Job
            {
                Name = name,
                Executable = _applicationTools.Linker,
                Arguments = $"{_applicationTools.LinkerOptions} {options}-T \"{script}\" -o \"{output}\" {string.Join(' ', files)}{last}",
                ArgumentsFile = output + ".txt",
                Directory = _objectsDirectory,
                Output = output
            };
        }

        [GeneratedRegex(@"^#define SYSCALL_VERSION\s+(\w+)", RegexOptions.Multiline)]
        private static partial Regex SystemCallVersion();
    }
}
