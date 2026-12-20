using System.ComponentModel;
using System.Diagnostics;

namespace SendFile
{
    /// <summary>
    /// Sends a file to the application "comrecv" of TediOS, over a serial port of this PC or of a virtual machine.
    /// </summary>
    internal static class Program
    {
        private const string HelpText = """
            SendFile: sends a file to TediOS over a serial port. Start "comrecv" there.

            Usage: SendFile <file> [port]

            The port is COM1, COM2 and so on, or the name of the pipe of a virtual machine. Without it, the second serial
            port of a running virtual machine is used, and otherwise the only serial port of this system.

            Exit codes: 0 TediOS has saved the file, 1 it was not sent.
            """;

        private static async Task<int> Main(string[] args)
        {
            if (args.Length is < 1 or > 2)
            {
                Console.WriteLine(HelpText);
                return 1;
            }

            using var cancel = new CancellationTokenSource();
            Console.CancelKeyPress += (sender, e) =>
            {
                e.Cancel = true;    //FileSender first tells TediOS that the rest will not come.
                cancel.Cancel();
            };

            try
            {
                string path = Path.GetFullPath(args[0]);
                byte[] data = await File.ReadAllBytesAsync(path, cancel.Token);
                string portName = args.Length == 2 ? args[1] : Port.Find();

                Port port;
                try
                {
                    port = await Port.OpenAsync(portName, cancel.Token);
                }
                catch (FileNotFoundException)
                {
                    throw new IOException($"This system has no {portName}.");
                }
                catch (UnauthorizedAccessException) when (Port.IsSerialPort(portName))
                {
                    throw new IOException($"Another application is using {portName}.");
                }
                catch (UnauthorizedAccessException) when (!Environment.IsPrivilegedProcess)
                {
                    return await RunAsAdministratorAsync(path, portName);
                }

                using (port)
                {
                    Console.WriteLine($"Sending {Path.GetFileName(path)} ({data.Length:N0} bytes) to {portName}.");
                    Console.WriteLine("Waiting for TediOS, start \"comrecv\" there. Ctrl+C stops.");
                    await new FileSender(port.Stream, cancel.Token).SendAsync(data);
                }
                Console.WriteLine("Sent, TediOS has saved the file.");
                return 0;
            }
            catch (OperationCanceledException)
            {
                Console.Error.WriteLine("Cancelled.");
                return 1;
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or TimeoutException or Win32Exception)
            {
                Console.Error.WriteLine($"ERROR: {ex.Message}");
                return 1;
            }
        }

        /// <summary>Only administrators can use the pipes of Hyper-V.</summary>
        private static async Task<int> RunAsAdministratorAsync(string path, string portName)
        {
            Console.WriteLine("Hyper-V needs administrator rights, Windows will ask for your permission...");
            var start = new ProcessStartInfo(Environment.ProcessPath!) { UseShellExecute = true, Verb = "runas" };
            start.ArgumentList.Add(path);
            start.ArgumentList.Add(portName);
            using var process = Process.Start(start) ?? throw new IOException("Windows did not start SendFile again.");
            await process.WaitForExitAsync();
            Console.WriteLine(process.ExitCode == 0 ? "Sent." : "The file was not sent.");
            return process.ExitCode;
        }
    }
}
