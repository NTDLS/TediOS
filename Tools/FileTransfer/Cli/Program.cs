using FileTransfer.Protocol;

namespace FileTransfer.Cli
{
    /// <summary>
    /// tft: copies files to and from TediOS, for scripts and builds. It connects to FILESERV, runs one command, or a
    /// script of them on the same connection, and ends with an exit code that says how it went (see ExitCode).
    /// </summary>
    internal static class Program
    {
        private const string HelpText = """
            tft: copies files to and from TediOS, which runs fileserv.

            Usage: tft [options] <command> [arguments]

            Commands:
              disks                        The disks, with their free space.
              ls <directory|pattern>          What is in a directory. Also: dir.
              info <path>                  About one file, directory or disk.
              get <remote...> [local]      Downloads, to the current directory without a local path. -r for directories.
              put <local...> <remote>      Uploads. -r for directories.
              mkdir <directory...>            Creates directories, and the directories they are in. Also: md.
              rm <path...>                 Deletes. -r for directories. Also: del.
              mv <from...> <to>            Moves or renames on TediOS. Also: move, ren.
              cp <from...> <to>            Copies on TediOS. -r for directories. Also: copy.
              hash <file...>               The SHA1 of files on TediOS, worked out by TediOS.
              sysinfo                      The address, CPUs, memory and uptime of TediOS.
              script <file|->              Runs the commands in a file, or from the input with -, one per line, on
                                           one connection. # starts a comment. The first error ends it.
              help                         This text.

            Options:
              -s, --server <host[:port]>   The TediOS system. Or set TEDIOS_SERVER.
                  --port <port>            The port of fileserv, 2424 if not given.
              -p, --password <password>    The password that fileserv was started with. Or set TEDIOS_PASSWORD.
              -r, --recursive              Directories too, with everything in them.
              -y, --replace                Replaces what is there already.
              -n, --skip-existing          Skips what is there already.
                  --verify                 Compares the SHA1 on both sides after each file.
              -f, --force                  rm: no error for what is not there.
              -q, --quiet                  Only errors, and what was asked for (lists, hashes).
              --                           Everything after it is a name, even if it starts with -.

            Paths on TediOS start with a disk, like C:\APPS\NOTES.TXT, and / works for \. * and ? work in the last
            part of a path, on both sides. Without -y or -n, something that is there already is an error. A path that
            ends with \ or /, or a directory that is there, gets what is copied into it; directories are created as needed.

            Exit codes: 0 done, 1 wrong usage, 2 failed, 3 could not connect, 130 cancelled with Ctrl+C.

            Examples:
              tft -s 192.168.1.50 put -r -y Build\Apps C:\APPS
              tft -s tedios:2424 -p secret get --verify C:\LOGS\*.TXT logs\
              tft -s 192.168.1.50 script deploy.txt
            """;

        private static async Task<int> Main(string[] args)
        {
            using var cancel = new CancellationTokenSource();
            Console.CancelKeyPress += (sender, e) =>
            {
                e.Cancel = true;    //The transfer ends between two chunks, and tft with ExitCode.Cancelled.
                cancel.Cancel();
            };

            var output = new Output();
            try
            {
                var line = CommandLine.Parse(args);
                if (line.Help || line.Command == "help")
                {
                    Console.WriteLine(HelpText);
                    return ExitCode.Success;
                }
                if (line.Command == null)
                {
                    Console.WriteLine(HelpText);
                    return ExitCode.Usage;
                }
                Commands.CheckKnown(line.Command);
                output.Quiet = line.Quiet;
                (string host, int port) = GetServer(line);
                string? password = line.Password ?? Environment.GetEnvironmentVariable("TEDIOS_PASSWORD");

                TediConnection connection;
                try
                {
                    connection = await TediConnection.ConnectAsync(host, port, password, cancel.Token);
                }
                catch (Exception ex) when (ex is not OperationCanceledException)
                {
                    output.Error($"Could not connect to {host}:{port}: {ex.Message}");
                    return ExitCode.Connect;
                }
                await using (connection)
                {
                    return await new Commands(connection, output, cancel.Token).RunAsync(line);
                }
            }
            catch (UsageException ex)
            {
                output.Error(ex.Message);
                return ExitCode.Usage;
            }
            catch (OperationCanceledException)
            {
                output.Error("Cancelled.");
                return ExitCode.Cancelled;
            }
        }

        /// <summary>From --server and --port, or else TEDIOS_SERVER, which can have the port after a colon.</summary>
        private static (string Host, int Port) GetServer(CommandLine line)
        {
            string? server = line.Server ?? Environment.GetEnvironmentVariable("TEDIOS_SERVER");
            if (string.IsNullOrWhiteSpace(server))
            {
                throw new UsageException("Name the TediOS system with --server, or set TEDIOS_SERVER.");
            }
            server = server.Trim();
            int port = ProtocolInfo.DefaultPort;
            int colon = server.LastIndexOf(':');
            if (colon > 0)
            {
                port = CommandLine.ParsePort(server[(colon + 1)..]);
                server = server[..colon];
            }
            return (server, line.Port ?? port);
        }
    }
}
