using FileTransfer.Protocol;
using System.Text.Json;

namespace FileTransfer
{
    /// <summary>What FileTransfer remembers between runs, in %APPDATA%\FileTransfer\Settings.json. Never the password.</summary>
    internal sealed class AppSettings
    {
        public string Host { get; set; } = "";
        public int Port { get; set; } = ProtocolInfo.DefaultPort;
        public List<string> RecentHosts { get; set; } = new();
        public string DownloadDirectory { get; set; } = "";

        private static string FilePath => Path.Combine(
            Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData), "FileTransfer", "Settings.json");

        public static AppSettings Load()
        {
            try
            {
                if (File.Exists(FilePath))
                {
                    return JsonSerializer.Deserialize<AppSettings>(File.ReadAllText(FilePath)) ?? new AppSettings();
                }
            }
            catch (Exception)
            {
                //A damaged file: start over.
            }
            return new AppSettings();
        }

        public void Save()
        {
            try
            {
                Directory.CreateDirectory(Path.GetDirectoryName(FilePath)!);
                File.WriteAllText(FilePath, JsonSerializer.Serialize(this, new JsonSerializerOptions { WriteIndented = true }));
            }
            catch (Exception)
            {
                //Not being remembered is no reason to stop.
            }
        }

        public void Remember(string host, int port)
        {
            Host = host;
            Port = port;
            string entry = port == ProtocolInfo.DefaultPort ? host : $"{host}:{port}";
            RecentHosts.RemoveAll(h => string.Equals(h, entry, StringComparison.OrdinalIgnoreCase));
            RecentHosts.Insert(0, entry);
            if (RecentHosts.Count > 10)
            {
                RecentHosts.RemoveRange(10, RecentHosts.Count - 10);
            }
            Save();
        }
    }
}
