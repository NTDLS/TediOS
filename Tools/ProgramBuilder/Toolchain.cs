namespace ProgramBuilder
{
    /// <summary>
    /// The compilers, linker and assembler, with the full path of each. The kernel and the applications have different options for the compiler.
    /// </summary>
    internal sealed record Toolchain(
        string Compiler, string CompilerOptions, string CCompiler, string CCompilerOptions,
        string Linker, string LinkerOptions, string Assembler, string AssemblerOptions)
    {
        /// <summary>From the variables that Source\Common\Toolchain.bat sets.</summary>
        /// <param name="kernel">With the options for the kernel.</param>
        public static Toolchain FromEnvironment(bool kernel)
        {
            return new Toolchain(
                FindProgram("GXX"), GetVariable(kernel ? "KERNEL_CFLAGS" : "CFLAGS"),
                FindProgram("GCC"), GetVariable("C_FLAGS"),
                FindProgram("LD"), GetVariable("LDFLAGS"),
                FindProgram("NASM_EXE"), GetVariable("NASMFLAGS"));
        }

        private static string GetVariable(string name)
        {
            return Environment.GetEnvironmentVariable(name)
                ?? throw new BuildException($"The variable {name} is missing, call Source\\Common\\Toolchain.bat first.");
        }

        /// <summary>The variable has the full path, or a name that is in one of the directories of PATH.</summary>
        private static string FindProgram(string variable)
        {
            string name = GetVariable(variable);
            string[] folders = GetVariable("PATH").Split(';', StringSplitOptions.RemoveEmptyEntries);
            return folders.Select(folder => Path.Combine(folder.Trim('"'), name)).FirstOrDefault(File.Exists)
                ?? throw new BuildException($"{name} was not found. Source\\Common\\Toolchain.bat says where it should be.");
        }
    }
}
