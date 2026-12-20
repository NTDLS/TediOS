using System.Diagnostics;

namespace FileTransfer.Cli
{
    /// <summary>
    /// What tft writes. Data, which was asked for, goes to the output always; Info, about what was done, only without
    /// --quiet; errors go to the error output. The progress of a transfer displays on the error output, on one line that
    /// is written over, only when that is the console.
    /// </summary>
    internal sealed class Output
    {
        private readonly object _lock = new();
        private bool _progressShown;

        public bool Quiet { get; set; }

        /// <summary>Put before errors, like "deploy.txt(4): " while a script runs.</summary>
        public string ErrorPrefix { get; set; } = "";

        public void Data(string text)
        {
            lock (_lock)
            {
                ClearProgress();
                Console.WriteLine(text);
            }
        }

        public void Info(string text)
        {
            if (!Quiet)
            {
                Data(text);
            }
        }

        public void Error(string text)
        {
            lock (_lock)
            {
                ClearProgress();
                Console.Error.WriteLine("tft: " + ErrorPrefix + text);
            }
        }

        /// <summary>Says that a file was transferred, how large it is and how long it took.</summary>
        public void Done(string verb, string from, string to, long size, TimeSpan time, bool verified)
        {
            string speed = time.TotalSeconds >= 0.2 ? $", {Format.Size((long)(size / time.TotalSeconds))}/s" : "";
            Info($"{verb} {from} to {to}: {Format.Size(size)} in {Format.Duration(time)}{speed}{(verified ? ", verified" : "")}");
        }

        /// <summary>Progress for a transfer, or null when nobody would see it.</summary>
        public IProgress<long>? Progress(string name, long total)
            => Quiet || Console.IsErrorRedirected ? null : new TransferProgress(this, name, total);

        private void ShowProgress(string text)
        {
            lock (_lock)
            {
                int width = ConsoleWidth();
                if (text.Length > width)
                {
                    text = text[..width];
                }
                Console.Error.Write("\r" + text.PadRight(width) + "\r");
                _progressShown = true;
            }
        }

        private void ClearProgress()
        {
            if (_progressShown)
            {
                Console.Error.Write("\r" + new string(' ', ConsoleWidth()) + "\r");
                _progressShown = false;
            }
        }

        private static int ConsoleWidth()
        {
            try
            {
                return Math.Max(Console.BufferWidth - 1, 20);
            }
            catch (IOException)
            {
                return 79;
            }
        }

        /// <summary>Displays the bytes so far, at most five times a second; reported on the thread of the transfer.</summary>
        private sealed class TransferProgress : IProgress<long>
        {
            private readonly Output _output;
            private readonly string _name;
            private readonly long _total;
            private readonly Stopwatch _watch = Stopwatch.StartNew();
            private long _lastShown = -1000;

            public TransferProgress(Output output, string name, long total)
            {
                _output = output;
                _name = name;
                _total = total;
            }

            public void Report(long value)
            {
                long now = _watch.ElapsedMilliseconds;
                if (now - _lastShown < 200)
                {
                    return;
                }
                _lastShown = now;
                int percent = _total > 0 ? (int)(value * 100 / _total) : 100;
                string speed = now >= 200 ? $"  {Format.Size(value * 1000 / now)}/s" : "";
                _output.ShowProgress($"{_name}  {percent,3}%  {Format.Size(value)} of {Format.Size(_total)}{speed}");
            }
        }
    }

    internal static class Format
    {
        public static string Size(long bytes) => bytes switch
        {
            < 1024 => $"{bytes} bytes",
            < 1024 * 1024 => $"{bytes / 1024.0:0.0} KB",
            < 1024L * 1024 * 1024 => $"{bytes / 1024.0 / 1024:0.0} MB",
            _ => $"{bytes / 1024.0 / 1024 / 1024:0.0} GB",
        };

        /// <summary>The exact number of bytes, and the size in KB or MB if that is shorter to read.</summary>
        public static string Bytes(long bytes) => bytes < 1024 ? Size(bytes) : $"{bytes} bytes ({Size(bytes)})";

        public static string Duration(TimeSpan time) => time.TotalMinutes < 1 ? $"{time.TotalSeconds:0.0} s" : time.ToString(@"h\:mm\:ss");

        public static string Count(int count, string what) => $"{count} {what}{(count == 1 ? "" : "s")}";

        public static string Time(DateTime? time) => time?.ToString("yyyy-MM-dd HH:mm:ss") ?? "unknown";
    }
}
