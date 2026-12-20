using FileTransfer.Protocol;

namespace FileTransfer.Cli
{
    /// <summary>Runs the commands of tft on one connection. Transfers.cs has get and put.</summary>
    internal sealed partial class Commands
    {
        private static readonly Dictionary<string, string> Usages = new()
        {
            ["disks"] = "disks",
            ["ls"] = "ls <directory|pattern>",
            ["info"] = "info <path>",
            ["get"] = "get [-r] [-y|-n] [--verify] <remote...> [local]",
            ["put"] = "put [-r] [-y|-n] [--verify] <local...> <remote>",
            ["mkdir"] = "mkdir <directory...>",
            ["rm"] = "rm [-r] [-f] <path...>",
            ["mv"] = "mv [-y|-n] <from...> <to>",
            ["cp"] = "cp [-r] [-y|-n] <from...> <to>",
            ["hash"] = "hash <file...>",
            ["sysinfo"] = "sysinfo",
            ["script"] = "script <file|->",
        };

        private static readonly Dictionary<string, string> Aliases = new()
        {
            ["dir"] = "ls",
            ["md"] = "mkdir",
            ["del"] = "rm",
            ["move"] = "mv",
            ["ren"] = "mv",
            ["copy"] = "cp",
        };

        private readonly TediConnection _connection;
        private readonly Output _output;
        private readonly CancellationToken _cancel;
        private bool _inScript;

        public Commands(TediConnection connection, Output output, CancellationToken cancel)
        {
            _connection = connection;
            _output = output;
            _cancel = cancel;
        }

        public static void CheckKnown(string command)
        {
            if (!Usages.ContainsKey(Canonical(command)))
            {
                throw new UsageException($"There is no command \"{command}\": tft help lists them.");
            }
        }

        /// <summary>Runs a command and says what went wrong, if anything. Returns the exit code.</summary>
        public async Task<int> RunAsync(CommandLine line)
        {
            try
            {
                await ExecuteAsync(line);
                return ExitCode.Success;
            }
            catch (UsageException ex)
            {
                _output.Error(ex.Message);
                return ExitCode.Usage;
            }
            catch (OperationCanceledException)
            {
                _output.Error("Cancelled.");
                return ExitCode.Cancelled;
            }
            catch (Exception ex)
            {
                _output.Error(ex.Message);
                return ExitCode.Failed;
            }
        }

        private static string Canonical(string command) => Aliases.TryGetValue(command, out var name) ? name : command;

        private async Task ExecuteAsync(CommandLine line)
        {
            var args = line.Arguments;
            switch (Canonical(line.Command!))
            {
                case "disks":
                    Need(line, 0, 0);
                    await DisksAsync();
                    break;
                case "ls":
                    Need(line, 1, 1);
                    await ListAsync(args[0]);
                    break;
                case "info":
                    Need(line, 1, 1);
                    await InfoAsync(args[0]);
                    break;
                case "get":
                    Need(line, 1);
                    await GetAsync(line);
                    break;
                case "put":
                    Need(line, 2);
                    await PutAsync(line);
                    break;
                case "mkdir":
                    Need(line, 1);
                    foreach (string path in args.Select(RemotePaths.Normalize).ToList())
                    {
                        await MakeDirectoryAsync(path);
                    }
                    break;
                case "rm":
                    Need(line, 1);
                    await DeleteAsync(line);
                    break;
                case "mv":
                    Need(line, 2);
                    await MoveOrCopyAsync(line, false);
                    break;
                case "cp":
                    Need(line, 2);
                    await MoveOrCopyAsync(line, true);
                    break;
                case "hash":
                    Need(line, 1);
                    await HashAsync(args);
                    break;
                case "sysinfo":
                    Need(line, 0, 0);
                    await SystemAsync();
                    break;
                case "script":
                    Need(line, 1, 1);
                    await ScriptAsync(args[0]);
                    break;
            }
        }

        private static void Need(CommandLine line, int min, int max = int.MaxValue)
        {
            if (line.Arguments.Count < min || line.Arguments.Count > max)
            {
                throw new UsageException("Usage: tft " + Usages[Canonical(line.Command!)]);
            }
        }

        // ------------------------------------------------------------------------------------------------------------

        private async Task DisksAsync()
        {
            foreach (var disk in await _connection.ListDisksAsync(_cancel))
            {
                _output.Data($"{disk.Root,-4}{disk.TypeName,-10}{Format.Size(disk.Free),10} free of {Format.Size(disk.Capacity)}{(disk.ReadOnly ? ", read-only" : "")}");
            }
        }

        /// <summary>A directory, a file, or what a pattern matches: directories first, then by name.</summary>
        private async Task ListAsync(string raw)
        {
            string path = RemotePaths.Normalize(raw);
            IEnumerable<RemoteEntry> entries;
            if (!RemotePath.IsRoot(path) && Wildcard.Has(RemotePath.GetName(path)))
            {
                entries = (await ExpandRemoteAsync(raw)).Select(i => i.Entry);
            }
            else
            {
                var info = RemotePath.IsRoot(path) ? null : await WithPath(path, () => _connection.GetInfoAsync(path, _cancel));
                entries = info == null || info.IsDirectory ? await WithPath(path, () => _connection.ListAsync(path, _cancel)) : new[] { info };
            }

            var sorted = entries.OrderBy(e => !e.IsDirectory).ThenBy(e => e.Name, StringComparer.OrdinalIgnoreCase).ToList();
            foreach (var entry in sorted)
            {
                string size = entry.IsDirectory ? "<DIR>" : entry.Size.ToString();
                _output.Data($"{entry.Modified?.ToString("yyyy-MM-dd HH:mm") ?? "",-16}  {size,12}  {entry.Name}");
            }
            var files = sorted.Where(e => !e.IsDirectory).ToList();
            _output.Info($"{Format.Count(files.Count, "file")} ({Format.Size(files.Sum(e => (long)e.Size))}), {Format.Count(sorted.Count - files.Count, "directory")}");
        }

        private async Task InfoAsync(string raw)
        {
            string path = RemotePaths.Normalize(raw);
            if (RemotePath.IsRoot(path))
            {
                var disk = (await _connection.ListDisksAsync(_cancel)).FirstOrDefault(d => d.Letter == path[0])
                    ?? throw new RemoteException(RemoteError.NoDisk, $"There is no disk {path}");
                _output.Data($"Path:      {disk.Root}");
                _output.Data($"Type:      {disk.TypeName}");
                _output.Data($"Capacity:  {Format.Bytes(disk.Capacity)}");
                _output.Data($"Free:      {Format.Bytes(disk.Free)}");
                _output.Data($"Read-only: {(disk.ReadOnly ? "yes" : "no")}");
                return;
            }
            var info = await WithPath(path, () => _connection.GetInfoAsync(path, _cancel));
            _output.Data($"Path:      {path}");
            _output.Data($"Type:      {(info.IsDirectory ? "Directory" : "File")}");
            if (!info.IsDirectory)
            {
                _output.Data($"Size:      {Format.Bytes(info.Size)}");
            }
            _output.Data($"Created:   {Format.Time(info.Created)}");
            _output.Data($"Modified:  {Format.Time(info.Modified)}");
            _output.Data($"Read-only: {(info.IsReadOnly ? "yes" : "no")}");
        }

        /// <summary>Creates a directory and the directories it is in, as needed. A directory that is there is fine.</summary>
        private async Task MakeDirectoryAsync(string path)
        {
            if (RemotePath.IsRoot(path))
            {
                return;
            }
            var info = await _connection.TryGetInfoAsync(path, _cancel);
            if (info != null)
            {
                if (!info.IsDirectory)
                {
                    throw new RemoteException(RemoteError.NotDirectory, $"{path} is a file, not a directory.");
                }
                return;
            }
            await MakeDirectoryAsync(RemotePath.GetParent(path));
            await WithPath(path, () => _connection.CreateDirectoryAsync(path, _cancel));
            _output.Info($"Created {path}");
        }

        private async Task DeleteAsync(CommandLine line)
        {
            foreach (string raw in line.Arguments)
            {
                IReadOnlyList<RemoteItem> items;
                try
                {
                    items = await ExpandRemoteAsync(raw);
                }
                catch (RemoteException ex) when (line.Force && ex.Code is RemoteError.NotFound or RemoteError.PathNotFound)
                {
                    continue;
                }
                foreach (var item in items)
                {
                    if (item.Entry.IsDirectory && !line.Recursive)
                    {
                        throw new RemoteException(RemoteError.IsDirectory, $"{item.Path} is a directory: rm -r deletes it with everything in it.");
                    }
                    await WithPath(item.Path, () => _connection.DeleteAsync(item.Path, _cancel));
                    _output.Info($"Deleted {item.Path}");
                }
            }
        }

        /// <summary>
        /// mv and cp: one thing to a new name, or into a directory. Into a directory when the target is one, ends with \, or
        /// when there are several sources.
        /// </summary>
        private async Task MoveOrCopyAsync(CommandLine line, bool copy)
        {
            var args = line.Arguments;
            string dest = RemotePaths.Normalize(args[^1]);
            var sources = new List<RemoteItem>();
            bool many = args.Count > 2;
            foreach (string raw in args.Take(args.Count - 1))
            {
                sources.AddRange(await ExpandRemoteAsync(raw));
                many |= Wildcard.Has(raw);
            }
            var destInfo = RemotePath.IsRoot(dest) ? null : await _connection.TryGetInfoAsync(dest, _cancel);
            bool into = RemotePath.IsRoot(dest) || destInfo?.IsDirectory == true || many || RemotePaths.EndsWithSeparator(args[^1]);
            if (into)
            {
                await MakeDirectoryAsync(dest);
            }
            else
            {
                await MakeDirectoryAsync(RemotePath.GetParent(dest));
            }

            foreach (var item in sources)
            {
                string target = into ? RemotePath.Combine(dest, item.Entry.Name) : dest;
                if (copy && item.Entry.IsDirectory && !line.Recursive)
                {
                    throw new RemoteException(RemoteError.IsDirectory, $"{item.Path} is a directory: cp -r copies it with everything in it.");
                }
                bool sameName = string.Equals(item.Path, target, StringComparison.OrdinalIgnoreCase);
                if (sameName && copy)
                {
                    throw new RemoteException(RemoteError.Exists, $"{item.Path} cannot be copied onto itself.");
                }
                if (!sameName && !await ClearRemoteAsync(target, line))
                {
                    continue;
                }
                if (copy)
                {
                    await WithPath(item.Path, () => _connection.CopyAsync(item.Path, target, _cancel));
                }
                else
                {
                    await WithPath(item.Path, () => _connection.MoveAsync(item.Path, target, _cancel));
                }
                _output.Info($"{(copy ? "Copied" : "Moved")} {item.Path} to {target}");
            }
        }

        /// <summary>
        /// For a target on TediOS that may be there already. True to go on: it is not there, or -y deleted it. False to
        /// skip it, for -n. Without either, an error.
        /// </summary>
        private async Task<bool> ClearRemoteAsync(string target, CommandLine line)
        {
            if (await _connection.TryGetInfoAsync(target, _cancel) == null)
            {
                return true;
            }
            if (line.SkipExisting)
            {
                _output.Info($"Skipped {target}: it is there already");
                return false;
            }
            if (!line.Replace)
            {
                throw new RemoteException(RemoteError.Exists, $"{target} is there already: -y replaces it, -n skips it.");
            }
            await WithPath(target, () => _connection.DeleteAsync(target, _cancel));
            return true;
        }

        /// <summary>Like sha1sum: the hash, two spaces, the path.</summary>
        private async Task HashAsync(IEnumerable<string> paths)
        {
            foreach (string raw in paths)
            {
                foreach (var item in await ExpandRemoteAsync(raw))
                {
                    if (item.Entry.IsDirectory)
                    {
                        if (Wildcard.Has(raw))
                        {
                            continue;
                        }
                        throw new RemoteException(RemoteError.IsDirectory, $"{item.Path} is a directory.");
                    }
                    byte[] hash = await WithPath(item.Path, () => _connection.HashAsync(item.Path, _cancel));
                    _output.Data($"{Convert.ToHexStringLower(hash)}  {item.Path}");
                }
            }
        }

        private async Task SystemAsync()
        {
            var system = await _connection.GetSystemAsync(_cancel);
            _output.Data($"Server:    {_connection.ServerName}, protocol {_connection.ServerVersion}");
            _output.Data($"Address:   {system.Ip}");
            _output.Data($"CPUs:      {system.Cpus}");
            _output.Data($"Memory:    {Format.Size(system.MemoryUsedBytes)} of {Format.Size(system.MemoryBytes)} used");
            _output.Data($@"Uptime:    {system.Uptime:d\.hh\:mm\:ss}");
            _output.Data($"Clients:   {system.Clients}");
            _output.Data($"SysCalls:  version {system.SysCallVersion}");
        }

        /// <summary>One command per line, on this connection. Errors say the file and line; the first one ends it.</summary>
        private async Task ScriptAsync(string source)
        {
            if (_inScript)
            {
                throw new UsageException("A script cannot run another script.");
            }
            string name = source == "-" ? "input" : Path.GetFileName(source);
            string[] lines = source == "-" ? Console.In.ReadToEnd().Split('\n') : await File.ReadAllLinesAsync(source, _cancel);
            bool quiet = _output.Quiet;
            _inScript = true;
            try
            {
                for (int i = 0; i < lines.Length; i++)
                {
                    string text = lines[i].Trim();
                    if (text.Length == 0 || text.StartsWith('#'))
                    {
                        continue;
                    }
                    _output.ErrorPrefix = $"{name}({i + 1}): ";
                    var line = CommandLine.Parse(CommandLine.Split(text));
                    if (line.HasConnectionOptions)
                    {
                        throw new UsageException("--server, --port and --password go on the command line of tft, not in a script.");
                    }
                    if (line.Command == null || line.Help || line.Command == "help")
                    {
                        throw new UsageException("Every line of a script is a command, like put -r Apps C:\\APPS.");
                    }
                    CheckKnown(line.Command);
                    _output.Quiet = quiet || line.Quiet;
                    _output.Info("> " + text);
                    await ExecuteAsync(line);
                    _output.Quiet = quiet;
                }
                _output.ErrorPrefix = "";
            }
            finally
            {
                _output.Quiet = quiet;
                _inScript = false;
            }
        }

        // ------------------------------------------------------------------------------------------------------------

        /// <summary>What a path names on TediOS: itself, or what the wildcards in its last part match, sorted by name.</summary>
        private async Task<IReadOnlyList<RemoteItem>> ExpandRemoteAsync(string raw)
        {
            string path = RemotePaths.Normalize(raw);
            if (RemotePath.IsRoot(path))
            {
                return new[] { new RemoteItem(path, new RemoteEntry(path[..1], RemoteAttributes.Used | RemoteAttributes.Directory, 0, null, null)) };
            }
            string name = RemotePath.GetName(path);
            string directory = RemotePath.GetParent(path);
            if (Wildcard.Has(directory))
            {
                throw new UsageException($"{raw}: * and ? only work in the last part of a path.");
            }
            if (!Wildcard.Has(name))
            {
                return new[] { new RemoteItem(path, await WithPath(path, () => _connection.GetInfoAsync(path, _cancel))) };
            }
            var items = (await WithPath(directory, () => _connection.ListAsync(directory, _cancel)))
                .Where(e => Wildcard.Matches(name, e.Name))
                .OrderBy(e => e.Name, StringComparer.OrdinalIgnoreCase)
                .Select(e => new RemoteItem(RemotePath.Combine(directory, e.Name), e))
                .ToList();
            if (items.Count == 0)
            {
                throw new RemoteException(RemoteError.NotFound, $"Nothing matches {path}.");
            }
            return items;
        }

        /// <summary>Puts the path in front of what TediOS said, if it is not in it already.</summary>
        private static async Task<T> WithPath<T>(string path, Func<Task<T>> action)
        {
            try
            {
                return await action();
            }
            catch (RemoteException ex) when (!ex.Message.Contains(path, StringComparison.OrdinalIgnoreCase))
            {
                throw new RemoteException(ex.Code, $"{path}: {ex.Message}");
            }
        }

        private static async Task WithPath(string path, Func<Task> action)
        {
            try
            {
                await action();
            }
            catch (RemoteException ex) when (!ex.Message.Contains(path, StringComparison.OrdinalIgnoreCase))
            {
                throw new RemoteException(ex.Code, $"{path}: {ex.Message}");
            }
        }
    }
}
