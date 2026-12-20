using System.Text.RegularExpressions;
using FileTransfer.Protocol;

namespace FileTransfer.Cli
{
    /// <summary>A file or directory on TediOS, with its complete path.</summary>
    internal sealed record RemoteItem(string Path, RemoteEntry Entry);

    /// <summary>Paths on TediOS as tft takes them: / for \, any case for the disk, no \ at the end but for a disk.</summary>
    internal static class RemotePaths
    {
        public static string Normalize(string path)
        {
            string text = path.Trim().Replace('/', '\\');
            while (text.Contains(@"\\"))
            {
                text = text.Replace(@"\\", @"\");
            }
            if (text.Length < 2 || !char.IsAsciiLetter(text[0]) || text[1] != ':' || (text.Length > 2 && text[2] != '\\'))
            {
                throw new UsageException($"\"{path}\" is not a complete TediOS path: it starts with a disk, like C:\\APPS.");
            }
            text = char.ToUpperInvariant(text[0]) + text[1..];
            return text.Length <= 3 ? text[..2] + "\\" : text.TrimEnd('\\');
        }

        /// <summary>True for a path that ends with \ or /: its directory, not a name.</summary>
        public static bool EndsWithSeparator(string path) => path.EndsWith('\\') || path.EndsWith('/');
    }

    /// <summary>Paths on Windows, with * and ? in the last part.</summary>
    internal static class LocalPaths
    {
        /// <summary>The files and directories that a path names: itself, or what its wildcards match, sorted by name.</summary>
        public static IReadOnlyList<string> Expand(string path)
        {
            string name = Path.GetFileName(path);
            if (!Wildcard.Has(name))
            {
                if (!File.Exists(path) && !Directory.Exists(path))
                {
                    throw new FileNotFoundException($"{path} is not there.");
                }
                return new[] { path };
            }
            string directory = Path.GetDirectoryName(path) is { Length: > 0 } parent ? parent : ".";
            if (Wildcard.Has(directory))
            {
                throw new UsageException($"{path}: * and ? only work in the last part of a path.");
            }
            var matches = Directory.GetFileSystemEntries(directory, name).Order(StringComparer.OrdinalIgnoreCase).ToList();
            if (matches.Count == 0)
            {
                throw new FileNotFoundException($"Nothing matches {path}.");
            }
            return matches;
        }

        /// <summary>The name of a file or directory, also for "." and "directory\".</summary>
        public static string NameOf(string path) => Path.GetFileName(Path.TrimEndingDirectorySeparator(Path.GetFullPath(path)));
    }

    /// <summary>* for any characters, ? for one, without regard to case, as TediOS compares names.</summary>
    internal static class Wildcard
    {
        public static bool Has(string text) => text.IndexOfAny(['*', '?']) >= 0;

        public static bool Matches(string pattern, string name)
        {
            string regex = "^" + Regex.Escape(pattern).Replace(@"\*", ".*").Replace(@"\?", ".") + "$";
            return Regex.IsMatch(name, regex, RegexOptions.IgnoreCase | RegexOptions.CultureInvariant);
        }
    }
}
