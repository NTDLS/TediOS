using System.Diagnostics;

namespace RunHyperV
{
    /// <summary>
    /// Runs the commands of Hyper-V, like Start-VM. They only exist in PowerShell, so this keeps one open and gives it a line for
    /// each call. Starting it takes half a second, a command after that almost nothing.
    /// </summary>
    internal sealed class HyperV : IDisposable
    {
        //What a line of the answer starts with.
        private const char ValueMark = '=';
        private const char ErrorMark = '!';
        private const string EndOfAnswer = ".";

        private readonly Process _powerShell;

        public static bool IsInstalled => Directory.Exists(
            Path.Combine(Environment.SystemDirectory, @"WindowsPowerShell\v1.0\Modules\Hyper-V"));

        public HyperV()
        {
            //With "-Command -" it reads the commands from its input.
            _powerShell = Process.Start(new ProcessStartInfo("powershell.exe", "-NoProfile -NonInteractive -Command -")
            {
                CreateNoWindow = true,
                RedirectStandardInput = true,
                RedirectStandardOutput = true
            })!;
            Run("$ErrorActionPreference = 'Stop'", "$ProgressPreference = 'SilentlyContinue'");
        }

        /// <summary>PowerShell ends when it has no more input.</summary>
        public void Dispose()
        {
            _powerShell.StandardInput.Close();
            _powerShell.Dispose();
        }

        /// <summary>Runs the commands in this order. The first that fails ends it, with an exception.</summary>
        public void Run(params string[] commands)
        {
            Send(string.Join("; ", commands.Select(command => $"[void]({command})")));
        }

        /// <summary>Returns the value of each expression as text, "" if there is none.</summary>
        public string[] Get(params string[] expressions)
        {
            var lines = Send(string.Join("; ", expressions.Select(expression => $"'{ValueMark}' + ({expression})")));
            return lines.Where(line => line.StartsWith(ValueMark)).Select(line => line[1..]).ToArray();
        }

        /// <summary>Puts a text in quotes, for a command.</summary>
        public static string Quote(string text)
        {
            return $"'{text.Replace("'", "''")}'";
        }

        /// <summary>Returns the lines of the answer.</summary>
        private List<string> Send(string commands)
        {
            _powerShell.StandardInput.WriteLine(
                $"try {{ {commands} }} catch {{ '{ErrorMark}' + $_.Exception.Message }}; '{EndOfAnswer}'");
            _powerShell.StandardInput.Flush();

            var lines = new List<string>();
            string? line;
            while ((line = _powerShell.StandardOutput.ReadLine()) != EndOfAnswer)
            {
                lines.Add(line ?? throw new MachineException("PowerShell has ended, so Hyper-V can not be used."));
            }
            int error = lines.FindIndex(text => text.StartsWith(ErrorMark));
            if (error >= 0)
            {
                throw new MachineException(string.Join(' ', lines.Skip(error)).TrimStart(ErrorMark).Trim());
            }
            return lines;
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
