using System.ComponentModel;
using System.Diagnostics;
using System.Security.Principal;
using System.Text;

namespace RunHyperV
{
    /// <summary>
    /// Starts TediOS in a Hyper-V virtual machine (see Machine), and displays its log until the machine is turned off.
    ///
    /// Hyper-V requires administrator rights, so this starts a hidden copy of itself (--worker) that asks for them. It does the
    /// work and writes the log to a file, which this one displays. Members of the group "Hyper-V Administrators" are not asked.
    /// </summary>
    internal static class Program
    {
        private const string HelpText = """
            RunHyperV: starts TediOS in a Hyper-V virtual machine, and displays its log.

            Usage: RunHyperV <directory for the files of the machine> [options]

              --from-disk      Starts from its hard disk, after "install" has put TediOS on it. The CD stays in the drive.
              --cpus <n>       The number of processors, 4 if not given.
              --change-cd      Only gives the running machine the new CD, so that new applications can be used without starting
                               again.
              --no-window      Does not open the screen of the machine.
              --legacy-network Gives it the legacy network adapter, a DEC 21140, instead of the normal one.
              --name <name>    The name of the machine, TediOS if not given.

            The machine is created if it does not exist, and turned off first if it is running.
            Exit codes: 0 done, 1 failed.
            """;

        private static int Main(string[] args)
        {
            var options = Options.Parse(args);
            if (options == null)
            {
                Console.WriteLine(HelpText);
                return 1;
            }
            if (options.WorkerErrorPath != null)
            {
                return Work(options, options.WorkerErrorPath);
            }

            try
            {
                Run(options);
                return 0;
            }
            catch (Exception ex) when (ex is MachineException or IOException or UnauthorizedAccessException or Win32Exception)
            {
                Console.Error.WriteLine($"ERROR: {ex.Message}");
                return 1;
            }
        }

        /// <summary>What the hidden copy does.</summary>
        private static int Work(Options options, string errorPath)
        {
            try
            {
                using var machine = new Machine(options);
                if (options.ChangeCD)
                {
                    machine.ChangeCD();
                }
                else
                {
                    machine.Start();
                    machine.SaveLog();
                }
                return 0;
            }
            catch (Exception ex)
            {
                File.WriteAllText(errorPath, ex.Message);       //Nobody can see this window.
                return 1;
            }
        }

        private static void Run(Options options)
        {
            if (!HyperV.IsInstalled)
            {
                throw new MachineException("Hyper-V is not installed. Turn on \"Hyper-V\" in \"Turn Windows features on or off\".");
            }
            if (!File.Exists(options.SourceCDPath))
            {
                throw new MachineException($"{options.SourceCDPath} does not exist, run Build.bat first.");
            }

            string errorPath = Path.Combine(Path.GetTempPath(), $"RunHyperV-{Guid.NewGuid()}.txt");
            if (!options.ChangeCD)
            {
                Machine.OpenLog(options, FileMode.Create, FileAccess.Write).Dispose();      //Not the log of the previous run.
            }
            using var worker = StartWorker(options, errorPath);
            if (!options.ChangeCD)
            {
                Console.WriteLine($"Starting the virtual machine {options.Name}. Ctrl+C stops displaying its log, but not the machine.");
                ShowLog(options, worker);
            }
            worker.WaitForExit();

            if (worker.ExitCode != 0)
            {
                string error = File.Exists(errorPath) ? File.ReadAllText(errorPath) : "The virtual machine could not be started.";
                File.Delete(errorPath);
                throw new MachineException(error);
            }
            Console.WriteLine(options.ChangeCD
                ? $"The virtual machine {options.Name} has the new CD in drive D:."
                : "\r\nThe virtual machine was turned off.");
        }

        private static Process StartWorker(Options options, string errorPath)
        {
            var start = new ProcessStartInfo(Environment.ProcessPath!)
            {
                UseShellExecute = true,
                WindowStyle = ProcessWindowStyle.Hidden
            };
            foreach (string argument in options.GetWorkerArguments(errorPath))
            {
                start.ArgumentList.Add(argument);
            }
            if (!CanUseHyperV())
            {
                Console.WriteLine("Hyper-V needs administrator rights, Windows will ask for your permission...");
                start.Verb = "runas";
            }
            return Process.Start(start)!;
        }

        private static bool CanUseHyperV()
        {
            using var identity = WindowsIdentity.GetCurrent();
            var user = new WindowsPrincipal(identity);
            return user.IsInRole(new SecurityIdentifier(WellKnownSidType.BuiltinAdministratorsSid, null))
                || user.IsInRole(new SecurityIdentifier("S-1-5-32-578"));       //Hyper-V Administrators.
        }

        /// <summary>Displays what the worker adds to the log, until it ends.</summary>
        private static void ShowLog(Options options, Process worker)
        {
            using var log = Machine.OpenLog(options, FileMode.Open, FileAccess.Read);
            byte[] buffer = new byte[4096];
            bool ended;
            do
            {
                ended = worker.HasExited;       //Before reading, to not miss the last part.
                int count;
                while ((count = log.Read(buffer)) > 0)
                {
                    Console.Write(Encoding.ASCII.GetString(buffer, 0, count));
                }
                Thread.Sleep(100);
            }
            while (!ended);
        }
    }
}
