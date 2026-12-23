using System.Diagnostics;
using System.IO.Pipes;

namespace RunHyperV
{
    /// <summary>The virtual machine. Needs administrator rights.</summary>
    internal sealed class Machine : IDisposable
    {
        private const int CopyTries = 10;
        private const int ConnectTime = 10000;

        private readonly HyperV _hyperV = new();
        private readonly Options _options;
        private readonly string _machine;       //The machine in a command.

        public Machine(Options options)
        {
            _options = options;
            //Not "Get-VM -Name", which is an error when there is none.
            _machine = $"(Get-VM | Where-Object Name -eq {HyperV.Quote(options.Name)})";
        }

        public void Dispose()
        {
            _hyperV.Dispose();
        }

        /// <summary>Starts it with the new CD, from the CD or its disk. Creates it the first time.</summary>
        public void Start()
        {
            if (GetCount() == 0)
            {
                Create();
            }
            TurnOff();

            string order = _options.FromDisk ? "IDE, CD" : "CD, IDE";
            _hyperV.Run(
                $"Set-VMProcessor -VM {_machine} -Count {_options.Cpus}",
                $"Set-VMBios -VM {_machine} -StartupOrder {order}, LegacyNetworkAdapter, Floppy");
            CopyCD(_options.CDPath);
            InsertCD(_options.CDPath);
            SetNetworkAdapter();
            _hyperV.Run(
                $@"Set-VMComPort -VM {_machine} -Number 1 -Path '\\.\pipe\{_options.LogPipe}'",
                $@"Set-VMComPort -VM {_machine} -Number 2 -Path '\\.\pipe\{_options.FilePipe}'",
                $"Start-VM -VM {_machine}");

            if (!_options.NoWindow)
            {
                OpenWindow();
            }
        }

        /// <summary>Gives the running machine the new CD.</summary>
        public void ChangeCD()
        {
            string[] values = _hyperV.Get($"{_machine}.State", $"({_machine}.DVDDrives | Select-Object -First 1).Path");
            if (values[0] != "Running")
            {
                throw new MachineException($"The virtual machine {_options.Name} is not running.");
            }
            bool isSame = values[1].Equals(_options.CDPath, StringComparison.OrdinalIgnoreCase);
            string path = isSame ? _options.OtherCDPath : _options.CDPath;
            CopyCD(path);
            InsertCD(path);
        }

        /// <summary>
        /// Writes everything that the machine sends to its first serial port to the log, until it is turned off. See
        /// Source\Apps\Kernel\Source\Drivers\SerialPort.cpp.
        /// </summary>
        public void SaveLog()
        {
            using var log = OpenLog(_options, FileMode.Open, FileAccess.Write);
            using var pipe = new NamedPipeClientStream(".", _options.LogPipe, PipeDirection.In);
            try
            {
                pipe.Connect(ConnectTime);
                byte[] buffer = new byte[4096];
                int count;
                while ((count = pipe.Read(buffer)) > 0)
                {
                    log.Write(buffer, 0, count);
                    log.Flush();
                }
            }
            catch (Exception ex) when (ex is IOException or TimeoutException or UnauthorizedAccessException)
            {
                throw new MachineException($"The virtual machine was started, but its log can not be read: {ex.Message}");
            }
        }

        /// <summary>One RunHyperV writes while another one reads, and the one of the previous run can still have it open.</summary>
        public static FileStream OpenLog(Options options, FileMode mode, FileAccess access)
        {
            return new FileStream(options.LogPath, mode, access, FileShare.ReadWrite | FileShare.Delete);
        }

        private int GetCount()
        {
            return int.Parse(_hyperV.Get($"@({_machine}).Count")[0]);
        }

        private void Create()
        {
            string name = HyperV.Quote(_options.Name);
            string disk = HyperV.Quote(_options.DiskPath);
            if (!File.Exists(_options.DiskPath))
            {
                _hyperV.Run($"New-VHD -Path {disk} -SizeBytes 256MB -Dynamic");
            }
            _hyperV.Run(
                $"New-VM -Name {name} -Generation 1 -MemoryStartupBytes 256MB -VHDPath {disk}",
                $"Set-VM -VM {_machine} -AutomaticCheckpointsEnabled $false");
        }

        private void TurnOff()
        {
            if (GetCount() > 1)
            {
                throw new MachineException($"There is more than one virtual machine with the name {_options.Name}.");
            }
            string[] values = _hyperV.Get($"{_machine}.Generation", $"{_machine}.State");
            if (values[0] != "1")
            {
                throw new MachineException($"The virtual machine {_options.Name} is generation {values[0]}, but TediOS needs "
                    + "generation 1. Rename or remove the machine, then a new one is created.");
            }
            if (values[1] == "Saved")
            {
                _hyperV.Run($"Remove-VMSavedState -VM {_machine}");
            }
            else if (values[1] != "Off")
            {
                _hyperV.Run($"Stop-VM -VM {_machine} -TurnOff -Force");
            }
        }

        private void CopyCD(string path)
        {
            for (int attempt = 1; ; attempt++)
            {
                try
                {
                    File.Copy(_options.SourceCDPath, path, true);
                    return;
                }
                catch (IOException) when (attempt < CopyTries)
                {
                    Thread.Sleep(500);      //Hyper-V can keep the old one open for a moment.
                }
            }
        }

        private void InsertCD(string path)
        {
            string iso = HyperV.Quote(path);
            bool hasDrive = _hyperV.Get($"@({_machine}.DVDDrives).Count")[0] != "0";
            _hyperV.Run(hasDrive
                ? $"Set-VMDvdDrive -VMDvdDrive ({_machine}.DVDDrives | Select-Object -First 1) -Path {iso}"
                : $"Add-VMDvdDrive -VM {_machine} -Path {iso}");
        }

        /// <summary>
        /// Gives it the kind of network adapter that was asked for, in place of the other kind and on the same switch. A new machine gets the
        /// Default Switch: that one gives it an address with DHCP, and reaches the internet through this system.
        /// </summary>
        private void SetNetworkAdapter()
        {
            string wanted = _options.LegacyNetwork ? "$_.IsLegacy" : "-not $_.IsLegacy";
            string[] values = _hyperV.Get(
                $"@({_machine}.NetworkAdapters | Where-Object {{ {wanted} }} | Where-Object SwitchName).Count",
                $"({_machine}.NetworkAdapters | Where-Object SwitchName | Select-Object -First 1).SwitchName",
                "(Get-VMSwitch | Sort-Object { $_.Name -ne 'Default Switch' } | Select-Object -First 1).Name");
            bool hasAdapter = values[0] != "0";
            string networkSwitch = values[1] != "" ? values[1] : values[2];
            if (!hasAdapter && networkSwitch != "")
            {
                string isLegacy = _options.LegacyNetwork ? "$true" : "$false";
                _hyperV.Run(
                    $"Get-VMNetworkAdapter -VM {_machine} | Remove-VMNetworkAdapter",
                    $"Add-VMNetworkAdapter -VM {_machine} -IsLegacy {isLegacy} -SwitchName {HyperV.Quote(networkSwitch)}");
            }
        }

        /// <summary>Displays the screen of the machine, unless it is open already.</summary>
        private void OpenWindow()
        {
            bool isOpen = Process.GetProcessesByName("vmconnect")
                .Any(process => process.MainWindowTitle.StartsWith($"{_options.Name} on ", StringComparison.OrdinalIgnoreCase));
            if (!isOpen)
            {
                var start = new ProcessStartInfo("vmconnect.exe") { UseShellExecute = true };
                start.ArgumentList.Add("localhost");
                start.ArgumentList.Add(_options.Name);
                Process.Start(start)?.Dispose();
            }
        }
    }
}
