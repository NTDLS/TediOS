using System.Text.RegularExpressions;

namespace ApplicationBuilder
{
    /// <summary>
    /// Knows if an object must be compiled again. Next to each is a file .state: the command that made it, and then two lines for
    /// the source and for every header that it includes, the path, and the time and size. When any of that is different, the
    /// object is out of date. Comparing for "different" instead of "newer" also finds an older file that was put back.
    /// </summary>
    internal sealed partial class ObjectState
    {
        //Many files include the same headers, so each is only looked up once.
        private readonly Dictionary<string, string> _stamps = new(StringComparer.OrdinalIgnoreCase);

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
            foreach (string path in ReadList(job))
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

        [GeneratedRegex(@"\\\r?\n")]
        private static partial Regex LineEnd();

        /// <summary>Spaces between names. A space in a name has a \ before it.</summary>
        [GeneratedRegex(@"(?<!\\)\s+")]
        private static partial Regex Space();
    }
}
