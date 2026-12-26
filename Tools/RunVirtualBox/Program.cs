using System.ComponentModel;
using System.Text;

namespace RunVirtualBox
{
    /// <summary>
    /// Starts TediOS in a VirtualBox virtual machine (see Machine), and displays its log until the machine is turned off.
    /// </summary>
    internal static class Program
    {
        private const string HelpText = """
            RunVirtualBox: starts TediOS in a VirtualBox virtual machine, and displays its log.

            Usage: RunVirtualBox <directory for the files of the machine> [options]

              --from-disk      Starts from its hard disk, after "install" has put TediOS on it. The CD stays in the drive.
              --usb            Starts from the USB image, as a USB stick. With UEFI, because the BIOS of VirtualBox can not start from
                               one.
              --uefi           With UEFI instead of a BIOS.
              --nvme           The hard disk is an NVMe disk instead of a SATA disk. With UEFI, because the BIOS of VirtualBox can not
                               start from one.
              --cpus <n>       The number of processors, 4 if not given.
              --no-window      Does not open the screen of the machine.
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

        private static void Run(Options options)
        {
            if (!File.Exists(options.SourceImagePath))
            {
                throw new MachineException($"{options.SourceImagePath} does not exist, run Build.bat first.");
            }

            var machine = new Machine(options, new VirtualBox());
            Console.WriteLine($"Starting the virtual machine {options.Name}. Ctrl+C stops displaying its log, but not the machine.");
            machine.Start();
            ShowLog(options, machine);
            Console.WriteLine("\r\nThe virtual machine was turned off.");
        }

        /// <summary>Displays what the machine adds to the log, until it is turned off.</summary>
        private static void ShowLog(Options options, Machine machine)
        {
            using var log = new FileStream(options.LogPath, FileMode.OpenOrCreate, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete);
            byte[] buffer = new byte[4096];
            bool ended;
            do
            {
                ended = !machine.IsRunning();       //Before reading, to not miss the last part.
                for (int part = 0; part < 10; part++)
                {
                    int count;
                    while ((count = log.Read(buffer)) > 0)
                    {
                        Console.Write(Encoding.ASCII.GetString(buffer, 0, count));
                    }
                    if (ended)
                    {
                        break;
                    }
                    Thread.Sleep(100);
                }
            }
            while (!ended);
        }
    }
}
