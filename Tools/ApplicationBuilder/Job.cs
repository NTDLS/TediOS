using System.Collections.Concurrent;
using System.Diagnostics;

namespace ApplicationBuilder
{
    /// <summary>One run of a compiler, assembler or linker.</summary>
    internal sealed class Job
    {
        /// <summary>Windows allows 32,767 characters for the executable and its arguments.</summary>
        private const int MaximumArguments = 30000;

        /// <summary>For messages: the source, or the application.</summary>
        public required string Name { get; init; }

        public required string Executable { get; init; }

        public required string Arguments { get; init; }

        /// <summary>
        /// Where the arguments go when they are too long for Windows, as with the many files of a large library. The executable must
        /// understand @file, like the linker.
        /// </summary>
        public string? ArgumentsFile { get; init; }

        /// <summary>Where it runs.</summary>
        public required string Directory { get; init; }

        /// <summary>The file that it makes.</summary>
        public required string Output { get; init; }

        public string CommandLine => $"{Executable} {Arguments}";

        public DateTime StartTime { get; private set; }

        /// <summary>
        /// Runs jobs at the same time, on all processors but two, so that the system can still be used. After one fails no
        /// others start, and this throws when those that run have ended.
        /// </summary>
        public static void RunAll(IEnumerable<Job> jobs, Action<Job>? whenDone = null)
        {
            var failed = new ConcurrentQueue<string>();
            var options = new ParallelOptions { MaxDegreeOfParallelism = Math.Max(1, Environment.ProcessorCount - 2) };
            Parallel.ForEachAsync(jobs, options, async (job, _) =>
            {
                if (!failed.IsEmpty)
                {
                    return;
                }
                if (await job.RunAsync())
                {
                    whenDone?.Invoke(job);
                }
                else
                {
                    failed.Enqueue(job.Name);
                }
            }).GetAwaiter().GetResult();

            if (!failed.IsEmpty)
            {
                throw new BuildException($"Failed: {string.Join(", ", failed)}");
            }
        }

        /// <summary>Displays what the application says when it has ended, so that the messages of two do not mix.</summary>
        private async Task<bool> RunAsync()
        {
            string arguments = Arguments;
            if (ArgumentsFile != null && arguments.Length > MaximumArguments)
            {
                //In such a file, a backslash is for the character after it.
                await File.WriteAllTextAsync(ArgumentsFile, arguments.Replace('\\', '/'));
                arguments = $"@\"{ArgumentsFile}\"";
            }
            var start = new ProcessStartInfo(Executable, arguments)
            {
                WorkingDirectory = Directory,
                CreateNoWindow = true,
                RedirectStandardOutput = true,
                RedirectStandardError = true
            };
            StartTime = DateTime.UtcNow;
            using var process = Process.Start(start)!;
            var output = process.StandardOutput.ReadToEndAsync();
            var errors = process.StandardError.ReadToEndAsync();
            await process.WaitForExitAsync();

            string text = (await output + await errors).TrimEnd();
            if (text.Length > 0)
            {
                Console.WriteLine(text);
            }
            return process.ExitCode == 0;
        }
    }
}
