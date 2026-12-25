namespace ApplicationBuilder
{
    /// <summary>
    /// The compilers, linker and assembler, with the full path of each. The kernel, its drivers and the applications have different options for the compiler.
    /// </summary>
    internal sealed record Toolchain(
        string Compiler, string CompilerOptions, string CCompiler, string CCompilerOptions,
        string Linker, string LinkerOptions, string Assembler, string AssemblerOptions, string Archiver, string Stripper, string CompilerLibrary)
    {
        /// <summary>From the variables that Source\Common\Toolchain.bat sets.</summary>
        /// <param name="compilerOptions">The variable with the options: CFLAGS, KERNEL_CFLAGS or DRIVER_CFLAGS.</param>
        public static Toolchain FromEnvironment(string compilerOptions)
        {
            string cCompiler = FindApplication("GCC");
            return new Toolchain(
                FindApplication("GXX"), GetVariable(compilerOptions),
                cCompiler, GetVariable("C_FLAGS"),
                FindApplication("LD"), GetVariable("LDFLAGS"),
                FindApplication("NASM_EXE"), GetVariable("NASMFLAGS"),
                FindApplication("AR"), FindApplication("STRIP"),
                FindCompilerLibrary(cCompiler));
        }

        /// <summary>
        /// libgcc.a, which comes with the compiler: functions that it calls for what the CPU has no instruction for, like multiplying
        /// complex numbers. There is another one for a kernel, in no-red-zone.
        /// </summary>
        private static string FindCompilerLibrary(string compiler)
        {
            string directory = Path.GetFullPath(Path.Combine(Path.GetDirectoryName(compiler)!, @"..\lib\gcc"));
            return Directory.EnumerateFiles(directory, "libgcc.a", SearchOption.AllDirectories)
                .FirstOrDefault(path => Path.GetFileName(Path.GetDirectoryName(path)) != "no-red-zone")
                ?? throw new BuildException($"There is no libgcc.a in {directory}.");
        }

        private static string GetVariable(string name)
        {
            return Environment.GetEnvironmentVariable(name)
                ?? throw new BuildException($"The variable {name} is missing, call Source\\Common\\Toolchain.bat first.");
        }

        /// <summary>The variable has the full path, or a name that is in one of the directories of PATH.</summary>
        private static string FindApplication(string variable)
        {
            string name = GetVariable(variable);
            string[] directories = GetVariable("PATH").Split(';', StringSplitOptions.RemoveEmptyEntries);
            return directories.Select(directory => Path.Combine(directory.Trim('"'), name)).FirstOrDefault(File.Exists)
                ?? throw new BuildException($"{name} was not found. Source\\Common\\Toolchain.bat says where it should be.");
        }
    }
}
