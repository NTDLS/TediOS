namespace FileTransfer.Cli
{
    /// <summary>What tft ends with, for the script that started it.</summary>
    internal static class ExitCode
    {
        public const int Success = 0;
        public const int Usage = 1;         //A mistake in the command line or a script: nothing was tried.
        public const int Failed = 2;        //TediOS or Windows said no, or a transfer broke off. What came before is done.
        public const int Connect = 3;       //No connection: the computer did not answer, or the password was wrong.
        public const int Cancelled = 130;   //Ctrl+C, like a shell gives.
    }

    /// <summary>A mistake in how tft was called. The message says what; the exit code is ExitCode.Usage.</summary>
    internal sealed class UsageException : Exception
    {
        public UsageException(string message)
            : base(message)
        {
        }
    }
}
