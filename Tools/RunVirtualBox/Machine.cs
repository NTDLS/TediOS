namespace RunVirtualBox
{
    /// <summary>The virtual machine.</summary>
    internal sealed class Machine
    {
        private const int Tries = 20;
        private const int TryTime = 500;

        private const string DiskSize = "256";      //In MB.
        private const string Sata = "SATA";         //The controller with the hard disk and the CD drive.
        private const string Nvme = "NVMe";         //Has the hard disk instead with --nvme.
        private const string DiskPort = "0";
        private const string CDPort = "1";
        private const string Usb = "USB";           //And the one with the USB stick.
        private const string UsbPort = "1";

        private readonly VirtualBox _virtualBox;
        private readonly Options _options;

        public Machine(Options options, VirtualBox virtualBox)
        {
            _options = options;
            _virtualBox = virtualBox;
        }

        /// <summary>Starts it with the new CD or USB stick, or from its disk. Creates it the first time.</summary>
        public void Start()
        {
            string? state = GetState();
            if (state == null)
            {
                Create();
            }
            else
            {
                TurnOff(state);
            }

            string[] order = _options.FromDisk ? ["disk", "dvd"] : ["dvd", "disk"];
            Retry(() => _virtualBox.Run("modifyvm", _options.Name, "--cpus", _options.Cpus.ToString(),
                "--firmware", _options.Uefi ? "efi" : "bios", "--boot1", order[0], "--boot2", order[1], "--boot3", "none", "--boot4", "none"));
            if (_options.Uefi)
            {
                //It remembers what it has started from, and tries that first. Without that, the CD and the USB stick come before the disk.
                _virtualBox.Run("modifynvram", _options.Name, "inituefivarstore");
            }
            InsertDisk();
            InsertUsb();
            InsertCD();
            Retry(() => File.Delete(_options.LogPath));     //Not the log of the previous run.
            _virtualBox.Run("startvm", _options.Name, "--type", _options.NoWindow ? "headless" : "gui");
        }

        public bool IsRunning()
        {
            return GetState() is not (null or "poweroff" or "aborted" or "saved" or "aborted-saved");
        }

        /// <summary>Returns the name that VirtualBox has for the state, like "running". Null if there is no such machine.</summary>
        private string? GetState()
        {
            return GetValue("VMState");
        }

        /// <summary>Returns a value of the machine, "" if it does not have that one. Null if there is no such machine.</summary>
        private string? GetValue(string key)
        {
            if (!_virtualBox.TryRun(out string output, "showvminfo", _options.Name, "--machinereadable"))
            {
                return output.Contains("VBOX_E_OBJECT_NOT_FOUND") ? null : throw new MachineException(output.Trim());
            }
            //Each line is like VMState="running" or "USB-1-0"="none".
            return output.Split('\n')
                .Select(line => line.Split('=', 2))
                .Where(parts => parts.Length == 2 && parts[0].Trim('"') == key)
                .Select(parts => parts[1].Trim().Trim('"'))
                .FirstOrDefault() ?? "";
        }

        private void Create()
        {
            string name = _options.Name;
            _virtualBox.Run("createvm", "--name", name, "--ostype", "Other_64", "--basefolder", _options.Directory, "--register");
            //The provider "minimal" tells TediOS how fast the clock of the CPU is.
            //The tablet is a mouse that enters and leaves the window by itself.
            _virtualBox.Run("modifyvm", name, "--memory", "256", "--vram", "32", "--ioapic", "on", "--paravirt-provider", "minimal",
                "--audio-enabled", "on", "--audio-out", "on", "--audio-controller", "hda", "--audio-codec", "stac9221",
                "--usb-xhci", "on", "--mouse", "usbtablet",
                "--uart1", "0x3F8", "4", "--uart-mode1", "file", _options.LogPath);
            //As in Bochs: port 12424 of this system leads to fileserv. Other systems can not use it.
            _virtualBox.Run("modifyvm", name, "--nic1", "nat", "--nic-type1", "82540EM", "--nat-pf1", "fileserv,tcp,127.0.0.1,12424,,2424");
            //When Hyper-V is turned on, the UEFI of VirtualBox crashes without this, see Documentation\Kernel\Boot.md.
            _virtualBox.Run("setextradata", name, "VBoxInternal/CPUM/MtrrVarCountIsVirtual", "0");
            _virtualBox.Run("storagectl", name, "--name", Sata, "--add", "sata", "--portcount", "2", "--bootable", "on");
            _virtualBox.Run("storagectl", name, "--name", Usb, "--add", "usb", "--bootable", "on");
        }

        private void TurnOff(string state)
        {
            if (state is "saved" or "aborted-saved")
            {
                _virtualBox.Run("discardstate", _options.Name);
            }
            else if (IsRunning())
            {
                _virtualBox.Run("controlvm", _options.Name, "poweroff");
            }
        }

        /// <summary>The hard disk, empty when it is new. It can have been on the other controller before.</summary>
        private void InsertDisk()
        {
            if (!File.Exists(_options.DiskPath))
            {
                _virtualBox.Run("createmedium", "disk", "--filename", _options.DiskPath, "--size", DiskSize);
            }
            string? nvmeDisk = GetValue($"{Nvme}-{DiskPort}-0");       //"" if the machine does not have the controller.
            if (_options.Nvme && nvmeDisk is (null or ""))
            {
                _virtualBox.Run("storagectl", _options.Name, "--name", Nvme, "--add", "pcie", "--controller", "NVMe", "--portcount", "1", "--bootable", "on");
            }
            string? otherDisk = _options.Nvme ? GetValue($"{Sata}-{DiskPort}-0") : nvmeDisk;
            if (otherDisk is not (null or "" or "none"))
            {
                Attach(_options.Nvme ? Sata : Nvme, DiskPort, "hdd", "none");
            }
            Attach(_options.Nvme ? Nvme : Sata, DiskPort, "hdd", _options.DiskPath);
        }

        /// <summary>A new USB stick from the image, or none. What was written to the previous one is gone.</summary>
        private void InsertUsb()
        {
            if (GetValue($"{Usb}-{UsbPort}-0") is not ("" or "none"))       //Taking out nothing is an error.
            {
                Attach(Usb, UsbPort, "hdd", "none");
            }
            if (File.Exists(_options.UsbPath))
            {
                _virtualBox.TryRun(out _, "closemedium", "disk", _options.UsbPath);     //Fails if VirtualBox does not know it.
                Retry(() => File.Delete(_options.UsbPath));
            }
            if (_options.FromUsb)
            {
                _virtualBox.Run("convertfromraw", _options.SourceImagePath, _options.UsbPath);
                Attach(Usb, UsbPort, "hdd", _options.UsbPath);
            }
        }

        /// <summary>The new CD. UEFI ignores the boot order of the machine, so the drive is empty when it has to start from something else.</summary>
        private void InsertCD()
        {
            if (_options.FromUsb || (_options.FromDisk && _options.Uefi))
            {
                Attach(Sata, CDPort, "dvddrive", "emptydrive");
                return;
            }
            Retry(() => File.Copy(_options.SourceImagePath, _options.CDPath, true));
            Attach(Sata, CDPort, "dvddrive", _options.CDPath);
        }

        private void Attach(string controller, string port, string type, string medium)
        {
            Retry(() => _virtualBox.Run("storageattach", _options.Name, "--storagectl", controller, "--port", port, "--device", "0",
                "--type", type, "--medium", medium));
        }

        /// <summary>VirtualBox keeps the machine and its files locked for a moment after it was turned off.</summary>
        private static void Retry(Action action)
        {
            for (int attempt = 1; ; attempt++)
            {
                try
                {
                    action();
                    return;
                }
                catch (Exception ex) when (ex is IOException or MachineException && attempt < Tries)
                {
                    Thread.Sleep(TryTime);
                }
            }
        }
    }
}
