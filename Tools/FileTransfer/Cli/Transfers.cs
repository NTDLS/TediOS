using System.Diagnostics;
using System.Security.Cryptography;
using FileTransfer.Protocol;

namespace FileTransfer.Cli
{
    /// <summary>get and put: files, directories with -r, wildcards, -y/-n for what is there, and --verify.</summary>
    internal sealed partial class Commands
    {
        /// <summary>
        /// get remote [local]: into the local directory when it is one, ends with \, or when there are several sources;
        /// else to that name. A download goes to "name.tft-part" first, so a broken one never replaces a file.
        /// </summary>
        private async Task GetAsync(CommandLine line)
        {
            var args = line.Arguments;
            string local = args.Count == 1 ? "." : args[^1];
            var rawSources = args.Count == 1 ? args : args.Take(args.Count - 1).ToList();
            var sources = new List<RemoteItem>();
            bool many = rawSources.Count > 1;
            foreach (string raw in rawSources)
            {
                sources.AddRange(await ExpandRemoteAsync(raw));
                many |= Wildcard.Has(raw);
            }

            bool into = many || Directory.Exists(local) || RemotePaths.EndsWithSeparator(local);
            Directory.CreateDirectory(into ? local : Path.GetDirectoryName(Path.GetFullPath(local))!);
            foreach (var item in sources)
            {
                string target = into ? Path.Combine(local, item.Entry.Name) : local;
                if (item.Entry.IsDirectory)
                {
                    if (!line.Recursive)
                    {
                        throw new RemoteException(RemoteError.IsDirectory, $"{item.Path} is a directory: get -r downloads it with everything in it.");
                    }
                    await GetDirectoryAsync(item.Path, target, line);
                }
                else
                {
                    await GetFileAsync(item.Path, item.Entry, target, line);
                }
            }
        }

        private async Task GetDirectoryAsync(string remote, string local, CommandLine line)
        {
            if (File.Exists(local))
            {
                throw new IOException($"{local} is a file, not a directory.");
            }
            Directory.CreateDirectory(local);
            var entries = await WithPath(remote, () => _connection.ListAsync(remote, _cancel));
            foreach (var entry in entries.OrderBy(e => e.Name, StringComparer.OrdinalIgnoreCase))
            {
                string from = RemotePath.Combine(remote, entry.Name);
                string to = Path.Combine(local, entry.Name);
                if (entry.IsDirectory)
                {
                    await GetDirectoryAsync(from, to, line);
                }
                else
                {
                    await GetFileAsync(from, entry, to, line);
                }
            }
        }

        private async Task GetFileAsync(string remote, RemoteEntry entry, string local, CommandLine line)
        {
            if (Directory.Exists(local))
            {
                throw new IOException($"{local} is a directory.");
            }
            if (File.Exists(local))
            {
                if (line.SkipExisting)
                {
                    _output.Info($"Skipped {local}: it is there already");
                    return;
                }
                if (!line.Replace)
                {
                    throw new IOException($"{local} is there already: -y replaces it, -n skips it.");
                }
            }

            string partial = local + ".tft-part";
            var watch = Stopwatch.StartNew();
            try
            {
                await using (var file = new FileStream(partial, FileMode.Create, FileAccess.Write, FileShare.None))
                {
                    var progress = _output.Progress(entry.Name, entry.Size);
                    await WithPath(remote, () => _connection.DownloadAsync(remote, file, progress, _cancel));
                }
                File.Move(partial, local, true);
            }
            catch
            {
                TryDelete(partial);
                throw;
            }
            if (entry.Modified is DateTime modified)
            {
                File.SetLastWriteTime(local, modified);
            }
            if (line.Verify)
            {
                await VerifyAsync(remote, local);
            }
            _output.Done("Downloaded", remote, local, entry.Size, watch.Elapsed, line.Verify);
        }

        /// <summary>
        /// put local... remote: into the remote directory when it is one, ends with \, or when there are several sources;
        /// else to that name. FILESERV writes to a file of its own first, so a broken upload never replaces a file.
        /// </summary>
        private async Task PutAsync(CommandLine line)
        {
            var args = line.Arguments;
            string dest = RemotePaths.Normalize(args[^1]);
            var sources = new List<string>();
            bool many = args.Count > 2;
            foreach (string raw in args.Take(args.Count - 1))
            {
                sources.AddRange(LocalPaths.Expand(raw));
                many |= Wildcard.Has(Path.GetFileName(raw));
            }

            var destInfo = RemotePath.IsRoot(dest) ? null : await _connection.TryGetInfoAsync(dest, _cancel);
            bool into = RemotePath.IsRoot(dest) || destInfo?.IsDirectory == true || many || RemotePaths.EndsWithSeparator(args[^1]);
            await MakeDirectoryAsync(into ? dest : RemotePath.GetParent(dest));
            foreach (string source in sources)
            {
                string target = into ? RemotePath.Combine(dest, LocalPaths.NameOf(source)) : dest;
                if (Directory.Exists(source))
                {
                    if (!line.Recursive)
                    {
                        throw new IOException($"{source} is a directory: put -r uploads it with everything in it.");
                    }
                    await PutDirectoryAsync(source, target, line);
                }
                else
                {
                    await PutFileAsync(source, target, line);
                }
            }
        }

        private async Task PutDirectoryAsync(string local, string remote, CommandLine line)
        {
            await MakeDirectoryAsync(remote);
            foreach (string entry in Directory.EnumerateFileSystemEntries(local).Order(StringComparer.OrdinalIgnoreCase))
            {
                string target = RemotePath.Combine(remote, Path.GetFileName(entry));
                if (Directory.Exists(entry))
                {
                    await PutDirectoryAsync(entry, target, line);
                }
                else
                {
                    await PutFileAsync(entry, target, line);
                }
            }
        }

        private async Task PutFileAsync(string local, string remote, CommandLine line)
        {
            var existing = await _connection.TryGetInfoAsync(remote, _cancel);
            if (existing != null)
            {
                if (existing.IsDirectory)
                {
                    throw new RemoteException(RemoteError.IsDirectory, $"{remote} is a directory.");
                }
                if (line.SkipExisting)
                {
                    _output.Info($"Skipped {remote}: it is there already");
                    return;
                }
                if (!line.Replace)
                {
                    throw new RemoteException(RemoteError.Exists, $"{remote} is there already: -y replaces it, -n skips it.");
                }
            }

            var watch = Stopwatch.StartNew();
            long size;
            await using (var file = new FileStream(local, FileMode.Open, FileAccess.Read, FileShare.Read))
            {
                size = file.Length;
                if (size > uint.MaxValue)
                {
                    throw new IOException($"{local} is larger than TediOS takes (4 GB).");
                }
                var progress = _output.Progress(Path.GetFileName(local), size);
                await WithPath(remote, () => _connection.UploadAsync(file, remote, existing != null, progress, _cancel));
            }
            if (line.Verify)
            {
                await VerifyAsync(remote, local);
            }
            _output.Done("Uploaded", local, remote, size, watch.Elapsed, line.Verify);
        }

        /// <summary>The SHA1 that TediOS works out against the one of the local file.</summary>
        private async Task VerifyAsync(string remote, string local)
        {
            byte[] there = await WithPath(remote, () => _connection.HashAsync(remote, _cancel));
            byte[] here;
            await using (var file = File.OpenRead(local))
            {
                here = await SHA1.HashDataAsync(file, _cancel);
            }
            if (!here.AsSpan().SequenceEqual(there))
            {
                throw new IOException($"{local} and {remote} are not the same after the transfer: the SHA1 differs.");
            }
        }

        private static void TryDelete(string path)
        {
            try
            {
                File.Delete(path);
            }
            catch (IOException)
            {
            }
            catch (UnauthorizedAccessException)
            {
            }
        }
    }
}
