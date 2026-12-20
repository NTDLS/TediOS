namespace FileTransfer.Protocol
{
    public sealed record RemoteDisk(char Letter, DiskType Type, bool ReadOnly, uint Capacity, uint Free)
    {
        public string Root => $"{Letter}:\\";

        public string TypeName => Type switch
        {
            DiskType.CD => "CD",
            DiskType.Boot => "Boot disk",
            _ => "Hard disk",
        };
    }

    public sealed record RemoteEntry(string Name, RemoteAttributes Attributes, uint Size, DateTime? Created, DateTime? Modified)
    {
        public bool IsDirectory => Attributes.HasFlag(RemoteAttributes.Directory);
        public bool IsReadOnly => Attributes.HasFlag(RemoteAttributes.ReadOnly);
    }

    public sealed record RemoteSystem(uint SysCallVersion, string Ip, uint Cpus, long MemoryBytes, long MemoryUsedBytes,
        TimeSpan Uptime, uint Clients);

    /// <summary>The server said no: Code says why, Message says it in words.</summary>
    public sealed class RemoteException : Exception
    {
        public RemoteException(RemoteError code, string message)
            : base(message)
        {
            Code = code;
        }

        public RemoteError Code { get; }
    }

    /// <summary>Paths on TediOS: "C:\Folder\File.txt".</summary>
    public static class RemotePath
    {
        public static string Combine(string directory, string name)
            => directory.EndsWith('\\') ? directory + name : directory + "\\" + name;

        public static string GetParent(string path)
        {
            path = path.TrimEnd('\\');
            int slash = path.LastIndexOf('\\');
            return slash <= 2 ? path[..2] + "\\" : path[..slash];
        }

        public static string GetName(string path)
        {
            path = path.TrimEnd('\\');
            int slash = path.LastIndexOf('\\');
            return slash < 0 ? path : path[(slash + 1)..];
        }

        public static bool IsRoot(string path) => path.TrimEnd('\\').Length <= 2;
    }
}
