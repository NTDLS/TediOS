namespace RunHyperV
{
    /// <summary>The command line, and the files that follow from it.</summary>
    internal sealed class Options
    {
        private const int DefaultCpus = 4;      //So that processes run on several CPUs at once.

        /// <summary>The directory with the files of the machine, Emulators\HyperV.</summary>
        public required string Directory { get; init; }

        public string Name { get; private set; } = "TediOS";

        public int Cpus { get; private set; } = DefaultCpus;

        public bool FromDisk { get; private set; }

        public bool NoWindow { get; private set; }

        public bool ChangeCD { get; private set; }

        /// <summary>The slow network adapter, a DEC 21140, to test its driver.</summary>
        public bool LegacyNetwork { get; private set; }

        /// <summary>
        /// Only for the copy of RunHyperV that has administrator rights, see Program: where it writes what went wrong. Otherwise
        /// null.
        /// </summary>
        public string? WorkerErrorPath { get; private set; }

        /// <summary>What Build.bat makes.</summary>
        public string SourceCDPath => Path.GetFullPath(@"..\..\Images\TediOS.iso", Directory);

        /// <summary>The copy that the machine uses, so that the CD can be built again while it runs.</summary>
        public string CDPath => Path.Combine(Directory, $"{Name}.iso");

        /// <summary>The CD that is in the drive can not be replaced, so a new one gets the other of two names.</summary>
        public string OtherCDPath => Path.Combine(Directory, $"{Name}-2.iso");

        public string DiskPath => Path.Combine(Directory, $"{Name}.vhdx");

        public string LogPath => Path.Combine(Directory, $"{Name}.log");

        /// <summary>Where the first serial port of the machine is connected to, for its log.</summary>
        public string LogPipe => $"{Name}-COM1";

        /// <summary>And the second one, for SendFile.</summary>
        public string FilePipe => $"{Name}-COM2";

        /// <summary>Returns null if the command line is wrong.</summary>
        public static Options? Parse(string[] args)
        {
            if (args.Length == 0 || args[0].StartsWith('-'))
            {
                return null;
            }
            var options = new Options { Directory = Path.TrimEndingDirectorySeparator(Path.GetFullPath(args[0])) };
            for (int index = 1; index < args.Length; index++)
            {
                string? value = index + 1 < args.Length ? args[index + 1] : null;
                switch (args[index])
                {
                    case "--from-disk":
                        options.FromDisk = true;
                        break;
                    case "--no-window":
                        options.NoWindow = true;
                        break;
                    case "--change-cd":
                        options.ChangeCD = true;
                        break;
                    case "--legacy-network":
                        options.LegacyNetwork = true;
                        break;
                    case "--name" when !string.IsNullOrWhiteSpace(value):
                        options.Name = value;
                        index++;
                        break;
                    case "--cpus" when int.TryParse(value, out int cpus) && cpus > 0:
                        options.Cpus = cpus;
                        index++;
                        break;
                    case "--worker" when value != null:
                        options.WorkerErrorPath = value;
                        index++;
                        break;
                    default:
                        return null;
                }
            }
            return options;
        }

        /// <summary>The command line for the copy with administrator rights.</summary>
        public List<string> GetWorkerArguments(string errorPath)
        {
            List<string> args = [Directory, "--name", Name, "--cpus", Cpus.ToString(), "--worker", errorPath];
            if (FromDisk)
            {
                args.Add("--from-disk");
            }
            if (NoWindow)
            {
                args.Add("--no-window");
            }
            if (ChangeCD)
            {
                args.Add("--change-cd");
            }
            if (LegacyNetwork)
            {
                args.Add("--legacy-network");
            }
            return args;
        }
    }
}
