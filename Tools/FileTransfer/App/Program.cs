namespace FileTransfer
{
    internal static class Program
    {
        /// <summary>FileTransfer [host[:port] [directory]]: manages the files of a TediOS system that runs FILESERV.</summary>
        [STAThread]
        private static void Main(string[] args)
        {
            ApplicationConfiguration.Initialize();
            Application.Run(new MainForm(args.Length > 0 ? args[0] : null, args.Length > 1 ? args[1] : null));
        }
    }
}
