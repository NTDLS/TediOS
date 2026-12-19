namespace FileTransfer.Test
{
    /// <summary>
    /// Tries everything FILESERV does, against a TediOS that runs it:
    ///     dotnet run --project Test -- &lt;host&gt; [port] [password] [--keep]
    /// It works in C:\TFTEST, which it deletes at the end, but for --keep. The exit code is the number of checks that
    /// failed.
    /// </summary>
    internal static class Program
    {
        private static async Task<int> Main(string[] args)
        {
            bool keep = args.Contains("--keep");
            args = args.Where(a => a != "--keep").ToArray();
            if (args.Length < 1)
            {
                Console.WriteLine("Usage: FileTransfer.Test <host> [port] [password] [--keep]");
                return 1;
            }
            string host = args[0];
            int port = args.Length > 1 ? int.Parse(args[1]) : Protocol.ProtocolInfo.DefaultPort;
            string? password = args.Length > 2 ? args[2] : null;

            var run = new TestRun(host, port, password, keep);
            await run.RunAsync();
            Console.WriteLine($"\n{run.Passed} passed, {run.Failed} failed.");
            return run.Failed;
        }
    }
}
