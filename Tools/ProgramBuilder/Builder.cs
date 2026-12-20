using System.Diagnostics;
using System.Text.RegularExpressions;

namespace ProgramBuilder
{
    /// <summary>
    /// Compiles and links the applications. Each file is compiled once, also when many applications use it, and only when something has
    /// changed (see ObjectState). The objects stay in the directory Obj, which can always be deleted. Assembling and linking take no
    /// time, so they are always done.
    /// </summary>
    internal sealed partial class Builder
    {
        private static readonly string[] KernelFolders = ["Core", "Drivers", "FileSystems", "HyperV", "Network", "Desktop"];
        private static readonly string[] KernelLibraries = ["", "Crypto"];

        private readonly Toolchain _programTools;
        private readonly Toolchain _kernelTools;
        private readonly string _commonFolder;
        private readonly string _objectsFolder;
        private readonly string _systemFolder;
        private readonly string _appsFolder;
        private readonly Dictionary<string, Job> _compile = new(StringComparer.OrdinalIgnoreCase);      //By the path of the object.
        private readonly List<Job> _assemble = [];

        /// <param name="root">The directory of TediOS.</param>
        public Builder(string root, Toolchain programTools, Toolchain kernelTools)
        {
            _programTools = programTools;
            _kernelTools = kernelTools;
            _commonFolder = Path.Combine(root, @"Source\Common");
            _objectsFolder = Path.Combine(root, "Obj");
            _systemFolder = Path.Combine(root, "FileSystem");
            _appsFolder = Path.Combine(_systemFolder, "Apps");
        }

        /// <param name="all">The targets are all applications that exist, others in FileSystem\Apps are deleted.</param>
        /// <param name="clean">Compiles everything again.</param>
        public void Build(List<BuildTarget> targets, bool all, bool clean)
        {
            var timer = Stopwatch.StartNew();
            DeletePrograms(targets, all);

            string version = GetSystemCallVersion();
            foreach (var target in targets)
            {
                AddTarget(target, version);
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
            Job.RunAll(targets.Select(GetLinkJob));

            string what = targets.Count == 1 ? Path.GetFileName(GetOutput(targets[0])) : $"the kernel and {targets.Count - 1} applications";
            Console.WriteLine($"Build succeeded: {what}, {timer.Elapsed.TotalSeconds:0.0} seconds");
        }

        /// <summary>Never leave a stale application behind to be mistaken for a good build.</summary>
        private void DeletePrograms(List<BuildTarget> targets, bool all)
        {
            Directory.CreateDirectory(_appsFolder);
            if (all)
            {
                foreach (string program in Directory.GetFiles(_appsFolder, "*.BXE"))
                {
                    File.Delete(program);
                }
            }
            foreach (var target in targets)
            {
                File.Delete(GetOutput(target));
            }
        }

        private string GetOutput(BuildTarget target)
        {
            return target.IsKernel ? Path.Combine(_systemFolder, "KERNEL.BIN") : Path.Combine(_appsFolder, target.Name + ".BXE");
        }

        /// <summary>The version comes from SysCall.H, so that Start.asm cannot get out of step with it.</summary>
        private string GetSystemCallVersion()
        {
            var match = SystemCallVersion().Match(File.ReadAllText(Path.Combine(_commonFolder, "SysCall.H")));
            return match.Success ? match.Groups[1].Value : throw new BuildException("SysCall.H has no SYSCALL_VERSION.");
        }

        /// <summary>
        /// Finds all sources of a target. The objects with the start come first: they contain the header of the kernel or application.
        /// The others are by name, so that the same files always give exactly the same application.
        /// </summary>
        private void AddTarget(BuildTarget target, string version)
        {
            string folder = Path.Combine(_objectsFolder, target.Name);
            Directory.CreateDirectory(folder);

            if (target.IsKernel)
            {
                AddAssembly(target, folder, "start", Path.Combine(target.SourceFolder, @"Core\Start.asm"));
                AddAssembly(target, folder, "bios", Path.Combine(target.SourceFolder, @"Core\BIOS.asm"));
                AddAssembly(target, folder, "apstart", Path.Combine(target.SourceFolder, @"Core\ApStart.asm"));

                var objects = KernelFolders.SelectMany(name => AddSources(_kernelTools, target.SourceFolder, name, folder));
                target.Objects.AddRange(SortByName(objects.Concat(KernelLibraries.SelectMany(name => AddLibrary(_kernelTools, "KernelCommon", name)))));
            }
            else
            {
                //PROGRAMFLAG_WINDOWS for an application with forms.
                int flags = target.Libraries.Contains("Forms", StringComparer.OrdinalIgnoreCase) ? 1 : 0;
                AddAssembly(target, folder, "start", Path.Combine(_commonFolder, @"Program\Start.asm"),
                    $"-DSYSCALL_VERSION={version} -DPROGRAM_FLAGS={flags} ");

                //From the directory Apps, so that errors say which application they are in.
                string apps = Path.GetDirectoryName(target.Folder)!;
                target.Objects.AddRange(SortByName(AddSources(_programTools, apps, Path.GetRelativePath(apps, target.SourceFolder), folder)));

                string[] libraries = ["", @"Program\API", .. target.Libraries];
                target.Objects.AddRange(SortByName(libraries.SelectMany(name => AddLibrary(_programTools, "Common", name))));
            }
        }

        private static IEnumerable<string> SortByName(IEnumerable<string> paths)
        {
            return paths.OrderBy(Path.GetFileName, StringComparer.OrdinalIgnoreCase);
        }

        private void AddAssembly(BuildTarget target, string folder, string name, string source, string defines = "")
        {
            var tools = GetTools(target);
            string output = Path.Combine(folder, name + ".obj");
            _assemble.Add(new Job
            {
                Name = source,
                Program = tools.Assembler,
                Arguments = $"{tools.AssemblerOptions} {defines}-o \"{output}\" \"{source}\"",
                Folder = target.SourceFolder,
                Output = output
            });
            target.Objects.Add(output);
        }

        private Toolchain GetTools(BuildTarget target)
        {
            return target.IsKernel ? _kernelTools : _programTools;
        }

        /// <summary>
        /// A directory in Common, or Common itself without a name. All applications share its objects. The kernel has others, which do not
        /// use the registers of the FPU and SSE.
        /// </summary>
        private IEnumerable<string> AddLibrary(Toolchain tools, string objectFolder, string name)
        {
            string folder = Path.Combine(_objectsFolder, objectFolder, name);
            Directory.CreateDirectory(folder);
            return AddSources(tools, _commonFolder, name, folder);
        }

        /// <summary>Adds the sources in a directory, and returns their objects.</summary>
        /// <param name="baseFolder">Where the compiler runs: __FILE__ and errors have the path from there.</param>
        private List<string> AddSources(Toolchain tools, string baseFolder, string subFolder, string objectFolder)
        {
            var objects = new List<string>();
            foreach (string path in Directory.GetFiles(Path.Combine(baseFolder, subFolder)))
            {
                string extension = Path.GetExtension(path);
                bool isC = extension == ".c";
                if (!extension.Equals(".cpp", StringComparison.OrdinalIgnoreCase) && extension != ".S" && !isC)
                {
                    continue;
                }
                string source = Path.GetRelativePath(baseFolder, path);
                string output = Path.Combine(objectFolder, Path.GetFileNameWithoutExtension(path) + ".o");
                if (_compile.TryGetValue(output, out var existing) && existing.Name != source)
                {
                    throw new BuildException($"Two files make the same object: {existing.Name} and {source}");
                }
                _compile[output] = new Job
                {
                    Name = source,
                    Program = isC ? tools.CCompiler : tools.Compiler,
                    Arguments = $"-c \"{source}\" {(isC ? tools.CCompilerOptions : tools.CompilerOptions)} -MMD -MF \"{ObjectState.GetListPath(output)}\" -o \"{output}\"",
                    Folder = baseFolder,
                    Output = output
                };
                objects.Add(output);
            }
            return objects;
        }

        private Job GetLinkJob(BuildTarget target)
        {
            string script = target.IsKernel ? Path.Combine(target.SourceFolder, "link.ld") : Path.Combine(_commonFolder, @"Program\link.ld");
            string output = GetOutput(target);
            var tools = GetTools(target);
            var objects = target.Objects.Select(path => $"\"{Path.GetRelativePath(_objectsFolder, path)}\"");
            return new Job
            {
                Name = target.Name,
                Program = tools.Linker,
                Arguments = $"{tools.LinkerOptions} -T \"{script}\" -o \"{output}\" {string.Join(' ', objects)}",
                Folder = _objectsFolder,
                Output = output
            };
        }

        [GeneratedRegex(@"^#define SYSCALL_VERSION\s+(\w+)", RegexOptions.Multiline)]
        private static partial Regex SystemCallVersion();
    }
}
