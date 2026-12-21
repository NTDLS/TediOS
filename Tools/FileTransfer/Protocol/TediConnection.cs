using System.Buffers.Binary;
using System.Net.Sockets;
using System.Security.Cryptography;
using System.Text;

namespace FileTransfer.Protocol
{
    /// <summary>
    /// A connection to FILESERV on TediOS. One request at a time: calls from several threads wait for each other.
    /// A transfer holds the connection until it ends, so an application that browses during transfers opens a second one.
    /// </summary>
    public sealed class TediConnection : IAsyncDisposable, IDisposable
    {
        private readonly SemaphoreSlim _lock = new(1, 1);
        private TcpClient? _client;
        private NetworkStream? _stream;
        private uint _nextId = 1;

        public string Host { get; private set; } = "";
        public int Port { get; private set; }
        public string ServerName { get; private set; } = "";
        public uint ServerVersion { get; private set; }
        public bool IsConnected => _client?.Connected == true && _stream != null;

        /// <summary>The longest wait for one answer. Copying or deleting a large directory on the server takes long.</summary>
        public TimeSpan RequestTimeout { get; set; } = TimeSpan.FromMinutes(5);

        public static async Task<TediConnection> ConnectAsync(string host, int port, string? password,
            CancellationToken cancel = default)
        {
            var connection = new TediConnection();
            try
            {
                await connection.OpenAsync(host, port, password, cancel);
                return connection;
            }
            catch
            {
                connection.Dispose();
                throw;
            }
        }

        private async Task OpenAsync(string host, int port, string? password, CancellationToken cancel)
        {
            Host = host;
            Port = port;
            _client = new TcpClient { NoDelay = true };
            using (var timeout = CancellationTokenSource.CreateLinkedTokenSource(cancel))
            {
                timeout.CancelAfter(TimeSpan.FromSeconds(10));
                try
                {
                    await _client.ConnectAsync(host, port, timeout.Token);
                }
                catch (OperationCanceledException) when (!cancel.IsCancellationRequested)
                {
                    throw new TimeoutException($"{host} port {port} did not answer.");
                }
            }
            _stream = _client.GetStream();

            var hello = await RequestAsync(MessageType.Hello,
                w => w.UInt(ProtocolInfo.Version).String($"FileTransfer on {Environment.MachineName}"), cancel);
            ServerVersion = hello.UInt();
            ServerName = hello.String();
            bool needsPassword = hello.Bool();
            byte[] challenge = hello.Bytes(ProtocolInfo.ChallengeSize);
            if (needsPassword)
            {
                if (string.IsNullOrEmpty(password))
                {
                    throw new RemoteException(RemoteError.Login, "The server needs a password.");
                }
                await RequestAsync(MessageType.Login, w => w.Bytes(Answer(challenge, password)), cancel);
            }
        }

        /// <summary>SHA1(challenge + password): the password itself is never sent.</summary>
        public static byte[] Answer(byte[] challenge, string password)
        {
            byte[] secret = Encoding.Latin1.GetBytes(password);
            byte[] all = new byte[challenge.Length + secret.Length];
            challenge.CopyTo(all, 0);
            secret.CopyTo(all, challenge.Length);
            return SHA1.HashData(all);
        }

        public void Dispose()
        {
            _stream?.Dispose();
            _client?.Dispose();
            _stream = null;
            _client = null;
        }

        public ValueTask DisposeAsync()
        {
            Dispose();
            return ValueTask.CompletedTask;
        }

        // ------------------------------------------------------------------------------------------------------------
        // Packets.

        /// <summary>
        /// Sends a request and waits for its answer: the reader of MSG_OK. Throws RemoteException for MSG_ERROR.
        /// Cancelling in the middle closes the connection, since the answer would still come: transfers check their
        /// token between pieces instead.
        /// </summary>
        public async Task<PacketReader> RequestAsync(MessageType type, Action<PacketWriter>? write,
            CancellationToken cancel = default)
        {
            await _lock.WaitAsync(cancel);
            try
            {
                return await RequestLockedAsync(type, write, cancel);
            }
            finally
            {
                _lock.Release();
            }
        }

        private async Task<PacketReader> RequestLockedAsync(MessageType type, Action<PacketWriter>? write,
            CancellationToken cancel)
        {
            var stream = _stream ?? throw new IOException("Not connected.");
            var body = new PacketWriter();
            write?.Invoke(body);
            uint id = _nextId++;

            byte[] packet = new byte[ProtocolInfo.HeaderSize + body.Length];
            BinaryPrimitives.WriteUInt32LittleEndian(packet.AsSpan(0), (uint)body.Length);
            BinaryPrimitives.WriteUInt16LittleEndian(packet.AsSpan(4), (ushort)type);
            BinaryPrimitives.WriteUInt16LittleEndian(packet.AsSpan(6), 0);
            BinaryPrimitives.WriteUInt32LittleEndian(packet.AsSpan(8), id);
            body.Data.CopyTo(packet.AsSpan(ProtocolInfo.HeaderSize));

            using var timeout = CancellationTokenSource.CreateLinkedTokenSource(cancel);
            timeout.CancelAfter(RequestTimeout);
            try
            {
                await stream.WriteAsync(packet, timeout.Token);
                var answer = await ReceiveAsync(stream, timeout.Token);
                if (answer.Type == MessageType.Busy)
                {
                    throw new RemoteException(RemoteError.TooManyOpen, "The server has as many clients as it takes.");
                }
                if (answer.Id != id)
                {
                    throw new InvalidDataException($"The answer has id {answer.Id}, not {id}.");
                }
                if (answer.Type == MessageType.Error)
                {
                    var code = (RemoteError)answer.UInt();
                    throw new RemoteException(code, answer.String());
                }
                if (answer.Type != MessageType.Ok)
                {
                    throw new InvalidDataException($"The server answered with message {(ushort)answer.Type}.");
                }
                return answer;
            }
            catch (Exception ex) when (ex is not RemoteException)
            {
                //The connection is out of step, or gone: no further request can work on it.
                Dispose();
                if (ex is OperationCanceledException && !cancel.IsCancellationRequested)
                {
                    throw new TimeoutException("The server did not answer in time.", ex);
                }
                throw;
            }
        }

        private static async Task<PacketReader> ReceiveAsync(NetworkStream stream, CancellationToken cancel)
        {
            byte[] header = new byte[ProtocolInfo.HeaderSize];
            await stream.ReadExactlyAsync(header, cancel);
            uint size = BinaryPrimitives.ReadUInt32LittleEndian(header.AsSpan(0));
            var type = (MessageType)BinaryPrimitives.ReadUInt16LittleEndian(header.AsSpan(4));
            uint id = BinaryPrimitives.ReadUInt32LittleEndian(header.AsSpan(8));
            if (size > 64 * 1024 * 1024)
            {
                throw new InvalidDataException($"The server sent a packet of {size} bytes.");
            }
            byte[] data = new byte[size];
            await stream.ReadExactlyAsync(data, cancel);
            return new PacketReader(type, id, data);
        }

        // ------------------------------------------------------------------------------------------------------------
        // Requests.

        public async Task<IReadOnlyList<RemoteDisk>> ListDisksAsync(CancellationToken cancel = default)
        {
            var r = await RequestAsync(MessageType.Disks, null, cancel);
            uint count = r.UInt();
            var disks = new List<RemoteDisk>((int)count);
            for (uint i = 0; i < count; i++)
            {
                disks.Add(new RemoteDisk((char)r.Byte(), (DiskType)r.Byte(), r.Bool(), (long)r.UInt64(), (long)r.UInt64()));
            }
            return disks;
        }

        private static RemoteEntry ReadEntry(PacketReader r)
            => new(r.String(), (RemoteAttributes)r.UInt(), (long)r.UInt64(), r.Time(), r.Time());

        public async Task<IReadOnlyList<RemoteEntry>> ListAsync(string directory, CancellationToken cancel = default)
        {
            var r = await RequestAsync(MessageType.List, w => w.String(directory), cancel);
            uint count = r.UInt();
            var entries = new List<RemoteEntry>((int)count);
            for (uint i = 0; i < count; i++)
            {
                entries.Add(ReadEntry(r));
            }
            return entries;
        }

        public async Task<RemoteEntry> GetInfoAsync(string path, CancellationToken cancel = default)
            => ReadEntry(await RequestAsync(MessageType.Info, w => w.String(path), cancel));

        /// <summary>Null if there is nothing with that path.</summary>
        public async Task<RemoteEntry?> TryGetInfoAsync(string path, CancellationToken cancel = default)
        {
            try
            {
                return await GetInfoAsync(path, cancel);
            }
            catch (RemoteException ex) when (ex.Code is RemoteError.NotFound or RemoteError.PathNotFound)
            {
                return null;
            }
        }

        public Task CreateDirectoryAsync(string path, CancellationToken cancel = default)
            => RequestAsync(MessageType.CreateDirectory, w => w.String(path), cancel);

        /// <summary>A file, or a directory with everything in it.</summary>
        public Task DeleteAsync(string path, CancellationToken cancel = default)
            => RequestAsync(MessageType.Delete, w => w.String(path), cancel);

        /// <summary>Renames or moves, also to another disk.</summary>
        public Task MoveAsync(string from, string to, CancellationToken cancel = default)
            => RequestAsync(MessageType.Move, w => w.String(from).String(to), cancel);

        /// <summary>Copies on the server, a directory with everything in it. "to" must not exist.</summary>
        public Task CopyAsync(string from, string to, CancellationToken cancel = default)
            => RequestAsync(MessageType.Copy, w => w.String(from).String(to), cancel);

        public async Task<byte[]> HashAsync(string path, CancellationToken cancel = default)
            => (await RequestAsync(MessageType.Hash, w => w.String(path), cancel)).Bytes(20);

        public async Task<RemoteSystem> GetSystemAsync(CancellationToken cancel = default)
        {
            var r = await RequestAsync(MessageType.System, null, cancel);
            return new RemoteSystem(r.UInt(), r.String(), r.UInt(), (long)r.UInt64(), (long)r.UInt64(),
                TimeSpan.FromMilliseconds(r.UInt()), r.UInt());
        }

        // ------------------------------------------------------------------------------------------------------------
        // Transfers. They hold the connection from start to end, and check the token between pieces.

        /// <summary>Copies a file from TediOS into a stream. Progress gets the bytes so far.</summary>
        public async Task DownloadAsync(string remotePath, Stream target, IProgress<long>? progress = null,
            CancellationToken cancel = default)
        {
            await _lock.WaitAsync(cancel);
            try
            {
                var open = await RequestLockedAsync(MessageType.OpenRead, w => w.String(remotePath), CancellationToken.None);
                uint handle = open.UInt();
                long done = 0;
                bool finished = false;
                try
                {
                    for (; ; )
                    {
                        cancel.ThrowIfCancellationRequested();
                        var r = await RequestLockedAsync(MessageType.Read,
                            w => w.UInt(handle).UInt(ProtocolInfo.MaxRead), CancellationToken.None);
                        byte[] block = r.Block().ToArray();
                        if (block.Length == 0)
                        {
                            break;
                        }
                        await target.WriteAsync(block, CancellationToken.None);
                        done += block.Length;
                        progress?.Report(done);
                    }
                    finished = true;
                }
                finally
                {
                    if (IsConnected)
                    {
                        await CloseHandleAsync(handle, finished);
                    }
                }
            }
            finally
            {
                _lock.Release();
            }
        }

        /// <summary>
        /// Copies a stream into a file on TediOS. The server writes it under another name and only makes it the file
        /// when all of it came, so a cancelled or failed upload leaves the old file as it was.
        /// </summary>
        public async Task UploadAsync(Stream source, string remotePath, bool replace, IProgress<long>? progress = null,
            CancellationToken cancel = default)
        {
            await _lock.WaitAsync(cancel);
            try
            {
                var open = await RequestLockedAsync(MessageType.OpenWrite, w => w.String(remotePath).Bool(replace),
                    CancellationToken.None);
                uint handle = open.UInt();
                byte[] buffer = new byte[ProtocolInfo.MaxRead];
                long done = 0;
                bool finished = false;
                try
                {
                    for (; ; )
                    {
                        cancel.ThrowIfCancellationRequested();
                        int read = await source.ReadAtLeastAsync(buffer, buffer.Length, false, CancellationToken.None);
                        if (read == 0)
                        {
                            break;
                        }
                        await RequestLockedAsync(MessageType.Write, w => w.UInt(handle).Block(buffer.AsSpan(0, read)),
                            CancellationToken.None);
                        done += read;
                        progress?.Report(done);
                    }
                    finished = true;
                }
                finally
                {
                    if (IsConnected)
                    {
                        await CloseHandleAsync(handle, finished);
                    }
                }
            }
            finally
            {
                _lock.Release();
            }
        }

        private async Task CloseHandleAsync(uint handle, bool keep)
        {
            try
            {
                await RequestLockedAsync(MessageType.Close, w => w.UInt(handle).Bool(keep), CancellationToken.None);
            }
            catch (RemoteException) when (!keep)
            {
                //Giving up anyway.
            }
        }
    }
}
