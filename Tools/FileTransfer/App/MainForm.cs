using FileTransfer.Protocol;
using System.Diagnostics;

namespace FileTransfer
{
    /// <summary>
    /// The window: disks and directories on the left, what is in the directory on the right, transfers at the bottom.
    /// Browsing uses one connection, transfers another (see TransferQueue). The controls are in MainForm.Designer.cs.
    /// </summary>
    public partial class MainForm : Form
    {
        private const string RemoteFormat = "FileTransfer.RemotePaths";

        private readonly AppSettings _settings = AppSettings.Load();
        private readonly FileIcons _icons;
        private readonly ToolStripItem[] _needConnection;
        private readonly string? _startHost;
        private string? _startDirectory;

        private TediConnection? _connection;
        private TransferQueue? _queue;
        private string _host = "";
        private int _port;
        private string _password = "";
        private IReadOnlyList<RemoteDisk> _disks = Array.Empty<RemoteDisk>();
        private string? _directory;                    //The directory displayed, null for the list of disks.
        private bool _syncingTree;
        private int _sortColumn;
        private bool _sortDescending;
        private (string[] Paths, bool Move)? _clipboard;    //Cut or copied on TediOS, for Paste.

        public MainForm()
            : this(null, null)
        {
        }

        public MainForm(string? host, string? directory)
        {
            InitializeComponent();
            _startHost = host;
            _startDirectory = directory;

            //What the designer can not hold: the icons of files and disks, which Windows gives for each type.
            _icons = new FileIcons(new Size(LogicalToDeviceUnits(16), LogicalToDeviceUnits(16)));
            directoryTree.ImageList = _icons.Images;
            fileList.SmallImageList = _icons.Images;
            transferList.SmallImageList = _icons.Images;
            fileList.ListViewItemSorter = new EntrySorter(this);

            _needConnection = new ToolStripItem[]
            {
                disconnectMenuItem, openMenuItem, downloadMenuItem, uploadFilesMenuItem, uploadDirectoryMenuItem, newDirectoryMenuItem,
                renameMenuItem, deleteMenuItem, editMenu, viewMenu, upButton, refreshButton, downloadButton, uploadButton,
                newDirectoryButton, renameButton, deleteButton, pathTextBox,
            };
            UpdateCommands();
        }



        // ------------------------------------------------------------------------------------------------------------
        // Events of the designer.

        private async void MainForm_Shown(object? sender, EventArgs e) => await ConnectAsync(_startHost);
        private async void Connect_Click(object? sender, EventArgs e) => await ConnectAsync(null);
        private void Disconnect_Click(object? sender, EventArgs e) => Disconnect();
        private void Exit_Click(object? sender, EventArgs e) => Close();
        private async void Open_Click(object? sender, EventArgs e) => await OpenSelectedAsync();
        private async void Download_Click(object? sender, EventArgs e) => await DownloadSelectedAsync();
        private async void TreeDownload_Click(object? sender, EventArgs e) => await DownloadTreeNodeAsync();
        private async void UploadFiles_Click(object? sender, EventArgs e) => await UploadFilesAsync();
        private async void UploadDirectory_Click(object? sender, EventArgs e) => await UploadDirectoryAsync();
        private async void NewDirectory_Click(object? sender, EventArgs e) => await NewDirectoryAsync(sender == treeNewDirectoryMenuItem);
        private void Rename_Click(object? sender, EventArgs e) => RenameSelected();
        private async void Delete_Click(object? sender, EventArgs e) => await DeleteSelectedAsync();
        private void Cut_Click(object? sender, EventArgs e) => ClipSelected(true);
        private void Copy_Click(object? sender, EventArgs e) => ClipSelected(false);
        private async void Paste_Click(object? sender, EventArgs e) => await PasteAsync();
        private void SelectAll_Click(object? sender, EventArgs e) => SelectAll();
        private void CopyPath_Click(object? sender, EventArgs e) => CopyPath();
        private async void Refresh_Click(object? sender, EventArgs e) => await RefreshAsync();
        private async void Up_Click(object? sender, EventArgs e) => await UpAsync();
        private async void SystemInfo_Click(object? sender, EventArgs e) => await ShowSystemAsync();
        private void CancelSelected_Click(object? sender, EventArgs e) => CancelTransfers(false);
        private void CancelAll_Click(object? sender, EventArgs e) => CancelTransfers(true);
        private void ClearFinished_Click(object? sender, EventArgs e) => ClearTransfers();
        private void ShowInExplorer_Click(object? sender, EventArgs e) => ShowTransferInExplorer();

        private async void PathTextBox_KeyDown(object? sender, KeyEventArgs e)
        {
            if (e.KeyCode == Keys.Enter)
            {
                e.SuppressKeyPress = true;
                string text = pathTextBox.Text.Trim();
                await NavigateAsync(text.Length == 0 ? null : text);
            }
        }

        private async void DirectoryTree_BeforeExpand(object? sender, TreeViewCancelEventArgs e)
        {
            if (e.Node != null)
            {
                await LoadChildrenAsync(e.Node);
            }
        }

        private async void DirectoryTree_AfterSelect(object? sender, TreeViewEventArgs e)
        {
            if (!_syncingTree && e.Node?.Tag is string path)
            {
                await NavigateAsync(path);
            }
        }

        private void DirectoryTree_NodeMouseClick(object? sender, TreeNodeMouseClickEventArgs e)
        {
            if (e.Button == MouseButtons.Right)
            {
                directoryTree.SelectedNode = e.Node;
            }
        }

        private void DirectoryTree_ItemDrag(object? sender, ItemDragEventArgs e)
        {
            if (e.Item is TreeNode { Tag: string path } && !RemotePath.IsRoot(path))
            {
                DoDragDrop(RemoteData(new[] { path }), DragDropEffects.Move | DragDropEffects.Copy);
            }
        }

        private void DirectoryTree_DragOver(object? sender, DragEventArgs e) => e.Effect = DropEffect(e, TreeDirectoryAt(e));
        private async void DirectoryTree_DragDrop(object? sender, DragEventArgs e) => await DropAsync(e, TreeDirectoryAt(e));

        private async void FileList_ItemActivate(object? sender, EventArgs e) => await OpenSelectedAsync();
        private void FileList_SelectedIndexChanged(object? sender, EventArgs e) => UpdateStatus();
        private void FileList_ItemDrag(object? sender, ItemDragEventArgs e) => StartDrag();
        private void FileList_DragOver(object? sender, DragEventArgs e) => e.Effect = DropEffect(e, DropDirectoryInList(e));
        private async void FileList_DragDrop(object? sender, DragEventArgs e) => await DropAsync(e, DropDirectoryInList(e));

        private void FileList_ColumnClick(object? sender, ColumnClickEventArgs e)
        {
            _sortDescending = e.Column == _sortColumn && !_sortDescending;
            _sortColumn = e.Column;
            fileList.Sort();
        }

        private void FileList_BeforeLabelEdit(object? sender, LabelEditEventArgs e)
        {
            if (_directory == null)
            {
                e.CancelEdit = true;
            }
        }

        private async void FileList_AfterLabelEdit(object? sender, LabelEditEventArgs e)
        {
            e.CancelEdit = true; //The list is read again instead.
            string name = e.Label?.Trim() ?? "";
            if (_directory == null || fileList.Items[e.Item].Tag is not RemoteEntry entry || name.Length == 0 || name == entry.Name)
            {
                return;
            }
            string directory = _directory;
            if (await RunAsync(c => c.MoveAsync(RemotePath.Combine(directory, entry.Name), RemotePath.Combine(directory, name))))
            {
                if (entry.IsDirectory)
                {
                    await RefreshTreeAsync(directory);
                }
                await NavigateAsync(directory, name);
            }
        }

        private async void FileList_KeyDown(object? sender, KeyEventArgs e)
        {
            if (e.KeyCode == Keys.F2)
            {
                RenameSelected();
            }
            else if (e.KeyCode == Keys.Back)
            {
                await UpAsync();
            }
            else if (e.KeyCode == Keys.Delete)
            {
                await DeleteSelectedAsync();
            }
            else if (e.Control && e.KeyCode == Keys.A)
            {
                SelectAll();
            }
            else if (e.Control && e.KeyCode == Keys.C)
            {
                ClipSelected(false);
            }
            else if (e.Control && e.KeyCode == Keys.X)
            {
                ClipSelected(true);
            }
            else if (e.Control && e.KeyCode == Keys.V)
            {
                await PasteAsync();
            }
            else
            {
                return;
            }
            e.Handled = true;
            e.SuppressKeyPress = true;
        }

        private void MainForm_FormClosing(object? sender, FormClosingEventArgs e)
        {
            if (_queue != null && _queue.Pending > 0 &&
                MessageBox.Show(this, $"{_queue.Pending} transfers have not finished. Stop them and close?", "FileTransfer",
                    MessageBoxButtons.YesNo, MessageBoxIcon.Question) != DialogResult.Yes)
            {
                e.Cancel = true;
                return;
            }
            Disconnect();
        }

        // ------------------------------------------------------------------------------------------------------------
        // The connection.

        private async Task ConnectAsync(string? host)
        {
            if (host != null && ConnectForm.TryParse(host, out string h, out int p))
            {
                //From the command line: try it without asking, and ask if it needs a password or fails.
                try
                {
                    Connected(await TediConnection.ConnectAsync(h, p, null), h, p, "");
                    return;
                }
                catch (Exception)
                {
                }
            }
            using var form = new ConnectForm(_settings, host);
            if (form.ShowDialog(this) == DialogResult.OK && form.Connection != null)
            {
                Connected(form.Connection, form.Host, form.Port, form.Password);
            }
        }

        private void Connected(TediConnection connection, string host, int port, string password)
        {
            Disconnect();
            _connection = connection;
            _host = host;
            _port = port;
            _password = password;
            _settings.Remember(host, port);
            var queue = new TransferQueue(cancel => TediConnection.ConnectAsync(host, port, password, cancel));
            queue.Changed += ShowTransfer;
            var uploadedInto = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            queue.Finished += async item =>
            {
                //When the queue is empty, the directory displayed is read again if something was uploaded into it.
                if (item.State == TransferState.Done && item.Direction == TransferDirection.Upload)
                {
                    uploadedInto.Add(RemotePath.GetParent(item.RemotePath));
                }
                if (queue.Pending <= 1)
                {
                    bool shown = _directory != null && uploadedInto.Contains(_directory);
                    uploadedInto.Clear();
                    if (shown && _queue == queue)
                    {
                        await RefreshAsync();
                    }
                }
            };
            _queue = queue;
            Text = $"FileTransfer - {host}";
            connectionStatusLabel.Text = $"Connected to {connection.ServerName} {connection.ServerVersion} on {host} port {port}";
            UpdateCommands();
            _ = LoadDisksAsync();
        }

        private void Disconnect()
        {
            _queue?.Dispose();
            _queue = null;
            _connection?.Dispose();
            _connection = null;
            _disks = Array.Empty<RemoteDisk>();
            _directory = null;
            directoryTree.Nodes.Clear();
            fileList.Items.Clear();
            pathTextBox.Text = "";
            Text = "FileTransfer";
            connectionStatusLabel.Text = "Not connected";
            itemsStatusLabel.Text = "";
            freeStatusLabel.Text = "";
            UpdateCommands();
        }

        private void UpdateCommands()
        {
            bool connected = _connection != null;
            foreach (var item in _needConnection)
            {
                item.Enabled = connected;
            }
            foreach (ToolStripItem item in listContextMenu.Items)
            {
                item.Enabled = connected;
            }
            foreach (ToolStripItem item in treeContextMenu.Items)
            {
                item.Enabled = connected;
            }
        }

        /// <summary>
        /// Runs something on the connection. What the server refuses is displayed; a lost connection is made again once,
        /// and the action tried again.
        /// </summary>
        private async Task<bool> RunAsync(Func<TediConnection, Task> action)
        {
            if (_connection == null)
            {
                return false;
            }
            UseWaitCursor = true;
            try
            {
                for (int attempt = 0; ; attempt++)
                {
                    try
                    {
                        await action(_connection);
                        return true;
                    }
                    catch (RemoteException ex)
                    {
                        MessageBox.Show(this, ex.Message, "TediOS says no", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                        return false;
                    }
                    catch (Exception ex) when (_connection != null && !_connection.IsConnected && attempt == 0)
                    {
                        connectionStatusLabel.Text = $"Connecting again: {ex.Message}";
                        try
                        {
                            var again = await TediConnection.ConnectAsync(_host, _port, _password);
                            _connection.Dispose();
                            _connection = again;
                            connectionStatusLabel.Text = $"Connected to {again.ServerName} {again.ServerVersion} on {_host} port {_port}";
                        }
                        catch (Exception lost)
                        {
                            Disconnect();
                            MessageBox.Show(this, $"The connection to {_host} was lost: {lost.Message}", "FileTransfer", MessageBoxButtons.OK, MessageBoxIcon.Error);
                            return false;
                        }
                    }
                    catch (Exception ex)
                    {
                        if (_connection != null && !_connection.IsConnected)
                        {
                            Disconnect();
                        }
                        MessageBox.Show(this, ex.Message, "FileTransfer", MessageBoxButtons.OK, MessageBoxIcon.Error);
                        return false;
                    }
                }
            }
            finally
            {
                UseWaitCursor = false;
            }
        }

        // ------------------------------------------------------------------------------------------------------------
        // Disks, directories and the tree.

        private async Task LoadDisksAsync()
        {
            await RunAsync(async c =>
            {
                _disks = await c.ListDisksAsync();
                directoryTree.BeginUpdate();
                directoryTree.Nodes.Clear();
                foreach (var disk in _disks)
                {
                    int image = DiskImage(disk);
                    var node = new TreeNode($"{disk.Letter}: {disk.TypeName}", image, image) { Tag = disk.Root };
                    node.Nodes.Add(new TreeNode("..."));
                    directoryTree.Nodes.Add(node);
                }
                directoryTree.EndUpdate();
            });
            var start = _disks.FirstOrDefault(d => d.Letter == 'C') ?? _disks.FirstOrDefault();
            string? directory = _startDirectory ?? start?.Root;
            _startDirectory = null;
            await NavigateAsync(directory);
        }

        private int DiskImage(RemoteDisk disk) => disk.Type switch
        {
            DiskType.CD => _icons.CD,
            DiskType.Boot => _icons.BootDisk,
            _ => _icons.HardDisk,
        };

        private static bool NotLoaded(TreeNode node) => node.Nodes.Count == 1 && node.Nodes[0].Tag == null;

        /// <summary>Reads the directories below a node the first time it opens, or again.</summary>
        private async Task LoadChildrenAsync(TreeNode node, bool again = false)
        {
            if (node.Tag is not string path || (!again && !NotLoaded(node)))
            {
                return;
            }
            IReadOnlyList<RemoteEntry>? entries = null;
            if (!await RunAsync(async c => entries = await c.ListAsync(path)) || entries == null)
            {
                return;
            }
            var open = node.Nodes.Cast<TreeNode>().Where(n => n.IsExpanded).Select(n => n.Text).ToHashSet(StringComparer.OrdinalIgnoreCase);
            directoryTree.BeginUpdate();
            node.Nodes.Clear();
            foreach (var directory in entries.Where(e => e.IsDirectory).OrderBy(e => e.Name, StringComparer.OrdinalIgnoreCase))
            {
                var child = new TreeNode(directory.Name, _icons.Directory, _icons.Directory) { Tag = RemotePath.Combine(path, directory.Name) };
                child.Nodes.Add(new TreeNode("..."));
                node.Nodes.Add(child);
            }
            directoryTree.EndUpdate();
            foreach (TreeNode child in node.Nodes)
            {
                if (open.Contains(child.Text))
                {
                    child.Expand();
                }
            }
        }

        /// <summary>Opens the tree down to the directory, and selects it there.</summary>
        private async Task SelectInTreeAsync(string? path)
        {
            _syncingTree = true;
            try
            {
                if (path == null)
                {
                    directoryTree.SelectedNode = null;
                    return;
                }
                var node = directoryTree.Nodes.Cast<TreeNode>().FirstOrDefault(n => string.Equals(n.Tag as string, path[..3], StringComparison.OrdinalIgnoreCase));
                foreach (string part in path[3..].Split('\\', StringSplitOptions.RemoveEmptyEntries))
                {
                    if (node == null)
                    {
                        break;
                    }
                    await LoadChildrenAsync(node);
                    var child = node.Nodes.Cast<TreeNode>().FirstOrDefault(n => string.Equals(n.Text, part, StringComparison.OrdinalIgnoreCase));
                    if (child == null)
                    {
                        break;
                    }
                    node = child;
                }
                if (node != null)
                {
                    directoryTree.SelectedNode = node;
                    node.EnsureVisible();
                }
            }
            finally
            {
                _syncingTree = false;
            }
        }

        private TreeNode? FindNode(string path)
        {
            foreach (TreeNode disk in directoryTree.Nodes)
            {
                var found = FindNode(disk, path);
                if (found != null)
                {
                    return found;
                }
            }
            return null;
        }

        private static TreeNode? FindNode(TreeNode node, string path)
        {
            if (node.Tag is not string nodePath)
            {
                return null;
            }
            if (string.Equals(nodePath, path, StringComparison.OrdinalIgnoreCase))
            {
                return node;
            }
            string prefix = nodePath.TrimEnd('\\') + "\\";
            if (!path.StartsWith(prefix, StringComparison.OrdinalIgnoreCase))
            {
                return null;
            }
            foreach (TreeNode child in node.Nodes)
            {
                var found = FindNode(child, path);
                if (found != null)
                {
                    return found;
                }
            }
            return null;
        }

        /// <summary>Reads the directories of a node again, if it was read already: after something changed in it.</summary>
        private async Task RefreshTreeAsync(string directory)
        {
            var node = FindNode(directory);
            if (node != null && !NotLoaded(node))
            {
                await LoadChildrenAsync(node, true);
            }
        }

        private string? TreeDirectoryAt(DragEventArgs e)
            => directoryTree.GetNodeAt(directoryTree.PointToClient(new Point(e.X, e.Y)))?.Tag as string;

        // ------------------------------------------------------------------------------------------------------------
        // The list.

        /// <summary>Displays a directory, or the disks for null.</summary>
        private async Task NavigateAsync(string? directory, string? select = null)
        {
            if (directory != null)
            {
                directory = directory.Replace('/', '\\');
                if (directory.Length == 2 && directory[1] == ':')
                {
                    directory += "\\";
                }
                directory = RemotePath.IsRoot(directory) ? directory[..2].ToUpperInvariant() + "\\" : directory.TrimEnd('\\');
            }
            IReadOnlyList<RemoteEntry>? entries = null;
            if (directory != null && !await RunAsync(async c => entries = await c.ListAsync(directory)))
            {
                pathTextBox.Text = _directory ?? "";
                return;
            }

            _directory = directory;
            pathTextBox.Text = directory ?? "";
            fileList.BeginUpdate();
            fileList.Items.Clear();
            if (directory == null)
            {
                nameColumn.Text = "Disk";
                foreach (var disk in _disks)
                {
                    fileList.Items.Add(new ListViewItem(new[]
                    {
                        $"{disk.Letter}:", disk.Capacity > 0 ? $"{FormatSize(disk.Free)} free" : "",
                        disk.TypeName + (disk.ReadOnly ? ", read-only" : ""), disk.Capacity > 0 ? $"of {FormatSize(disk.Capacity)}" : "", "",
                    }, DiskImage(disk))
                    { Tag = disk });
                }
            }
            else
            {
                nameColumn.Text = "Name";
                foreach (var entry in entries!)
                {
                    fileList.Items.Add(MakeItem(entry));
                }
                var chosen = select == null ? null : fileList.Items.Cast<ListViewItem>().FirstOrDefault(i => string.Equals(i.Text, select, StringComparison.OrdinalIgnoreCase));
                if (chosen != null)
                {
                    chosen.Selected = true;
                    chosen.Focused = true;
                    chosen.EnsureVisible();
                }
            }
            fileList.EndUpdate();
            UpdateStatus();
            await SelectInTreeAsync(directory);
        }

        private ListViewItem MakeItem(RemoteEntry entry)
        {
            int image;
            string type;
            if (entry.IsDirectory)
            {
                image = _icons.Directory;
                type = "Directory";
            }
            else
            {
                (image, type) = _icons.ForFile(entry.Name);
            }
            if (entry.IsReadOnly)
            {
                type += ", read-only";
            }
            return new ListViewItem(new[]
            {
                entry.Name, entry.IsDirectory ? "" : FormatSize(entry.Size), type,
                entry.Modified?.ToString("g") ?? "", entry.Created?.ToString("g") ?? "",
            }, image)
            { Tag = entry };
        }

        internal static string FormatSize(long bytes)
        {
            if (bytes < 1024)
            {
                return $"{bytes} bytes";
            }
            string[] units = { "KB", "MB", "GB" };
            double size = bytes / 1024.0;
            int unit = 0;
            while (size >= 1024 && unit < units.Length - 1)
            {
                size /= 1024;
                unit++;
            }
            return $"{size:#,0.#} {units[unit]}";
        }

        private void UpdateStatus()
        {
            int selected = fileList.SelectedItems.Count;
            itemsStatusLabel.Text = selected > 0 ? $"{selected} of {fileList.Items.Count} selected" : $"{fileList.Items.Count} items";
            var disk = _directory == null ? null : DiskOf(_directory);
            freeStatusLabel.Text = disk is { Capacity: > 0 } ? $"{disk.Letter}: {FormatSize(disk.Free)} free of {FormatSize(disk.Capacity)}" : "";
        }

        private RemoteDisk? DiskOf(string path)
            => _disks.FirstOrDefault(d => char.ToUpperInvariant(d.Letter) == char.ToUpperInvariant(path[0]));

        private bool DirectoryIsReadOnly(string directory) => DiskOf(directory)?.ReadOnly == true;

        private async Task RefreshAsync()
        {
            if (_connection == null)
            {
                return;
            }
            string? selected = fileList.FocusedItem?.Text;
            await RunAsync(async c => _disks = await c.ListDisksAsync());
            if (_directory != null)
            {
                await RefreshTreeAsync(_directory);
            }
            await NavigateAsync(_directory, selected);
        }

        private async Task UpAsync()
        {
            if (_directory != null)
            {
                await NavigateAsync(RemotePath.IsRoot(_directory) ? null : RemotePath.GetParent(_directory));
            }
        }

        private List<RemoteEntry> SelectedEntries()
            => fileList.SelectedItems.Cast<ListViewItem>().Select(i => i.Tag).OfType<RemoteEntry>().ToList();

        private string[] SelectedPaths()
            => _directory == null ? Array.Empty<string>() : SelectedEntries().Select(e => RemotePath.Combine(_directory, e.Name)).ToArray();

        private void SelectAll()
        {
            foreach (ListViewItem item in fileList.Items)
            {
                item.Selected = true;
            }
        }

        private void CopyPath()
        {
            var paths = SelectedPaths();
            string text = paths.Length > 0 ? string.Join(Environment.NewLine, paths) : _directory ?? "";
            if (text.Length > 0)
            {
                Clipboard.SetText(text);
            }
        }

        // ------------------------------------------------------------------------------------------------------------
        // Changing things on TediOS.

        private async Task OpenSelectedAsync()
        {
            if (fileList.SelectedItems.Count != 1)
            {
                return;
            }
            switch (fileList.SelectedItems[0].Tag)
            {
                case RemoteDisk disk:
                    await NavigateAsync(disk.Root);
                    break;
                case RemoteEntry { IsDirectory: true } directory:
                    await NavigateAsync(RemotePath.Combine(_directory!, directory.Name));
                    break;
                case RemoteEntry file when _queue != null:
                    OpenFile(_queue, file);
                    break;
            }
        }

        /// <summary>A copy in the temporary directory, opened with what Windows opens it with.</summary>
        private void OpenFile(TransferQueue queue, RemoteEntry file)
        {
            string local = Path.Combine(Path.GetTempPath(), "FileTransfer", _host.Replace(':', '_'), file.Name);
            var item = new TransferItem(TransferDirection.Download, RemotePath.Combine(_directory!, file.Name), local, file.Size, true, file.Modified);
            void Open(TransferItem done)
            {
                if (done != item)
                {
                    return;
                }
                queue.Finished -= Open;
                if (done.State == TransferState.Done)
                {
                    try
                    {
                        Process.Start(new ProcessStartInfo(local) { UseShellExecute = true });
                    }
                    catch (Exception ex)
                    {
                        MessageBox.Show(this, ex.Message, "FileTransfer", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                    }
                }
            }
            queue.Finished += Open;
            queue.Add(item);
        }

        private async Task NewDirectoryAsync(bool inTreeNode)
        {
            string? directory = inTreeNode && directoryTree.SelectedNode?.Tag is string node ? node : _directory;
            if (directory == null)
            {
                return;
            }
            string? name = InputForm.Ask(this, "New directory", $"A name for the new directory in {directory}:", "New directory");
            if (name == null)
            {
                return;
            }
            if (await RunAsync(c => c.CreateDirectoryAsync(RemotePath.Combine(directory, name))))
            {
                await RefreshTreeAsync(directory);
                if (string.Equals(directory, _directory, StringComparison.OrdinalIgnoreCase))
                {
                    await NavigateAsync(_directory, name);
                }
            }
        }

        private void RenameSelected()
        {
            if (_directory != null && fileList.SelectedItems.Count == 1)
            {
                fileList.SelectedItems[0].BeginEdit();
            }
        }

        private async Task DeleteSelectedAsync()
        {
            var entries = SelectedEntries();
            if (_directory == null || entries.Count == 0)
            {
                return;
            }
            bool directories = entries.Any(e => e.IsDirectory);
            string question = entries.Count == 1
                ? (directories ? $"Delete the directory \"{entries[0].Name}\" and everything in it?" : $"Delete \"{entries[0].Name}\"?")
                : $"Delete these {entries.Count} items{(directories ? ", and everything in the directories" : "")}?";
            if (MessageBox.Show(this, question + " This can not be undone.", "Delete", MessageBoxButtons.YesNo, MessageBoxIcon.Warning) != DialogResult.Yes)
            {
                return;
            }
            string directory = _directory;
            await RunAsync(async c =>
            {
                foreach (var entry in entries)
                {
                    await c.DeleteAsync(RemotePath.Combine(directory, entry.Name));
                }
            });
            await RefreshAsync();
        }

        private void ClipSelected(bool move)
        {
            var paths = SelectedPaths();
            if (paths.Length > 0)
            {
                _clipboard = (paths, move);
                itemsStatusLabel.Text = $"{paths.Length} items to {(move ? "move" : "copy")}: Paste them in another directory";
            }
        }

        /// <summary>What was cut or copied on TediOS goes here; files copied in Windows are uploaded.</summary>
        private async Task PasteAsync()
        {
            if (_directory == null)
            {
                return;
            }
            if (Clipboard.ContainsFileDropList())
            {
                await UploadAsync(Clipboard.GetFileDropList().Cast<string>().ToArray(), _directory);
            }
            else if (_clipboard is { } clip)
            {
                await MoveOrCopyAsync(clip.Paths, _directory, clip.Move);
                if (clip.Move)
                {
                    _clipboard = null;
                }
            }
        }

        private async Task MoveOrCopyAsync(string[] paths, string target, bool move)
        {
            if (DirectoryIsReadOnly(target))
            {
                MessageBox.Show(this, $"{target[..2]} is read-only.", "FileTransfer", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                return;
            }
            var changed = new HashSet<string>(StringComparer.OrdinalIgnoreCase) { target };
            await RunAsync(async c =>
            {
                foreach (string path in paths)
                {
                    string to = RemotePath.Combine(target, RemotePath.GetName(path));
                    if (string.Equals(path, to, StringComparison.OrdinalIgnoreCase))
                    {
                        if (move)
                        {
                            continue;
                        }
                        to = await FreeNameAsync(c, target, RemotePath.GetName(path));
                    }
                    if (move)
                    {
                        await c.MoveAsync(path, to);
                        changed.Add(RemotePath.GetParent(path));
                    }
                    else
                    {
                        await c.CopyAsync(path, to);
                    }
                }
            });
            foreach (string directory in changed)
            {
                await RefreshTreeAsync(directory);
            }
            await RefreshAsync();
        }

        /// <summary>"Name - Copy.txt", "Name - Copy 2.txt"...: the first that is not taken.</summary>
        private static async Task<string> FreeNameAsync(TediConnection c, string directory, string name)
        {
            string stem = Path.GetFileNameWithoutExtension(name);
            string extension = Path.GetExtension(name);
            for (int n = 1; ; n++)
            {
                string candidate = RemotePath.Combine(directory, $"{stem} - Copy{(n > 1 ? " " + n : "")}{extension}");
                if (await c.TryGetInfoAsync(candidate) == null)
                {
                    return candidate;
                }
            }
        }

        private async Task ShowSystemAsync()
        {
            RemoteSystem? system = null;
            if (await RunAsync(async c => system = await c.GetSystemAsync()) && system != null)
            {
                MessageBox.Show(this,
                    $"Address: {system.Ip}\nProcessors: {system.Cpus}\nMemory: {FormatSize(system.MemoryUsedBytes)} used of {FormatSize(system.MemoryBytes)}\n" +
                    $"Running for: {system.Uptime:d\\.hh\\:mm\\:ss}\nClients of FILESERV: {system.Clients}\nSystem call version: {system.SysCallVersion}",
                    $"TediOS on {_host}", MessageBoxButtons.OK, MessageBoxIcon.Information);
            }
        }

        // ------------------------------------------------------------------------------------------------------------
        // Transfers.

        private async Task DownloadSelectedAsync()
        {
            var entries = SelectedEntries();
            if (_directory == null || entries.Count == 0)
            {
                MessageBox.Show(this, "Select the files and directories to download first.", "Download", MessageBoxButtons.OK, MessageBoxIcon.Information);
                return;
            }
            await DownloadAsync(_directory, entries);
        }

        private async Task DownloadTreeNodeAsync()
        {
            if (directoryTree.SelectedNode?.Tag is string path && !RemotePath.IsRoot(path))
            {
                RemoteEntry? entry = null;
                if (await RunAsync(async c => entry = await c.GetInfoAsync(path)) && entry != null)
                {
                    await DownloadAsync(RemotePath.GetParent(path), new List<RemoteEntry> { entry });
                }
            }
        }

        /// <summary>Yes replaces, No skips what is there, Cancel stops. Null for Cancel.</summary>
        private bool? AskReplace(string title, IReadOnlyList<string> existing, string target)
        {
            if (existing.Count == 0)
            {
                return false;
            }
            string what = existing.Count == 1 ? $"\"{existing[0]}\" is" : $"{existing.Count} of them are";
            var answer = MessageBox.Show(this,
                $"{what} in {target} already. Replace the files that are there?\n\nNo copies only the files that are not there yet.",
                title, MessageBoxButtons.YesNoCancel, MessageBoxIcon.Question);
            return answer == DialogResult.Cancel ? null : answer == DialogResult.Yes;
        }

        private async Task DownloadAsync(string directory, List<RemoteEntry> entries)
        {
            if (_queue == null)
            {
                return;
            }
            using var dialog = new FolderBrowserDialog
            {
                Description = $"Where to put {(entries.Count == 1 ? entries[0].Name : $"these {entries.Count} items")}",
                UseDescriptionForTitle = true,
                InitialDirectory = Directory.Exists(_settings.DownloadDirectory) ? _settings.DownloadDirectory : Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments),
            };
            if (dialog.ShowDialog(this) != DialogResult.OK)
            {
                return;
            }
            string target = dialog.SelectedPath;
            _settings.DownloadDirectory = target;
            _settings.Save();
            if (AskReplace("Download", entries.Where(e => Path.Exists(Path.Combine(target, e.Name))).Select(e => e.Name).ToList(), target) is not bool replace)
            {
                return;
            }

            //The directories are read here, the files go to the queue.
            var files = new List<TransferItem>();
            bool ok = await RunAsync(async c =>
            {
                async Task Add(string remoteDirectory, RemoteEntry entry, string localDirectory)
                {
                    string remote = RemotePath.Combine(remoteDirectory, entry.Name);
                    string local = Path.Combine(localDirectory, entry.Name);
                    if (!entry.IsDirectory)
                    {
                        files.Add(new TransferItem(TransferDirection.Download, remote, local, entry.Size, replace, entry.Modified));
                        return;
                    }
                    Directory.CreateDirectory(local);
                    foreach (var child in await c.ListAsync(remote))
                    {
                        await Add(remote, child, local);
                    }
                }
                foreach (var entry in entries)
                {
                    await Add(directory, entry, target);
                }
            });
            if (ok)
            {
                foreach (var file in files)
                {
                    _queue.Add(file);
                }
            }
        }

        private async Task UploadFilesAsync()
        {
            if (_directory == null)
            {
                MessageBox.Show(this, "Open the directory to upload into first.", "Upload", MessageBoxButtons.OK, MessageBoxIcon.Information);
                return;
            }
            using var dialog = new OpenFileDialog { Multiselect = true, Title = $"Upload into {_directory}" };
            if (dialog.ShowDialog(this) == DialogResult.OK)
            {
                await UploadAsync(dialog.FileNames, _directory);
            }
        }

        private async Task UploadDirectoryAsync()
        {
            if (_directory == null)
            {
                return;
            }
            using var dialog = new FolderBrowserDialog { Description = $"A directory to upload into {_directory}", UseDescriptionForTitle = true };
            if (dialog.ShowDialog(this) == DialogResult.OK)
            {
                await UploadAsync(new[] { dialog.SelectedPath }, _directory);
            }
        }

        /// <summary>Files and directories of this PC go into a directory on TediOS. The directories are made here, the files queued.</summary>
        private async Task UploadAsync(string[] localPaths, string target)
        {
            if (_queue == null)
            {
                return;
            }
            if (DirectoryIsReadOnly(target))
            {
                MessageBox.Show(this, $"{target[..2]} is read-only.", "Upload", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                return;
            }
            IReadOnlyList<RemoteEntry>? there = null;
            if (!await RunAsync(async c => there = await c.ListAsync(target)) || there == null)
            {
                return;
            }
            var names = there.Select(e => e.Name).ToHashSet(StringComparer.OrdinalIgnoreCase);
            var existing = localPaths.Select(p => Path.GetFileName(p.TrimEnd('\\'))).Where(names.Contains).ToList();
            if (AskReplace("Upload", existing, target) is not bool replace)
            {
                return;
            }

            var files = new List<TransferItem>();
            bool madeDirectories = false;
            bool ok = await RunAsync(async c =>
            {
                async Task Add(string local, string remoteDirectory)
                {
                    string remote = RemotePath.Combine(remoteDirectory, Path.GetFileName(local.TrimEnd('\\')));
                    if (File.Exists(local))
                    {
                        files.Add(new TransferItem(TransferDirection.Upload, remote, local, new FileInfo(local).Length, replace));
                        return;
                    }
                    if (!Directory.Exists(local))
                    {
                        return;
                    }
                    var info = await c.TryGetInfoAsync(remote);
                    if (info == null)
                    {
                        await c.CreateDirectoryAsync(remote);
                        madeDirectories = true;
                    }
                    else if (!info.IsDirectory)
                    {
                        throw new RemoteException(RemoteError.Exists, $"{remote} is a file, not a directory.");
                    }
                    foreach (string child in Directory.EnumerateFileSystemEntries(local))
                    {
                        await Add(child, remote);
                    }
                }
                foreach (string local in localPaths)
                {
                    await Add(local, target);
                }
            });
            if (madeDirectories)
            {
                await RefreshTreeAsync(target);
                if (string.Equals(target, _directory, StringComparison.OrdinalIgnoreCase))
                {
                    await NavigateAsync(_directory);
                }
            }
            if (ok)
            {
                foreach (var file in files)
                {
                    _queue.Add(file);
                }
            }
        }

        private void ShowTransfer(TransferItem item)
        {
            if (item.Row == null)
            {
                int image = _icons.ForFile(item.Name).Index;
                item.Row = new ListViewItem(new string[6], image) { Tag = item };
                transferList.Items.Add(item.Row);
                item.Row.EnsureVisible();
            }
            var row = item.Row;
            row.SubItems[0].Text = item.Name;
            row.SubItems[1].Text = item.Direction == TransferDirection.Upload ? "Upload" : "Download";
            row.SubItems[2].Text = FormatSize(item.Size);
            row.SubItems[3].Text = item.Size > 0 ? $"{item.Done * 100 / item.Size}%" : (item.State == TransferState.Done ? "100%" : "");
            row.SubItems[4].Text = item.State switch
            {
                TransferState.Waiting => "Waiting",
                TransferState.Running => $"{FormatSize(item.Done)} so far",
                TransferState.Done => "Done",
                TransferState.Skipped => $"Skipped: {item.Message}",
                TransferState.Failed => $"Failed: {item.Message}",
                _ => "Cancelled",
            };
            row.SubItems[5].Text = item.Direction == TransferDirection.Upload ? item.RemotePath : item.LocalPath;
            row.ForeColor = item.State switch
            {
                TransferState.Failed => Color.Firebrick,
                TransferState.Cancelled or TransferState.Skipped => SystemColors.GrayText,
                _ => SystemColors.WindowText,
            };
        }

        private void CancelTransfers(bool all)
        {
            var rows = all ? transferList.Items.Cast<ListViewItem>() : transferList.SelectedItems.Cast<ListViewItem>();
            foreach (var item in rows.Select(r => r.Tag).OfType<TransferItem>().Where(i => !i.IsFinished).ToList())
            {
                item.Cancel.Cancel();
                if (item.State == TransferState.Waiting)
                {
                    item.State = TransferState.Cancelled;
                    ShowTransfer(item);
                }
            }
        }

        private void ClearTransfers()
        {
            foreach (var row in transferList.Items.Cast<ListViewItem>().Where(r => r.Tag is TransferItem { IsFinished: true }).ToList())
            {
                transferList.Items.Remove(row);
            }
        }

        private void ShowTransferInExplorer()
        {
            if (transferList.SelectedItems.Count == 1 && transferList.SelectedItems[0].Tag is TransferItem { Direction: TransferDirection.Download } item && File.Exists(item.LocalPath))
            {
                Process.Start("explorer.exe", $"/select,\"{item.LocalPath}\"");
            }
        }

        // ------------------------------------------------------------------------------------------------------------
        // Dragging: files from Windows are uploaded, items of TediOS are moved (or copied with Ctrl) to another directory.

        private static DataObject RemoteData(string[] paths)
        {
            var data = new DataObject();
            data.SetData(RemoteFormat, paths);
            data.SetText(string.Join(Environment.NewLine, paths));
            return data;
        }

        private void StartDrag()
        {
            var paths = SelectedPaths();
            if (paths.Length > 0)
            {
                DoDragDrop(RemoteData(paths), DragDropEffects.Move | DragDropEffects.Copy);
            }
        }

        /// <summary>The directory under the mouse in the list, or else the one displayed.</summary>
        private string? DropDirectoryInList(DragEventArgs e)
        {
            var point = fileList.PointToClient(new Point(e.X, e.Y));
            return fileList.GetItemAt(point.X, point.Y)?.Tag switch
            {
                RemoteEntry { IsDirectory: true } directory when _directory != null => RemotePath.Combine(_directory, directory.Name),
                RemoteDisk disk => disk.Root,
                _ => _directory,
            };
        }

        private DragDropEffects DropEffect(DragEventArgs e, string? directory)
        {
            if (_connection == null || directory == null || DirectoryIsReadOnly(directory))
            {
                return DragDropEffects.None;
            }
            if (e.Data?.GetDataPresent(DataFormats.FileDrop) == true)
            {
                return DragDropEffects.Copy;
            }
            if (e.Data?.GetData(RemoteFormat) is string[] paths)
            {
                //Not into itself, nor where it is already.
                if (paths.Any(p => directory.StartsWith(p, StringComparison.OrdinalIgnoreCase) && (directory.Length == p.Length || directory[p.Length] == '\\')))
                {
                    return DragDropEffects.None;
                }
                bool copy = (e.KeyState & 8) != 0; //Ctrl.
                if (!copy && paths.All(p => string.Equals(RemotePath.GetParent(p), directory, StringComparison.OrdinalIgnoreCase)))
                {
                    return DragDropEffects.None;
                }
                return copy ? DragDropEffects.Copy : DragDropEffects.Move;
            }
            return DragDropEffects.None;
        }

        private async Task DropAsync(DragEventArgs e, string? directory)
        {
            var effect = DropEffect(e, directory);
            if (effect == DragDropEffects.None || directory == null)
            {
                return;
            }
            if (e.Data?.GetData(DataFormats.FileDrop) is string[] files)
            {
                await UploadAsync(files, directory);
            }
            else if (e.Data?.GetData(RemoteFormat) is string[] paths)
            {
                await MoveOrCopyAsync(paths, directory, effect == DragDropEffects.Move);
            }
        }

        // ------------------------------------------------------------------------------------------------------------

        /// <summary>Directories first, then by the column that was clicked.</summary>
        private sealed class EntrySorter(MainForm form) : System.Collections.IComparer
        {
            public int Compare(object? x, object? y)
            {
                if (x is not ListViewItem a || y is not ListViewItem b)
                {
                    return 0;
                }
                if (a.Tag is not RemoteEntry ea || b.Tag is not RemoteEntry eb)
                {
                    return string.Compare(a.Text, b.Text, StringComparison.OrdinalIgnoreCase);
                }
                if (ea.IsDirectory != eb.IsDirectory)
                {
                    return ea.IsDirectory ? -1 : 1;
                }
                int result = form._sortColumn switch
                {
                    1 => ea.Size.CompareTo(eb.Size),
                    2 => string.Compare(a.SubItems[2].Text, b.SubItems[2].Text, StringComparison.OrdinalIgnoreCase),
                    3 => Nullable.Compare(ea.Modified, eb.Modified),
                    4 => Nullable.Compare(ea.Created, eb.Created),
                    _ => 0,
                };
                if (result == 0)
                {
                    result = string.Compare(ea.Name, eb.Name, StringComparison.OrdinalIgnoreCase);
                }
                return form._sortDescending ? -result : result;
            }
        }
    }
}
