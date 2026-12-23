using System.Diagnostics;

namespace RunVirtualBox
{
    /// <summary>Runs the commands of VirtualBox, with its VBoxManage.exe.</summary>
    internal sealed class VirtualBox
    {
        private const string FileName = "VBoxManage.exe";

        private readonly string _path;

        public VirtualBox()
        {
            string?[] directories =
            [
                Environment.GetEnvironmentVariable("VBOX_MSI_INSTALL_PATH"),        //Set by its installer.
                Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ProgramFiles), @"Oracle\VirtualBox")
            ];
            _path = directories
                .Where(directory => !string.IsNullOrEmpty(directory))
                .Select(directory => Path.Combine(directory!, FileName))
                .FirstOrDefault(File.Exists)
                ?? throw new MachineException("VirtualBox is not installed: https://www.virtualbox.org");
        }

        /// <summary>Runs one command, like "startvm". Returns what it displays. An exception if it fails.</summary>
        public string Run(params string[] arguments)
        {
            return TryRun(out string output, arguments) ? output : throw new MachineException(output.Trim());
        }

        /// <summary>The same, but returns false if it fails. The output is what went wrong then.</summary>
        public bool TryRun(out string output, params string[] arguments)
        {
            var start = new ProcessStartInfo(_path)
            {
                CreateNoWindow = true,
                RedirectStandardOutput = true,
                RedirectStandardError = true
            };
            foreach (string argument in arguments)
            {
                start.ArgumentList.Add(argument);
            }
            using var process = Process.Start(start)!;
            var errors = process.StandardError.ReadToEndAsync();        //Both at once, a full pipe would stop it.
            output = process.StandardOutput.ReadToEnd();
            process.WaitForExit();
            if (process.ExitCode == 0)
            {
                return true;
            }
            output = errors.Result;
            return false;
        }
    }

    /// <summary>Something about the machine went wrong. The message says what.</summary>
    internal sealed class MachineException : Exception
    {
        public MachineException(string message)
            : base(message)
        {
        }
    }
}
