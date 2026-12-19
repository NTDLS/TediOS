using System.IO.Pipes;
using System.IO.Ports;

namespace SendFile
{
    /// <summary>A serial port of this PC, or the pipe that a serial port of a virtual machine is connected to.</summary>
    internal sealed class Port : IDisposable
    {
        private const string VirtualMachinePipe = "TediOS-COM2";     //See Tools\RunHyperV.
        private const int Speed = 115200;
        private const int ConnectTime = 3000;

        private readonly IDisposable _owner;

        public Stream Stream { get; }

        private Port(Stream stream, IDisposable owner)
        {
            Stream = stream;
            _owner = owner;
        }

        public void Dispose()
        {
            _owner.Dispose();
        }

        /// <summary>The port to use when the user did not name one.</summary>
        public static string Find()
        {
            if (Directory.GetFiles(@"\\.\pipe\").Any(pipe => Path.GetFileName(pipe) == VirtualMachinePipe))
            {
                return VirtualMachinePipe;
            }
            string[] ports = SerialPort.GetPortNames().Distinct().Order().ToArray();
            return ports.Length switch
            {
                0 => throw new IOException("This computer has no serial port, and no virtual machine with TediOS is running."),
                1 => ports[0],
                _ => throw new IOException($"Add the port to use after the name of the file: {string.Join(", ", ports)}")
            };
        }

        /// <summary>True for COM1, COM2 and so on.</summary>
        public static bool IsSerialPort(string name)
        {
            return name.StartsWith("COM", StringComparison.OrdinalIgnoreCase) && int.TryParse(name.AsSpan(3), out _);
        }

        public static async Task<Port> OpenAsync(string name, CancellationToken cancel)
        {
            if (IsSerialPort(name))
            {
                var serial = new SerialPort(name, Speed, Parity.None, 8, StopBits.One) { DtrEnable = true, RtsEnable = true };
                try
                {
                    serial.Open();
                    return new Port(serial.BaseStream, serial);
                }
                catch
                {
                    serial.Dispose();
                    throw;
                }
            }

            var pipe = new NamedPipeClientStream(".", name, PipeDirection.InOut, PipeOptions.Asynchronous);
            try
            {
                await pipe.ConnectAsync(ConnectTime, cancel);
                return new Port(pipe, pipe);
            }
            catch
            {
                await pipe.DisposeAsync();
                throw;
            }
        }
    }
}
