using System.Diagnostics;
using System.Net.Sockets;
using System.Security.Cryptography;
using FileTransfer.Protocol;

namespace FileTransfer.Test
{
    /// <summary>The checks, in the order they run. Each step leaves C:\TFTEST as the next one expects it.</summary>
    internal sealed class TestRun
    {
        private const string Root = @"C:\TFTEST";

        private readonly string _host;
        private readonly int _port;
        private readonly string? _password;
        private readonly bool _keep;

        public TestRun(string host, int port, string? password, bool keep)
        {
            _host = host;
            _port = port;
            _password = password;
            _keep = keep;
        }

        public int Passed { get; private set; }
        public int Failed { get; private set; }

        public async Task RunAsync()
        {
            try
            {
                await using var c = await TediConnection.ConnectAsync(_host, _port, _password);
                Check(true, $"connected to {c.ServerName}, version {c.ServerVersion}");
                var disks = await ShowServerAsync(c);
                await FilesAsync(c);
                await DirectoriesAsync(c, disks);
                await MistakesAsync(c);
                await ClientsAsync(c);
                if (!_keep)
                {
                    await c.DeleteAsync(Root);
                    Check(await c.TryGetInfoAsync(Root) == null, @"deleted C:\TFTEST with everything in it");
                }
            }
            catch (Exception ex)
            {
                Check(false, $"{ex.GetType().Name}: {ex.Message}");
            }
        }

        // ------------------------------------------------------------------------------------------------------------

        private void Check(bool ok, string what)
        {
            Console.WriteLine($"{(ok ? "PASS" : "FAIL")}  {what}");
            if (ok)
            {
                Passed++;
            }
            else
            {
                Failed++;
            }
        }

        private async Task ExpectAsync(RemoteError code, string what, Func<Task> action)
        {
            try
            {
                await action();
                Check(false, $"{what}: no error, expected {code}");
            }
            catch (RemoteException ex)
            {
                Check(ex.Code == code, $"{what}: {ex.Code} \"{ex.Message}\"");
            }
        }

        private static byte[] RandomBytes(int size, int seed)
        {
            var data = new byte[size];
            new Random(seed).NextBytes(data);
            return data;
        }

        private static async Task<byte[]> DownloadAsync(TediConnection c, string path)
        {
            using var memory = new MemoryStream();
            await c.DownloadAsync(path, memory);
            return memory.ToArray();
        }

        // ------------------------------------------------------------------------------------------------------------

        /// <summary>The system and the disks, and a new C:\TFTEST.</summary>
        private async Task<IReadOnlyList<RemoteDisk>> ShowServerAsync(TediConnection c)
        {
            var system = await c.GetSystemAsync();
            Console.WriteLine($"      {system.Ip}, {system.Cpus} CPUs, {system.MemoryUsedBytes / 1024} of {system.MemoryBytes / 1024} KB used, up {system.Uptime}, {system.Clients} clients");

            var disks = await c.ListDisksAsync();
            foreach (var disk in disks)
            {
                Console.WriteLine($"      {disk.Root} {disk.TypeName}{(disk.ReadOnly ? ", read-only" : "")}, {disk.Free / 1024} of {disk.Capacity / 1024} KB free");
            }
            Check(disks.Any(d => d.Letter == 'C'), "C: is listed");

            if (await c.TryGetInfoAsync(Root) != null)
            {
                await c.DeleteAsync(Root);
            }
            await c.CreateDirectoryAsync(Root);
            Check((await c.GetInfoAsync(Root)).IsDirectory, @"created C:\TFTEST");
            await ExpectAsync(RemoteError.Exists, "create it again", () => c.CreateDirectoryAsync(Root));
            return disks;
        }

        /// <summary>Upload, hash, download, replace, and a cancelled upload. Leaves DATA.BIN, EMPTY.TXT and BIG.BIN.</summary>
        private async Task FilesAsync(TediConnection c)
        {
            byte[] data = RandomBytes(300_000, 1);
            string file = Root + @"\DATA.BIN";
            var watch = Stopwatch.StartNew();
            await c.UploadAsync(new MemoryStream(data), file, false);
            Console.WriteLine($"      uploaded {data.Length} bytes in {watch.ElapsedMilliseconds} ms");
            var info = await c.GetInfoAsync(file);
            Check(info.Size == data.Length && !info.IsDirectory, $"DATA.BIN has {info.Size} bytes, modified {info.Modified}");
            Check((await c.HashAsync(file)).SequenceEqual(SHA1.HashData(data)), "the SHA1 matches");
            watch.Restart();
            Check((await DownloadAsync(c, file)).SequenceEqual(data), $"downloaded the same bytes in {watch.ElapsedMilliseconds} ms");

            await ExpectAsync(RemoteError.Exists, "upload without replace", () => c.UploadAsync(new MemoryStream(data), file, false));
            byte[] data2 = RandomBytes(70_000, 2);
            await c.UploadAsync(new MemoryStream(data2), file, true);
            Check((await DownloadAsync(c, file)).SequenceEqual(data2), "upload with replace");
            await c.UploadAsync(new MemoryStream(Array.Empty<byte>()), Root + @"\EMPTY.TXT", false);
            Check((await DownloadAsync(c, Root + @"\EMPTY.TXT")).Length == 0, "an empty file");

            // A larger one, for the speed.
            byte[] big = RandomBytes(3 * 1024 * 1024, 3);
            watch.Restart();
            await c.UploadAsync(new MemoryStream(big), Root + @"\BIG.BIN", false);
            long upMs = watch.ElapsedMilliseconds;
            watch.Restart();
            bool bigOk = (await DownloadAsync(c, Root + @"\BIG.BIN")).SequenceEqual(big);
            Check(bigOk, $"3 MB: up {big.Length / 1024.0 / Math.Max(upMs, 1) * 1000:0} KB/s, down {big.Length / 1024.0 / Math.Max(watch.ElapsedMilliseconds, 1) * 1000:0} KB/s");

            // A cancelled upload leaves nothing behind.
            using (var cancel = new CancellationTokenSource())
            {
                var progress = new SyncProgress(done =>
                {
                    if (done >= 128 * 1024)
                    {
                        cancel.Cancel();
                    }
                });
                try
                {
                    await c.UploadAsync(new MemoryStream(big), Root + @"\CANCEL.BIN", false, progress, cancel.Token);
                    Check(false, "the cancelled upload ended");
                }
                catch (OperationCanceledException)
                {
                    var names = (await c.ListAsync(Root)).Select(e => e.Name).ToList();
                    Check(!names.Contains("CANCEL.BIN") && !names.Any(n => n.StartsWith('~')), "a cancelled upload leaves nothing: " + string.Join(", ", names));
                }
            }
            Check(c.IsConnected && (await c.ListAsync(Root)).Count == 3, "the connection still works after cancelling");
        }

        /// <summary>Directories, copy, rename, move, also to another disk if there is one that can be written.</summary>
        private async Task DirectoriesAsync(TediConnection c, IReadOnlyList<RemoteDisk> disks)
        {
            byte[] data = RandomBytes(300_000, 1);
            string file = Root + @"\DATA.BIN";
            long fileSize = (await c.GetInfoAsync(file)).Size;
            await c.CreateDirectoryAsync(Root + @"\SUB");
            await c.CreateDirectoryAsync(Root + @"\SUB\DEEP");
            await c.UploadAsync(new MemoryStream(data), Root + @"\SUB\DEEP\A.BIN", false);
            await c.CopyAsync(Root + @"\SUB", Root + @"\SUB2");
            Check((await c.HashAsync(Root + @"\SUB2\DEEP\A.BIN")).SequenceEqual(SHA1.HashData(data)), "copied a directory with everything in it");
            await ExpectAsync(RemoteError.IntoItself, "copy a directory into itself", () => c.CopyAsync(Root + @"\SUB", Root + @"\SUB\X"));
            await ExpectAsync(RemoteError.Exists, "copy onto something", () => c.CopyAsync(Root + @"\SUB", Root + @"\SUB2"));

            await c.MoveAsync(file, Root + @"\RENAMED.BIN");
            Check(await c.TryGetInfoAsync(file) == null && (await c.GetInfoAsync(Root + @"\RENAMED.BIN")).Size == fileSize, "renamed DATA.BIN");
            await c.MoveAsync(Root + @"\RENAMED.BIN", Root + @"\SUB\MOVED.BIN");
            Check(await c.TryGetInfoAsync(Root + @"\SUB\MOVED.BIN") != null, "moved it into SUB");

            var other = disks.FirstOrDefault(d => d.Letter != 'C' && !d.ReadOnly);
            if (other != null)
            {
                string there = other.Root + "TFTEST";
                if (await c.TryGetInfoAsync(there) != null)
                {
                    await c.DeleteAsync(there);
                }
                await c.MoveAsync(Root + @"\SUB2", there);
                Check(await c.TryGetInfoAsync(Root + @"\SUB2") == null && await c.TryGetInfoAsync(there + @"\DEEP\A.BIN") != null, $"moved SUB2 to {there}");
                await c.MoveAsync(there, Root + @"\SUB2");
                Check(await c.TryGetInfoAsync(there) == null, "and back");
            }
            else
            {
                Console.WriteLine("      no second disk that can be written: moving to another disk is not tried");
            }
            var readOnly = disks.FirstOrDefault(d => d.ReadOnly);
            if (readOnly != null)
            {
                await ExpectAsync(RemoteError.ReadOnly, $"create a directory on {readOnly.Root}", () => c.CreateDirectoryAsync(readOnly.Root + "TFTEST"));
            }
        }

        private async Task MistakesAsync(TediConnection c)
        {
            await ExpectAsync(RemoteError.PathNotFound, "list a directory that is not there", () => c.ListAsync(@"C:\NOPE\NOPE"));
            await ExpectAsync(RemoteError.BadRequest, "a path that is not complete", () => c.ListAsync(@"TFTEST"));
            await ExpectAsync(RemoteError.BadRequest, "delete a disk", () => c.DeleteAsync(@"C:\"));
            await ExpectAsync(RemoteError.IsDirectory, "download a directory", () => DownloadAsync(c, Root));
        }

        /// <summary>The most clients at once, many bare connections, and a wrong password.</summary>
        private async Task ClientsAsync(TediConnection c)
        {
            // This one, then 7 more is 8; the next is refused.
            var more = new List<TediConnection>();
            try
            {
                for (int i = 0; i < 7; i++)
                {
                    more.Add(await TediConnection.ConnectAsync(_host, _port, _password));
                }
                var lists = await Task.WhenAll(more.Select(m => m.ListAsync(Root)));
                Check(lists.All(l => l.Count == lists[0].Count), "8 clients at once, each lists the directory");
                Check((await c.GetSystemAsync()).Clients == 8, "the server counts 8 clients");
                await ExpectAsync(RemoteError.TooManyOpen, "a ninth client", async () =>
                {
                    await using var ninth = await TediConnection.ConnectAsync(_host, _port, _password);
                });
            }
            finally
            {
                foreach (var m in more)
                {
                    m.Dispose();
                }
            }

            // Many sockets at once: more than wait for Accept().
            var raw = new List<TcpClient>();
            for (int i = 0; i < 24; i++)
            {
                var client = new TcpClient();
                try
                {
                    await client.ConnectAsync(_host, _port).WaitAsync(TimeSpan.FromSeconds(5));
                    raw.Add(client);
                }
                catch
                {
                    client.Dispose();
                }
            }
            Console.WriteLine($"      {raw.Count} of 24 bare connections at once were taken");
            foreach (var client in raw)
            {
                client.Dispose();
            }
            await Task.Delay(2000);
            Check((await c.ListAsync(Root)).Count > 0, "the server still works after them");

            if (!string.IsNullOrEmpty(_password))
            {
                await ExpectAsync(RemoteError.WrongPassword, "a wrong password", async () =>
                {
                    await using var wrong = await TediConnection.ConnectAsync(_host, _port, _password + "x");
                });
            }
        }
    }
}
