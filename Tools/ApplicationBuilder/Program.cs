namespace ApplicationBuilder
{
    /// <summary>
    /// Builds the kernel and applications of TediOS, for Source\Common\BuildApplication.bat and for Build.bat in the root. See Builder
    /// for how.
    /// </summary>
    internal static class Program
    {
        private const string HelpText = """
            ApplicationBuilder: compiles the kernel, applications and libraries of TediOS.

            Usage: ApplicationBuilder <directory of TediOS> <list> [--all] [--clean]

            The list is a text file with a line for each application: "directory" NAME [directories in Common that it also uses].
            Kernel is the kernel, together with all drivers in Source\Drivers. The list is deleted.
            Every directory in Common with sources is a library, all of them are always built.

              --all      The list has every application. Others in FileSystem do not exist anymore, and are deleted.
              --clean    Compiles everything again.

            The compilers come from the variables that Source\Common\Toolchain.bat sets.

            Exit codes: 0 done, 1 failed.
            """;

        private static int Main(string[] args)
        {
            string[] options = args.Skip(2).ToArray();
            if (args.Length < 2 || options.Except(["--all", "--clean"]).Any())
            {
                Console.WriteLine(HelpText);
                return 1;
            }

            //Two builds at the same time would delete each other's files.
            using var mutex = new Mutex(false, @"Local\TediOS-Build");
            WaitForOtherBuild(mutex);
            try
            {
                var targets = File.ReadAllLines(args[1]).Select(BuildTarget.Parse).ToList();
                var builder = new Builder(Path.GetFullPath(args[0]), Toolchain.FromEnvironment("CFLAGS"),
                    Toolchain.FromEnvironment("KERNEL_CFLAGS"), Toolchain.FromEnvironment("DRIVER_CFLAGS"));
                builder.Build(targets, options.Contains("--all"), options.Contains("--clean"));
                return 0;
            }
            catch (Exception ex) when (ex.GetBaseException() is BuildException or IOException or UnauthorizedAccessException)
            {
                //What Parallel runs puts the exception in another one.
                Console.Error.WriteLine();
                Console.Error.WriteLine($"*** BUILD FAILED *** {ex.GetBaseException().Message}");
                return 1;
            }
            finally
            {
                mutex.ReleaseMutex();
                File.Delete(args[1]);
            }
        }

        private static void WaitForOtherBuild(Mutex mutex)
        {
            try
            {
                if (!mutex.WaitOne(0))
                {
                    Console.WriteLine("Waiting for another build...");
                    mutex.WaitOne();
                }
            }
            catch (AbandonedMutexException)
            {
                //The other build was stopped. This one has the mutex now.
            }
        }
    }

    /// <summary>The build can not go on. The message says why.</summary>
    internal sealed class BuildException : Exception
    {
        public BuildException(string message)
            : base(message)
        {
        }
    }
}
