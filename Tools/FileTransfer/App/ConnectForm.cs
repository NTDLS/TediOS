using FileTransfer.Protocol;

namespace FileTransfer
{
    /// <summary>
    /// Asks for the computer, and connects to it before it closes, so a mistake can be fixed right there. The controls
    /// are in ConnectForm.Designer.cs.
    /// </summary>
    public partial class ConnectForm : Form
    {
        private CancellationTokenSource? _attempt;

        public ConnectForm()
        {
            InitializeComponent();
        }

        internal ConnectForm(AppSettings settings, string? host)
            : this()
        {
            hostComboBox.Items.AddRange(settings.RecentHosts.ToArray());
            hostComboBox.Text = host ?? (settings.RecentHosts.Count > 0 ? settings.RecentHosts[0] : "");
        }

        public TediConnection? Connection { get; private set; }
        public string Host { get; private set; } = "";
        public int Port { get; private set; } = ProtocolInfo.DefaultPort;
        public string Password => passwordTextBox.Text;

        /// <summary>"host" or "host:port".</summary>
        public static bool TryParse(string text, out string host, out int port)
        {
            text = text.Trim();
            host = text;
            port = ProtocolInfo.DefaultPort;
            int colon = text.LastIndexOf(':');
            if (colon > 0 && text.IndexOf(':') == colon)
            {
                host = text[..colon];
                if (!int.TryParse(text[(colon + 1)..], out port) || port < 1 || port > 65535)
                {
                    return false;
                }
            }
            return host.Length > 0;
        }

        private async void ConnectButton_Click(object? sender, EventArgs e)
        {
            if (!TryParse(hostComboBox.Text, out string host, out int port))
            {
                statusLabel.Text = "Type an address, like 172.22.134.3 or 172.22.134.3:2424.";
                return;
            }
            SetBusy(true);
            statusLabel.ForeColor = SystemColors.ControlText;
            statusLabel.Text = $"Connecting to {host} port {port}...";
            _attempt = new CancellationTokenSource();
            try
            {
                Connection = await TediConnection.ConnectAsync(host, port, passwordTextBox.Text, _attempt.Token);
                Host = host;
                Port = port;
                DialogResult = DialogResult.OK;
            }
            catch (OperationCanceledException)
            {
            }
            catch (Exception ex)
            {
                statusLabel.ForeColor = Color.Firebrick;
                statusLabel.Text = ex.Message;
                SetBusy(false);
                (ex is RemoteException ? (Control)passwordTextBox : hostComboBox).Focus();
            }
        }

        private void SetBusy(bool busy)
        {
            connectButton.Enabled = !busy;
            hostComboBox.Enabled = !busy;
            passwordTextBox.Enabled = !busy;
        }

        private void ConnectForm_FormClosing(object? sender, FormClosingEventArgs e) => _attempt?.Cancel();
    }
}
