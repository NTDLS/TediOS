namespace FileTransfer.Protocol
{
    /// <summary>
    /// The messages of FILESERV on TediOS. The same numbers as Source/Apps/FileServ/Source/Protocol.h: change both.
    /// See Documentation/Protocols/FileServ-Protocol.md.
    /// </summary>
    public enum MessageType : ushort
    {
        Hello = 1,
        Login,
        Disks,
        List,
        Info,
        CreateDirectory,
        Delete,
        Move,
        Copy,
        OpenRead,
        Read,
        OpenWrite,
        Write,
        Close,
        Hash,
        System,

        Ok = 0x8000,
        Error = 0x8001,
        Busy = 0xFF00, //From the Packets library: the server has as many clients as it takes.
    }

    public static class ProtocolInfo
    {
        public const uint Version = 2;      //2: sizes of files and disks have 64 bits.
        public const int DefaultPort = 2424;
        public const int HeaderSize = 12;
        public const int MaxRead = 65536;       //The most that one Read returns, and that one Write should send.
        public const int MaxPacket = MaxRead + 4096;    //What the server takes.
        public const int ChallengeSize = 20;
    }

    /// <summary>Error codes: the SFSERROR_* of the TediOS file system, then those of FILESERV.</summary>
    public enum RemoteError : uint
    {
        None = 0,
        NoDisk,
        NotFound,
        PathNotFound,
        InvalidName,
        Exists,
        IsDirectory,
        NotDirectory,
        NotEmpty,
        InUse,
        ReadOnly,
        DiskFull,
        DiskError,
        Damaged,
        TooManyFiles,
        InvalidParameter,
        NoDisc,
        NotSupported,
        NotSameDisk,
        IntoItself,

        Login = 100,
        WrongPassword,
        BadRequest,
        UnknownMessage,
        BadHandle,
        TooManyOpen,
        NoMemory,
    }

    [Flags]
    public enum RemoteAttributes : uint
    {
        None = 0,
        Used = 0x0001,
        Directory = 0x0002,
        ReadOnly = 0x0004,
    }

    public enum DiskType : byte
    {
        Hard = 1,
        CD = 2,
        Boot = 3,
    }
}
