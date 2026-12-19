namespace ProgramBuilder
{
    /// <summary>
    /// The compilers, linker and assembler, with the full path of each. The kernel and the programs have different options.
    /// </summary>
    internal sealed record Toolchain(
        string Compiler, string CompilerOptions, string CCompiler, string CCompilerOptions,
        string Linker, string LinkerOptions, string Assembler, string AssemblerOptions)
    {
        /// <summary>From the variables that Source\Common\Toolchain.bat sets.</summary>
        /// <param name="prefix">For the variables with the options of the kernel: KERNEL_.</param>
        public static Toolchain FromEnvironment(string prefix = "")
        {
            return new Toolchain(
                FindProgram("GXX"), GetVariable(prefix + "CFLAGS"),
                FindProgram("GCC"), GetVariable("C_FLAGS"),
                FindProgram("LD"), GetVariable(prefix + "LDFLAGS"),
                FindProgram("NASM_EXE"), GetVariable(prefix + "NASMFLAGS"));
        }

        private static string GetVariable(string name)
        {
            return Environment.GetEnvironmentVariable(name)
                ?? throw new BuildException($"The variable {name} is missing, call Source\\Common\\Toolchain.bat first.");
        }

        /// <summary>The variable has the full path, or a name that is in one of the folders of PATH.</summary>
        private static string FindProgram(string variable)
        {
            string name = GetVariable(variable);
            string[] folders = GetVariable("PATH").Split(';', StringSplitOptions.RemoveEmptyEntries);
            return folders.Select(folder => Path.Combine(folder.Trim('"'), name)).FirstOrDefault(File.Exists)
                ?? throw new BuildException($"{name} was not found. Source\\Common\\Toolchain.bat says where it should be.");
        }
    }
}
