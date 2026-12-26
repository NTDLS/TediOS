namespace RunVirtualBox
{
    /// <summary>The command line, and the files that follow from it.</summary>
    internal sealed class Options
    {
        private const int DefaultCpus = 4;      //So that processes run on several CPUs at once.

        /// <summary>The directory with the files of the machine, Emulators\VirtualBox.</summary>
        public required string Directory { get; init; }

        public string Name { get; private set; } = "TediOS";

        public int Cpus { get; private set; } = DefaultCpus;

        public bool FromDisk { get; private set; }

        /// <summary>From the USB image. The BIOS of VirtualBox can not do that, so this also sets Uefi.</summary>
        public bool FromUsb { get; private set; }

        public bool Uefi { get; private set; }

        /// <summary>The hard disk is an NVMe disk instead of a SATA disk. The BIOS of VirtualBox can not start from one, so this also sets Uefi.</summary>
        public bool Nvme { get; private set; }

        public bool NoWindow { get; private set; }

        /// <summary>What Build.bat makes: the CD, or the image for a USB stick.</summary>
        public string SourceImagePath => Path.GetFullPath(FromUsb ? @"..\..\Images\TediOS.img" : @"..\..\Images\TediOS.iso", Directory);

        /// <summary>The copy that the machine uses, so that the CD can be built again while it runs.</summary>
        public string CDPath => Path.Combine(Directory, $"{Name}.iso");

        /// <summary>The same for the USB stick, as a disk of VirtualBox.</summary>
        public string UsbPath => Path.Combine(Directory, $"{Name}-USB.vdi");

        public string DiskPath => Path.Combine(Directory, $"{Name}.vdi");

        /// <summary>What the machine sends to its first serial port.</summary>
        public string LogPath => Path.Combine(Directory, $"{Name}.log");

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
                    case "--usb":
                        options.FromUsb = true;
                        options.Uefi = true;
                        break;
                    case "--uefi":
                        options.Uefi = true;
                        break;
                    case "--nvme":
                        options.Nvme = true;
                        options.Uefi = true;
                        break;
                    case "--no-window":
                        options.NoWindow = true;
                        break;
                    case "--name" when !string.IsNullOrWhiteSpace(value):
                        options.Name = value;
                        index++;
                        break;
                    case "--cpus" when int.TryParse(value, out int cpus) && cpus > 0:
                        options.Cpus = cpus;
                        index++;
                        break;
                    default:
                        return null;
                }
            }
            return options.FromDisk && options.FromUsb ? null : options;
        }
    }
}
