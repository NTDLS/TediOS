using System.Buffers.Binary;
using System.Diagnostics;

namespace SendFile
{
    /// <summary>
    /// Sends a file in parts, and each part again until TediOS confirms it. See Source\Apps\ComRecv\Source\Entry.cpp for the
    /// format.
    /// </summary>
    internal sealed class FileSender
    {
        private enum Reply : byte
        {
            None = 0,
            OK = 0x86,
            Saved = 0x87,
            Refused = 0x98
        }

        private const int PartSize = 1024;
        private const int HeaderSize = 9;
        private const int ChecksumSize = 4;
        private const int MaxTries = 10;
        private const int SaveTries = 60;       //Saving a large file takes time.
        private static readonly TimeSpan ReplyTime = TimeSpan.FromSeconds(1);       //Before sending a part again.
        private static readonly TimeSpan CancelTime = TimeSpan.FromSeconds(0.5);

        private readonly Stream _stream;
        private readonly CancellationToken _cancel;
        private readonly byte[] _buffer = new byte[4096];
        private Task<int>? _reading;            //Goes on when there is no reply in time.
        private byte _lastByte;

        public FileSender(Stream stream, CancellationToken cancel)
        {
            _stream = stream;
            _cancel = cancel;
        }

        /// <summary>Waits until comrecv runs, and returns when TediOS has saved the file.</summary>
        public async Task SendAsync(byte[] file)
        {
            try
            {
                byte[] size = new byte[4];
                BinaryPrimitives.WriteInt32LittleEndian(size, file.Length);
                var reply = await SendPartAsync('S', 0, size, int.MaxValue);

                uint number = 1;
                for (int offset = 0; reply == Reply.OK && offset < file.Length; offset += PartSize)
                {
                    int end = Math.Min(offset + PartSize, file.Length);
                    reply = await SendPartAsync('D', number++, file[offset..end], MaxTries);
                    Console.Write($"\r{100L * end / file.Length}%");
                }
                if (reply == Reply.OK)
                {
                    reply = await SendPartAsync('E', number, [], SaveTries);
                }
                Console.WriteLine();

                if (reply == Reply.Refused)
                {
                    throw new IOException("TediOS stopped, the reason is on its screen.");
                }
                if (reply != Reply.Saved)
                {
                    throw new IOException("TediOS no longer responds.");
                }
            }
            catch (OperationCanceledException)
            {
                await SendCancelAsync();
                throw;
            }
        }

        /// <summary>Sends a part until TediOS confirms it. Returns None if it does not.</summary>
        private async Task<Reply> SendPartAsync(char type, uint number, byte[] data, int tries)
        {
            byte[] part = GetPart(type, number, data);
            Task? writing = null;
            for (int attempt = 0; attempt < tries; attempt++)
            {
                //A virtual machine only accepts data while TediOS reads it, so the previous try can still be waiting.
                if (writing == null || writing.IsCompleted)
                {
                    writing = _stream.WriteAsync(part, 0, part.Length, CancellationToken.None);
                }
                if (await EndsInTimeAsync(writing, ReplyTime))
                {
                    var reply = await ReadReplyAsync(number);
                    if (reply != Reply.None)
                    {
                        return reply;
                    }
                }
            }
            return Reply.None;
        }

        /// <summary>Returns the reply to a part, or None if there is none in time. Everything else that TediOS sends is its log.</summary>
        private async Task<Reply> ReadReplyAsync(uint number)
        {
            byte expected = (byte)(0x80 | (number & 0x7F));
            var clock = Stopwatch.StartNew();
            while (clock.Elapsed < ReplyTime)
            {
                _reading ??= _stream.ReadAsync(_buffer, 0, _buffer.Length, CancellationToken.None);
                if (!await EndsInTimeAsync(_reading, ReplyTime - clock.Elapsed))
                {
                    break;
                }
                int count = await _reading;
                _reading = null;
                if (count == 0)
                {
                    throw new IOException("The connection was closed.");
                }

                //A reply is one byte, and then the number of the part.
                foreach (byte value in _buffer.AsSpan(0, count))
                {
                    var reply = (Reply)_lastByte;
                    _lastByte = value;
                    if (value == expected && reply is Reply.OK or Reply.Saved or Reply.Refused)
                    {
                        _lastByte = 0;
                        return reply;
                    }
                }
            }
            return Reply.None;
        }

        /// <summary>Tells TediOS that the rest will not come.</summary>
        private async Task SendCancelAsync()
        {
            try
            {
                byte[] part = GetPart('C', 0, []);
                await _stream.WriteAsync(part, 0, part.Length, CancellationToken.None).WaitAsync(CancelTime);
                await Task.Delay(CancelTime);       //What was not read yet gets lost when the pipe closes.
            }
            catch (Exception ex) when (ex is IOException or TimeoutException)
            {
                //Then comrecv finds out by itself.
            }
        }

        /// <summary>Waits for a task, which goes on if it takes longer. Ctrl+C ends the waiting.</summary>
        private async Task<bool> EndsInTimeAsync(Task task, TimeSpan time)
        {
            try
            {
                await task.WaitAsync(time > TimeSpan.Zero ? time : TimeSpan.Zero, _cancel);
                return true;
            }
            catch (TimeoutException)
            {
                return false;
            }
        }

        /// <summary>A5 5A, the type, the number, the size of the data, the data, and the CRC-32 of all but the first two bytes.</summary>
        private static byte[] GetPart(char type, uint number, byte[] data)
        {
            byte[] part = new byte[HeaderSize + data.Length + ChecksumSize];
            part[0] = 0xA5;
            part[1] = 0x5A;
            part[2] = (byte)type;
            BinaryPrimitives.WriteUInt32LittleEndian(part.AsSpan(3), number);
            BinaryPrimitives.WriteUInt16LittleEndian(part.AsSpan(7), (ushort)data.Length);
            data.CopyTo(part, HeaderSize);
            BinaryPrimitives.WriteUInt32LittleEndian(part.AsSpan(HeaderSize + data.Length), GetCrc32(part.AsSpan(2..^ChecksumSize)));
            return part;
        }

        private static uint GetCrc32(ReadOnlySpan<byte> data)
        {
            uint sum = 0xFFFFFFFF;
            foreach (byte value in data)
            {
                sum ^= value;
                for (int bit = 0; bit < 8; bit++)
                {
                    sum = (sum & 1) != 0 ? (sum >> 1) ^ 0xEDB88320 : sum >> 1;
                }
            }
            return ~sum;
        }
    }
}
