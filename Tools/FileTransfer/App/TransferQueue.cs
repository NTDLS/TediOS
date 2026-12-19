using FileTransfer.Protocol;

namespace FileTransfer
{
    internal enum TransferDirection { Download, Upload }

    internal enum TransferState { Waiting, Running, Done, Skipped, Failed, Cancelled }

    internal sealed class TransferItem
    {
        public TransferItem(TransferDirection direction, string remotePath, string localPath, long size, bool replace,
            DateTime? modified = null)
        {
            Direction = direction;
            RemotePath = remotePath;
            LocalPath = localPath;
            Size = size;
            Replace = replace;
            Modified = modified;
        }

        public TransferDirection Direction { get; }
        public string RemotePath { get; }
        public string LocalPath { get; }
        public long Size { get; }
        public bool Replace { get; }
        public DateTime? Modified { get; }      //Of the file on TediOS, given to the downloaded one.
        public long Done { get; set; }
        public TransferState State { get; set; }
        public string Message { get; set; } = "";
        public CancellationTokenSource Cancel { get; } = new();
        public ListViewItem? Row { get; set; }
        public bool IsFinished => State is TransferState.Done or TransferState.Skipped or TransferState.Failed or TransferState.Cancelled;
        public string Name => Direction == TransferDirection.Upload ? Path.GetFileName(LocalPath) : RemotePath.GetName();
    }

    internal static class RemotePathExtensions
    {
        public static string GetName(this string remotePath) => RemotePath.GetName(remotePath);
    }

    /// <summary>
    /// Transfers files one after the other, on a connection of its own, so that browsing goes on meanwhile. Runs on the
    /// thread of the window: Changed is raised there.
    /// </summary>
    internal sealed class TransferQueue : IDisposable
    {
        private readonly Queue<TransferItem> _waiting = new();
        private readonly Func<CancellationToken, Task<TediConnection>> _connect;
        private TediConnection? _connection;
        private bool _running;
        private CancellationTokenSource _stop = new();

        public TransferQueue(Func<CancellationToken, Task<TediConnection>> connect)
        {
            _connect = connect;
        }

        public event Action<TransferItem>? Changed;
        public event Action<TransferItem>? Finished;
        public int Pending => _waiting.Count + (_running ? 1 : 0);

        public void Add(TransferItem item)
        {
            _waiting.Enqueue(item);
            Changed?.Invoke(item);
            if (!_running)
            {
                _ = RunAsync();
            }
        }

        /// <summary>Cancels everything, also what waits, and closes the connection.</summary>
        public void Stop()
        {
            _stop.Cancel();
            foreach (var item in _waiting)
            {
                item.Cancel.Cancel();
            }
            _stop = new CancellationTokenSource();
        }

        public void Dispose()
        {
            Stop();
            _connection?.Dispose();
        }

        private async Task RunAsync()
        {
            _running = true;
            try
            {
                while (_waiting.Count > 0)
                {
                    var item = _waiting.Dequeue();
                    if (item.Cancel.IsCancellationRequested || _stop.IsCancellationRequested)
                    {
                        item.State = TransferState.Cancelled;
                        Changed?.Invoke(item);
                        continue;
                    }
                    await TransferAsync(item);
                    Finished?.Invoke(item);
                }
            }
            finally
            {
                _running = false;
                if (_stop.IsCancellationRequested)
                {
                    _connection?.Dispose();
                    _connection = null;
                }
            }
        }

        private async Task TransferAsync(TransferItem item)
        {
            item.State = TransferState.Running;
            Changed?.Invoke(item);
            using var cancel = CancellationTokenSource.CreateLinkedTokenSource(item.Cancel.Token, _stop.Token);
            long lastShown = 0;
            var progress = new Progress<long>(done =>
            {
                item.Done = done;
                if (done - lastShown >= 256 * 1024 || done == item.Size)
                {
                    lastShown = done;
                    Changed?.Invoke(item);
                }
            });
            string partial = item.LocalPath + ".tedipart";
            try
            {
                if (_connection == null || !_connection.IsConnected)
                {
                    _connection?.Dispose();
                    _connection = await _connect(cancel.Token);
                }
                if (item.Direction == TransferDirection.Download)
                {
                    if (!item.Replace && File.Exists(item.LocalPath))
                    {
                        item.State = TransferState.Skipped;
                        item.Message = "It is there already";
                        return;
                    }
                    Directory.CreateDirectory(Path.GetDirectoryName(item.LocalPath)!);
                    await using (var target = new FileStream(partial, FileMode.Create, FileAccess.Write, FileShare.None, 1 << 16, true))
                    {
                        await _connection.DownloadAsync(item.RemotePath, target, progress, cancel.Token);
                    }
                    File.Move(partial, item.LocalPath, true);
                    if (item.Modified is DateTime modified)
                    {
                        File.SetLastWriteTime(item.LocalPath, modified);
                    }
                }
                else
                {
                    await using var source = new FileStream(item.LocalPath, FileMode.Open, FileAccess.Read, FileShare.Read, 1 << 16, true);
                    await _connection.UploadAsync(source, item.RemotePath, item.Replace, progress, cancel.Token);
                }
                item.Done = item.Size;
                item.State = TransferState.Done;
            }
            catch (OperationCanceledException)
            {
                item.State = TransferState.Cancelled;
            }
            catch (RemoteException ex) when (ex.Code == RemoteError.Exists && !item.Replace)
            {
                item.State = TransferState.Skipped;
                item.Message = "It is there already";
            }
            catch (Exception ex)
            {
                item.State = TransferState.Failed;
                item.Message = ex.Message;
            }
            finally
            {
                if (item.State != TransferState.Done && item.Direction == TransferDirection.Download)
                {
                    try { File.Delete(partial); } catch (Exception) { }
                }
                Changed?.Invoke(item);
            }
        }
    }
}
