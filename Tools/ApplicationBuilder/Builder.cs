using System.Diagnostics;
using System.Text.RegularExpressions;

namespace ApplicationBuilder
{
    /// <summary>
    /// Compiles and links the applications. Each file is compiled once, also when many applications use it, and only when something has
    /// changed (see ObjectState). The objects stay in the directory Obj, which can always be deleted. Assembling and linking take no
    /// time, so they are always done.
    /// </summary>
    internal sealed partial class Builder
    {
        private static readonly string[] KernelDirectories = ["Core", "Drivers", "FileSystems", "HyperV", "Network", "Desktop"];
        private static readonly string[] KernelLibraries = ["", "Crypto"];

        private readonly Toolchain _applicationTools;
        private readonly Toolchain _kernelTools;
        private readonly string _commonDirectory;
        private readonly string _objectsDirectory;
        private readonly string _systemDirectory;
        private readonly string _appsDirectory;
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
        }

        /// <param name="all">The targets are all applications that exist, others in FileSystem\Apps are deleted.</param>
        /// <param name="clean">Compiles everything again.</param>
        public void Build(List<BuildTarget> targets, bool all, bool clean)
        {
            var timer = Stopwatch.StartNew();
            DeleteApplications(targets, all);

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
        private void DeleteApplications(List<BuildTarget> targets, bool all)
        {
            Directory.CreateDirectory(_appsDirectory);
            if (all)
            {
                foreach (string application in Directory.GetFiles(_appsDirectory, "*.BXE"))
                {
                    File.Delete(application);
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

        /// <summary>The version comes from SysCall.H, so that Start.asm cannot get out of step with it.</summary>
        private string GetSystemCallVersion()
        {
            var match = SystemCallVersion().Match(File.ReadAllText(Path.Combine(_commonDirectory, "SysCall.H")));
            return match.Success ? match.Groups[1].Value : throw new BuildException("SysCall.H has no SYSCALL_VERSION.");
        }

        /// <summary>
        /// Finds all sources of a target. The objects with the start come first: they contain the header of the kernel or application.
        /// The others are by name, so that the same files always give exactly the same application.
        /// </summary>
        private void AddTarget(BuildTarget target, string version)
        {
            string directory = Path.Combine(_objectsDirectory, target.Name);
            Directory.CreateDirectory(directory);

            if (target.IsKernel)
            {
                AddAssembly(target, directory, "start", Path.Combine(target.SourceDirectory, @"Core\Start.asm"));
                AddAssembly(target, directory, "bios", Path.Combine(target.SourceDirectory, @"Core\BIOS.asm"));
                AddAssembly(target, directory, "apstart", Path.Combine(target.SourceDirectory, @"Core\ApStart.asm"));

                var objects = KernelDirectories.SelectMany(name => AddSources(_kernelTools, target.SourceDirectory, name, directory));
                target.Objects.AddRange(SortByName(objects.Concat(KernelLibraries.SelectMany(name => AddLibrary(_kernelTools, "KernelCommon", name)))));
            }
            else
            {
                //APPLICATIONFLAG_WINDOWS for an application with forms.
                int flags = target.Libraries.Contains("Forms", StringComparer.OrdinalIgnoreCase) ? 1 : 0;
                AddAssembly(target, directory, "start", Path.Combine(_commonDirectory, @"Application\Start.asm"),
                    $"-DSYSCALL_VERSION={version} -DAPPLICATION_FLAGS={flags} ");

                //From the directory Apps, so that errors say which application they are in.
                string apps = Path.GetDirectoryName(target.Directory)!;
                target.Objects.AddRange(SortByName(AddSources(_applicationTools, apps, Path.GetRelativePath(apps, target.SourceDirectory), directory)));

                string[] libraries = ["", @"Application\API", .. target.Libraries];
                target.Objects.AddRange(SortByName(libraries.SelectMany(name => AddLibrary(_applicationTools, "Common", name))));
            }
        }

        private static IEnumerable<string> SortByName(IEnumerable<string> paths)
        {
            return paths.OrderBy(Path.GetFileName, StringComparer.OrdinalIgnoreCase);
        }

        private void AddAssembly(BuildTarget target, string directory, string name, string source, string defines = "")
        {
            var tools = GetTools(target);
            string output = Path.Combine(directory, name + ".obj");
            _assemble.Add(new Job
            {
                Name = source,
                Executable = tools.Assembler,
                Arguments = $"{tools.AssemblerOptions} {defines}-o \"{output}\" \"{source}\"",
                Directory = target.SourceDirectory,
                Output = output
            });
            target.Objects.Add(output);
        }

        private Toolchain GetTools(BuildTarget target)
        {
            return target.IsKernel ? _kernelTools : _applicationTools;
        }

        /// <summary>
        /// A directory in Common, or Common itself without a name. All applications share its objects. The kernel has others, which do not
        /// use the registers of the FPU and SSE.
        /// </summary>
        private IEnumerable<string> AddLibrary(Toolchain tools, string objectDirectory, string name)
        {
            string directory = Path.Combine(_objectsDirectory, objectDirectory, name);
            Directory.CreateDirectory(directory);
            return AddSources(tools, _commonDirectory, name, directory);
        }

        /// <summary>Adds the sources in a directory, and returns their objects.</summary>
        /// <param name="baseDirectory">Where the compiler runs: __FILE__ and errors have the path from there.</param>
        private List<string> AddSources(Toolchain tools, string baseDirectory, string subDirectory, string objectDirectory)
        {
            var objects = new List<string>();
            foreach (string path in Directory.GetFiles(Path.Combine(baseDirectory, subDirectory)))
            {
                string extension = Path.GetExtension(path);
                bool isC = extension == ".c";
                if (!extension.Equals(".cpp", StringComparison.OrdinalIgnoreCase) && extension != ".S" && !isC)
                {
                    continue;
                }
                string source = Path.GetRelativePath(baseDirectory, path);
                string output = Path.Combine(objectDirectory, Path.GetFileNameWithoutExtension(path) + ".o");
                if (_compile.TryGetValue(output, out var existing) && existing.Name != source)
                {
                    throw new BuildException($"Two files make the same object: {existing.Name} and {source}");
                }
                _compile[output] = new Job
                {
                    Name = source,
                    Executable = isC ? tools.CCompiler : tools.Compiler,
                    Arguments = $"-c \"{source}\" {(isC ? tools.CCompilerOptions : tools.CompilerOptions)} -MMD -MF \"{ObjectState.GetListPath(output)}\" -o \"{output}\"",
                    Directory = baseDirectory,
                    Output = output
                };
                objects.Add(output);
            }
            return objects;
        }

        private Job GetLinkJob(BuildTarget target)
        {
            string script = target.IsKernel ? Path.Combine(target.SourceDirectory, "link.ld") : Path.Combine(_commonDirectory, @"Application\link.ld");
            string output = GetOutput(target);
            var tools = GetTools(target);
            var objects = target.Objects.Select(path => $"\"{Path.GetRelativePath(_objectsDirectory, path)}\"");
            return new Job
            {
                Name = target.Name,
                Executable = tools.Linker,
                Arguments = $"{tools.LinkerOptions} -T \"{script}\" -o \"{output}\" {string.Join(' ', objects)}",
                Directory = _objectsDirectory,
                Output = output
            };
        }

        [GeneratedRegex(@"^#define SYSCALL_VERSION\s+(\w+)", RegexOptions.Multiline)]
        private static partial Regex SystemCallVersion();
    }
}
