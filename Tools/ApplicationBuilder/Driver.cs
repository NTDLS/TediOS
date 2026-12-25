namespace ApplicationBuilder
{
    /// <summary>A driver that the kernel loads: a directory in Source\Drivers.</summary>
    /// <param name="Name">Of its file, without the extension.</param>
    /// <param name="Objects">To link, in this order.</param>
    internal sealed record Driver(string Name, List<string> Objects)
    {
        public const string Extension = ".bxd";
    }
}
