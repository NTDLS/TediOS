using System.Text.RegularExpressions;

namespace ApplicationBuilder
{
    /// <summary>
    /// Knows if an object must be compiled again. Next to each is a file .state: the command that made it, and then two lines for
    /// the source and for every header that it includes, the path, and the time and size. When any of that is different, the
    /// object is out of date. Comparing for "different" instead of "newer" also finds an older file that was put back.
    /// A new header can also take the place of another one, in a directory that the compiler searches earlier. So a header with the
    /// same name in such a directory is in the .state too, even if it was not used.
    /// </summary>
    internal sealed partial class ObjectState
    {
        //Many files include the same headers, so each is only looked up once.
        private readonly Dictionary<string, string> _stamps = new(StringComparer.OrdinalIgnoreCase);

        //By the options -I of a command, and then by header: see FindEarlier().
        private readonly Dictionary<string, Dictionary<string, List<string>>> _earlier = [];

        /// <summary>The file in which the compiler lists the files that it used, with -MMD.</summary>
        public static string GetListPath(string objectPath)
        {
            return objectPath + ".d";
        }

        private static string GetStatePath(string objectPath)
        {
            return objectPath + ".state";
        }

        /// <summary>True if the same command made the object from the same files.</summary>
        public bool IsCurrent(Job job)
        {
            string statePath = GetStatePath(job.Output);
            if (!File.Exists(job.Output) || !File.Exists(statePath))
            {
                return false;
            }
            string[] lines = File.ReadAllLines(statePath);
            if (lines.Length < 3 || lines[0] != job.CommandLine)
            {
                return false;
            }
            List<string> directories = GetIncludeDirectories(job);
            string key = string.Join('|', directories);
            if (!_earlier.TryGetValue(key, out Dictionary<string, List<string>>? allEarlier))
            {
                allEarlier = new(StringComparer.OrdinalIgnoreCase);
                _earlier.Add(key, allEarlier);
            }
            for (int index = 1; index + 1 < lines.Length; index += 2)
            {
                if (!_stamps.TryGetValue(lines[index], out string? stamp))
                {
                    stamp = GetStamp(new FileInfo(lines[index]));
                    _stamps.Add(lines[index], stamp);
                }
                if (stamp != lines[index + 1])
                {
                    return false;
                }
                if (!allEarlier.TryGetValue(lines[index], out List<string>? earlier))
                {
                    earlier = [.. FindEarlier(directories, lines[index])];
                    allEarlier.Add(lines[index], earlier);
                }
                if (earlier.Any(path => !lines.Contains(path, StringComparer.OrdinalIgnoreCase)))
                {
                    return false;
                }
            }
            return true;
        }

        /// <summary>Before compiling: what is there is not used again, also if the build is stopped.</summary>
        public static void Remove(Job job)
        {
            File.Delete(GetStatePath(job.Output));
            File.Delete(job.Output);
        }

        /// <summary>After compiling.</summary>
        public static void Save(Job job)
        {
            List<string> lines = [job.CommandLine];
            List<string> directories = GetIncludeDirectories(job);
            List<string> used = [.. ReadList(job)];
            foreach (string path in used.Concat(used.SelectMany(path => FindEarlier(directories, path))).Distinct(StringComparer.OrdinalIgnoreCase))
            {
                var info = new FileInfo(path);
                if (!info.Exists || info.LastWriteTimeUtc >= job.StartTime)
                {
                    return;     //Changed while it was compiled. Without a .state, it is compiled again next time.
                }
                lines.Add(path);
                lines.Add(GetStamp(info));
            }
            File.WriteAllLines(GetStatePath(job.Output), lines);
        }

        private static string GetStamp(FileInfo info)
        {
            return info.Exists ? $"{info.LastWriteTimeUtc.Ticks} {info.Length}" : "";
        }

        /// <summary>The compiler writes it for a makefile: "object: source header header", on several lines that end with \.</summary>
        private static IEnumerable<string> ReadList(Job job)
        {
            string text = LineEnd().Replace(File.ReadAllText(GetListPath(job.Output)), " ");
            return Space().Split(text.Trim()).Skip(1)
                .Select(name => name.Replace(@"\ ", " ").Replace("$$", "$"))
                .Select(name => Path.GetFullPath(name, job.Directory));
        }

        /// <summary>The directories of the options -I, in the order in which the compiler searches them.</summary>
        private static List<string> GetIncludeDirectories(Job job)
        {
            return [.. IncludeOption().Matches(job.Arguments)
                .Select(match => Path.GetFullPath(match.Groups[1].Value + match.Groups[2].Value, job.Directory).TrimEnd('\\'))];
        }

        /// <summary>The files that are there with the name of a header, but in a directory that is searched before its own.</summary>
        private static IEnumerable<string> FindEarlier(List<string> directories, string header)
        {
            for (int index = 1; index < directories.Count; index++)
            {
                if (header.StartsWith(directories[index] + '\\', StringComparison.OrdinalIgnoreCase))
                {
                    string name = header[(directories[index].Length + 1)..];
                    foreach (string path in directories.Take(index).Select(directory => Path.Combine(directory, name)).Where(File.Exists))
                    {
                        yield return path;
                    }
                }
            }
        }

        [GeneratedRegex("(?<=^|\\s)-I(?:\"([^\"]+)\"|([^\\s\"]+))")]
        private static partial Regex IncludeOption();

        [GeneratedRegex(@"\\\r?\n")]
        private static partial Regex LineEnd();

        /// <summary>Spaces between names. A space in a name has a \ before it.</summary>
        [GeneratedRegex(@"(?<!\\)\s+")]
        private static partial Regex Space();
    }
}
