namespace FileTransfer.Test
{
    /// <summary>Progress that reports right away, on the thread of the transfer.</summary>
    internal sealed class SyncProgress : IProgress<long>
    {
        private readonly Action<long> _report;

        public SyncProgress(Action<long> report)
        {
            _report = report;
        }

        public void Report(long value) => _report(value);
    }
}
