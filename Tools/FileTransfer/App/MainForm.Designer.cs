namespace FileTransfer
{
	partial class MainForm
	{
		/// <summary>
		///  Required designer variable.
		/// </summary>
		private System.ComponentModel.IContainer components = null;

		/// <summary>
		///  Clean up any resources being used.
		/// </summary>
		/// <param name="disposing">true if managed resources should be disposed; otherwise, false.</param>
		protected override void Dispose(bool disposing)
		{
			if (disposing)
			{
				components?.Dispose();
				_icons.Dispose();
			}
			base.Dispose(disposing);
		}

		#region Windows Form Designer generated code

		/// <summary>
		///  Required method for Designer support - do not modify
		///  the contents of this method with the code editor.
		/// </summary>
		private void InitializeComponent()
		{
			components = new System.ComponentModel.Container();
			System.ComponentModel.ComponentResourceManager resources = new System.ComponentModel.ComponentResourceManager(typeof(MainForm));
			menuStrip = new MenuStrip();
			fileMenu = new ToolStripMenuItem();
			connectMenuItem = new ToolStripMenuItem();
			disconnectMenuItem = new ToolStripMenuItem();
			fileSeparator1 = new ToolStripSeparator();
			openMenuItem = new ToolStripMenuItem();
			downloadMenuItem = new ToolStripMenuItem();
			uploadFilesMenuItem = new ToolStripMenuItem();
			uploadDirectoryMenuItem = new ToolStripMenuItem();
			fileSeparator2 = new ToolStripSeparator();
			newDirectoryMenuItem = new ToolStripMenuItem();
			renameMenuItem = new ToolStripMenuItem();
			deleteMenuItem = new ToolStripMenuItem();
			fileSeparator3 = new ToolStripSeparator();
			exitMenuItem = new ToolStripMenuItem();
			editMenu = new ToolStripMenuItem();
			cutMenuItem = new ToolStripMenuItem();
			copyMenuItem = new ToolStripMenuItem();
			pasteMenuItem = new ToolStripMenuItem();
			editSeparator1 = new ToolStripSeparator();
			selectAllMenuItem = new ToolStripMenuItem();
			copyPathMenuItem = new ToolStripMenuItem();
			viewMenu = new ToolStripMenuItem();
			refreshMenuItem = new ToolStripMenuItem();
			upMenuItem = new ToolStripMenuItem();
			viewSeparator1 = new ToolStripSeparator();
			systemInfoMenuItem = new ToolStripMenuItem();
			transfersMenu = new ToolStripMenuItem();
			cancelSelectedMenuItem = new ToolStripMenuItem();
			cancelAllMenuItem = new ToolStripMenuItem();
			clearFinishedMenuItem = new ToolStripMenuItem();
			toolStrip = new ToolStrip();
			connectButton = new ToolStripButton();
			toolSeparator1 = new ToolStripSeparator();
			upButton = new ToolStripButton();
			refreshButton = new ToolStripButton();
			toolSeparator2 = new ToolStripSeparator();
			downloadButton = new ToolStripButton();
			uploadButton = new ToolStripButton();
			newDirectoryButton = new ToolStripButton();
			renameButton = new ToolStripButton();
			deleteButton = new ToolStripButton();
			toolSeparator3 = new ToolStripSeparator();
			pathLabel = new ToolStripLabel();
			pathTextBox = new ToolStripTextBox();
			statusStrip = new StatusStrip();
			connectionStatusLabel = new ToolStripStatusLabel();
			itemsStatusLabel = new ToolStripStatusLabel();
			freeStatusLabel = new ToolStripStatusLabel();
			mainSplit = new SplitContainer();
			browseSplit = new SplitContainer();
			directoryTree = new TreeView();
			treeContextMenu = new ContextMenuStrip(components);
			treeNewDirectoryMenuItem = new ToolStripMenuItem();
			treeDownloadMenuItem = new ToolStripMenuItem();
			treeRefreshMenuItem = new ToolStripMenuItem();
			fileList = new ListView();
			nameColumn = new ColumnHeader();
			sizeColumn = new ColumnHeader();
			typeColumn = new ColumnHeader();
			modifiedColumn = new ColumnHeader();
			createdColumn = new ColumnHeader();
			listContextMenu = new ContextMenuStrip(components);
			listOpenMenuItem = new ToolStripMenuItem();
			listDownloadMenuItem = new ToolStripMenuItem();
			listUploadMenuItem = new ToolStripMenuItem();
			listSeparator1 = new ToolStripSeparator();
			listCutMenuItem = new ToolStripMenuItem();
			listCopyMenuItem = new ToolStripMenuItem();
			listPasteMenuItem = new ToolStripMenuItem();
			listSeparator2 = new ToolStripSeparator();
			listNewDirectoryMenuItem = new ToolStripMenuItem();
			listRenameMenuItem = new ToolStripMenuItem();
			listDeleteMenuItem = new ToolStripMenuItem();
			listSeparator3 = new ToolStripSeparator();
			listCopyPathMenuItem = new ToolStripMenuItem();
			listRefreshMenuItem = new ToolStripMenuItem();
			transferList = new ListView();
			transferFileColumn = new ColumnHeader();
			transferDirectionColumn = new ColumnHeader();
			transferSizeColumn = new ColumnHeader();
			transferProgressColumn = new ColumnHeader();
			transferStateColumn = new ColumnHeader();
			transferTargetColumn = new ColumnHeader();
			transferContextMenu = new ContextMenuStrip(components);
			transferCancelMenuItem = new ToolStripMenuItem();
			transferCancelAllMenuItem = new ToolStripMenuItem();
			transferClearMenuItem = new ToolStripMenuItem();
			transferShowMenuItem = new ToolStripMenuItem();
			menuStrip.SuspendLayout();
			toolStrip.SuspendLayout();
			statusStrip.SuspendLayout();
			((System.ComponentModel.ISupportInitialize)mainSplit).BeginInit();
			mainSplit.Panel1.SuspendLayout();
			mainSplit.Panel2.SuspendLayout();
			mainSplit.SuspendLayout();
			((System.ComponentModel.ISupportInitialize)browseSplit).BeginInit();
			browseSplit.Panel1.SuspendLayout();
			browseSplit.Panel2.SuspendLayout();
			browseSplit.SuspendLayout();
			treeContextMenu.SuspendLayout();
			listContextMenu.SuspendLayout();
			transferContextMenu.SuspendLayout();
			SuspendLayout();
			//
			// menuStrip
			//
			menuStrip.Items.AddRange(new ToolStripItem[] { fileMenu, editMenu, viewMenu, transfersMenu });
			menuStrip.Location = new Point(0, 0);
			menuStrip.Name = "menuStrip";
			menuStrip.Size = new Size(1084, 24);
			menuStrip.TabIndex = 0;
			//
			// fileMenu
			//
			fileMenu.DropDownItems.AddRange(new ToolStripItem[] { connectMenuItem, disconnectMenuItem, fileSeparator1, openMenuItem, downloadMenuItem, uploadFilesMenuItem, uploadDirectoryMenuItem, fileSeparator2, newDirectoryMenuItem, renameMenuItem, deleteMenuItem, fileSeparator3, exitMenuItem });
			fileMenu.Name = "fileMenu";
			fileMenu.Size = new Size(37, 20);
			fileMenu.Text = "&File";
			//
			// connectMenuItem
			//
			connectMenuItem.Name = "connectMenuItem";
			connectMenuItem.ShortcutKeys = Keys.Control | Keys.N;
			connectMenuItem.Size = new Size(220, 22);
			connectMenuItem.Text = "&Connect...";
			connectMenuItem.Click += Connect_Click;
			//
			// disconnectMenuItem
			//
			disconnectMenuItem.Name = "disconnectMenuItem";
			disconnectMenuItem.Size = new Size(220, 22);
			disconnectMenuItem.Text = "&Disconnect";
			disconnectMenuItem.Click += Disconnect_Click;
			//
			// fileSeparator1
			//
			fileSeparator1.Name = "fileSeparator1";
			fileSeparator1.Size = new Size(217, 6);
			//
			// openMenuItem
			//
			openMenuItem.Name = "openMenuItem";
			openMenuItem.Size = new Size(220, 22);
			openMenuItem.Text = "&Open";
			openMenuItem.Click += Open_Click;
			//
			// downloadMenuItem
			//
			downloadMenuItem.Name = "downloadMenuItem";
			downloadMenuItem.ShortcutKeys = Keys.Control | Keys.D;
			downloadMenuItem.Size = new Size(220, 22);
			downloadMenuItem.Text = "Do&wnload...";
			downloadMenuItem.Click += Download_Click;
			//
			// uploadFilesMenuItem
			//
			uploadFilesMenuItem.Name = "uploadFilesMenuItem";
			uploadFilesMenuItem.ShortcutKeys = Keys.Control | Keys.U;
			uploadFilesMenuItem.Size = new Size(220, 22);
			uploadFilesMenuItem.Text = "&Upload files...";
			uploadFilesMenuItem.Click += UploadFiles_Click;
			//
			// uploadDirectoryMenuItem
			//
			uploadDirectoryMenuItem.Name = "uploadDirectoryMenuItem";
			uploadDirectoryMenuItem.Size = new Size(220, 22);
			uploadDirectoryMenuItem.Text = "Upload a f&older...";
			uploadDirectoryMenuItem.Click += UploadDirectory_Click;
			//
			// fileSeparator2
			//
			fileSeparator2.Name = "fileSeparator2";
			fileSeparator2.Size = new Size(217, 6);
			//
			// newDirectoryMenuItem
			//
			newDirectoryMenuItem.Name = "newDirectoryMenuItem";
			newDirectoryMenuItem.ShortcutKeys = Keys.Control | Keys.Shift | Keys.N;
			newDirectoryMenuItem.Size = new Size(220, 22);
			newDirectoryMenuItem.Text = "&New directory";
			newDirectoryMenuItem.Click += NewDirectory_Click;
			//
			// renameMenuItem
			//
			renameMenuItem.Name = "renameMenuItem";
			renameMenuItem.Size = new Size(220, 22);
			renameMenuItem.Text = "&Rename";
			renameMenuItem.Click += Rename_Click;
			//
			// deleteMenuItem
			//
			deleteMenuItem.Name = "deleteMenuItem";
			deleteMenuItem.Size = new Size(220, 22);
			deleteMenuItem.Text = "&Delete";
			deleteMenuItem.Click += Delete_Click;
			//
			// fileSeparator3
			//
			fileSeparator3.Name = "fileSeparator3";
			fileSeparator3.Size = new Size(217, 6);
			//
			// exitMenuItem
			//
			exitMenuItem.Name = "exitMenuItem";
			exitMenuItem.Size = new Size(220, 22);
			exitMenuItem.Text = "E&xit";
			exitMenuItem.Click += Exit_Click;
			//
			// editMenu
			//
			editMenu.DropDownItems.AddRange(new ToolStripItem[] { cutMenuItem, copyMenuItem, pasteMenuItem, editSeparator1, selectAllMenuItem, copyPathMenuItem });
			editMenu.Name = "editMenu";
			editMenu.Size = new Size(39, 20);
			editMenu.Text = "&Edit";
			//
			// cutMenuItem
			//
			cutMenuItem.Name = "cutMenuItem";
			cutMenuItem.Size = new Size(180, 22);
			cutMenuItem.Text = "Cu&t";
			cutMenuItem.Click += Cut_Click;
			//
			// copyMenuItem
			//
			copyMenuItem.Name = "copyMenuItem";
			copyMenuItem.Size = new Size(180, 22);
			copyMenuItem.Text = "&Copy";
			copyMenuItem.Click += Copy_Click;
			//
			// pasteMenuItem
			//
			pasteMenuItem.Name = "pasteMenuItem";
			pasteMenuItem.Size = new Size(180, 22);
			pasteMenuItem.Text = "&Paste";
			pasteMenuItem.Click += Paste_Click;
			//
			// editSeparator1
			//
			editSeparator1.Name = "editSeparator1";
			editSeparator1.Size = new Size(177, 6);
			//
			// selectAllMenuItem
			//
			selectAllMenuItem.Name = "selectAllMenuItem";
			selectAllMenuItem.Size = new Size(180, 22);
			selectAllMenuItem.Text = "Select &all";
			selectAllMenuItem.Click += SelectAll_Click;
			//
			// copyPathMenuItem
			//
			copyPathMenuItem.Name = "copyPathMenuItem";
			copyPathMenuItem.Size = new Size(180, 22);
			copyPathMenuItem.Text = "Copy the pat&h";
			copyPathMenuItem.Click += CopyPath_Click;
			//
			// viewMenu
			//
			viewMenu.DropDownItems.AddRange(new ToolStripItem[] { refreshMenuItem, upMenuItem, viewSeparator1, systemInfoMenuItem });
			viewMenu.Name = "viewMenu";
			viewMenu.Size = new Size(44, 20);
			viewMenu.Text = "&View";
			//
			// refreshMenuItem
			//
			refreshMenuItem.Name = "refreshMenuItem";
			refreshMenuItem.ShortcutKeys = Keys.F5;
			refreshMenuItem.Size = new Size(190, 22);
			refreshMenuItem.Text = "&Refresh";
			refreshMenuItem.Click += Refresh_Click;
			//
			// upMenuItem
			//
			upMenuItem.Name = "upMenuItem";
			upMenuItem.ShortcutKeys = Keys.Alt | Keys.Up;
			upMenuItem.Size = new Size(190, 22);
			upMenuItem.Text = "&Up";
			upMenuItem.Click += Up_Click;
			//
			// viewSeparator1
			//
			viewSeparator1.Name = "viewSeparator1";
			viewSeparator1.Size = new Size(187, 6);
			//
			// systemInfoMenuItem
			//
			systemInfoMenuItem.Name = "systemInfoMenuItem";
			systemInfoMenuItem.Size = new Size(190, 22);
			systemInfoMenuItem.Text = "&System information";
			systemInfoMenuItem.Click += SystemInfo_Click;
			//
			// transfersMenu
			//
			transfersMenu.DropDownItems.AddRange(new ToolStripItem[] { cancelSelectedMenuItem, cancelAllMenuItem, clearFinishedMenuItem });
			transfersMenu.Name = "transfersMenu";
			transfersMenu.Size = new Size(68, 20);
			transfersMenu.Text = "&Transfers";
			//
			// cancelSelectedMenuItem
			//
			cancelSelectedMenuItem.Name = "cancelSelectedMenuItem";
			cancelSelectedMenuItem.Size = new Size(180, 22);
			cancelSelectedMenuItem.Text = "&Cancel the selected";
			cancelSelectedMenuItem.Click += CancelSelected_Click;
			//
			// cancelAllMenuItem
			//
			cancelAllMenuItem.Name = "cancelAllMenuItem";
			cancelAllMenuItem.Size = new Size(180, 22);
			cancelAllMenuItem.Text = "Cancel &all";
			cancelAllMenuItem.Click += CancelAll_Click;
			//
			// clearFinishedMenuItem
			//
			clearFinishedMenuItem.Name = "clearFinishedMenuItem";
			clearFinishedMenuItem.Size = new Size(180, 22);
			clearFinishedMenuItem.Text = "C&lear the finished";
			clearFinishedMenuItem.Click += ClearFinished_Click;
			//
			// toolStrip
			//
			toolStrip.GripStyle = ToolStripGripStyle.Hidden;
			toolStrip.Items.AddRange(new ToolStripItem[] { connectButton, toolSeparator1, upButton, refreshButton, toolSeparator2, downloadButton, uploadButton, newDirectoryButton, renameButton, deleteButton, toolSeparator3, pathLabel, pathTextBox });
			toolStrip.Location = new Point(0, 24);
			toolStrip.Name = "toolStrip";
			toolStrip.Size = new Size(1084, 25);
			toolStrip.TabIndex = 1;
			//
			// connectButton
			//
			connectButton.Image = (Image)resources.GetObject("connectButton.Image");
			connectButton.ImageTransparentColor = Color.Magenta;
			connectButton.Name = "connectButton";
			connectButton.Size = new Size(56, 22);
			connectButton.Text = "Connect";
			connectButton.ToolTipText = "Connect to a TediOS system (Ctrl+N)";
			connectButton.Click += Connect_Click;
			//
			// toolSeparator1
			//
			toolSeparator1.Name = "toolSeparator1";
			toolSeparator1.Size = new Size(6, 25);
			//
			// upButton
			//
			upButton.DisplayStyle = ToolStripItemDisplayStyle.Text;
			upButton.Name = "upButton";
			upButton.Size = new Size(26, 22);
			upButton.Text = "Up";
			upButton.ToolTipText = "The directory above (Backspace)";
			upButton.Click += Up_Click;
			//
			// refreshButton
			//
			refreshButton.DisplayStyle = ToolStripItemDisplayStyle.Text;
			refreshButton.Name = "refreshButton";
			refreshButton.Size = new Size(50, 22);
			refreshButton.Text = "Refresh";
			refreshButton.ToolTipText = "Read the directory again (F5)";
			refreshButton.Click += Refresh_Click;
			//
			// toolSeparator2
			//
			toolSeparator2.Name = "toolSeparator2";
			toolSeparator2.Size = new Size(6, 25);
			//
			// downloadButton
			//
			downloadButton.Image = (Image)resources.GetObject("downloadButton.Image");
			downloadButton.ImageTransparentColor = Color.Magenta;
			downloadButton.Name = "downloadButton";
			downloadButton.Size = new Size(65, 22);
			downloadButton.Text = "Download";
			downloadButton.ToolTipText = "Copy what is selected to this PC (Ctrl+D)";
			downloadButton.Click += Download_Click;
			//
			// uploadButton
			//
			uploadButton.Image = (Image)resources.GetObject("uploadButton.Image");
			uploadButton.ImageTransparentColor = Color.Magenta;
			uploadButton.Name = "uploadButton";
			uploadButton.Size = new Size(49, 22);
			uploadButton.Text = "Upload";
			uploadButton.ToolTipText = "Copy files from this PC into this directory (Ctrl+U), or drag them here";
			uploadButton.Click += UploadFiles_Click;
			//
			// newDirectoryButton
			//
			newDirectoryButton.Image = (Image)resources.GetObject("newDirectoryButton.Image");
			newDirectoryButton.ImageTransparentColor = Color.Magenta;
			newDirectoryButton.Name = "newDirectoryButton";
			newDirectoryButton.Size = new Size(70, 22);
			newDirectoryButton.Text = "New directory";
			newDirectoryButton.ToolTipText = "Make a directory here (Ctrl+Shift+N)";
			newDirectoryButton.Click += NewDirectory_Click;
			//
			// renameButton
			//
			renameButton.DisplayStyle = ToolStripItemDisplayStyle.Text;
			renameButton.Name = "renameButton";
			renameButton.Size = new Size(54, 22);
			renameButton.Text = "Rename";
			renameButton.ToolTipText = "Rename what is selected (F2)";
			renameButton.Click += Rename_Click;
			//
			// deleteButton
			//
			deleteButton.Image = (Image)resources.GetObject("deleteButton.Image");
			deleteButton.ImageTransparentColor = Color.Magenta;
			deleteButton.Name = "deleteButton";
			deleteButton.Size = new Size(44, 22);
			deleteButton.Text = "Delete";
			deleteButton.ToolTipText = "Delete what is selected, directories with everything in them (Del)";
			deleteButton.Click += Delete_Click;
			//
			// toolSeparator3
			//
			toolSeparator3.Name = "toolSeparator3";
			toolSeparator3.Size = new Size(6, 25);
			//
			// pathLabel
			//
			pathLabel.Name = "pathLabel";
			pathLabel.Size = new Size(34, 22);
			pathLabel.Text = "Path:";
			//
			// pathTextBox
			//
			pathTextBox.AutoSize = false;
			pathTextBox.Name = "pathTextBox";
			pathTextBox.Size = new Size(400, 25);
			pathTextBox.KeyDown += PathTextBox_KeyDown;
			//
			// statusStrip
			//
			statusStrip.Items.AddRange(new ToolStripItem[] { connectionStatusLabel, itemsStatusLabel, freeStatusLabel });
			statusStrip.Location = new Point(0, 659);
			statusStrip.Name = "statusStrip";
			statusStrip.Size = new Size(1084, 22);
			statusStrip.TabIndex = 3;
			//
			// connectionStatusLabel
			//
			connectionStatusLabel.Name = "connectionStatusLabel";
			connectionStatusLabel.Size = new Size(1069, 17);
			connectionStatusLabel.Spring = true;
			connectionStatusLabel.Text = "Not connected";
			connectionStatusLabel.TextAlign = ContentAlignment.MiddleLeft;
			//
			// itemsStatusLabel
			//
			itemsStatusLabel.Name = "itemsStatusLabel";
			itemsStatusLabel.Size = new Size(0, 17);
			//
			// freeStatusLabel
			//
			freeStatusLabel.Name = "freeStatusLabel";
			freeStatusLabel.Size = new Size(0, 17);
			//
			// mainSplit
			//
			mainSplit.Dock = DockStyle.Fill;
			mainSplit.Location = new Point(0, 49);
			mainSplit.Name = "mainSplit";
			mainSplit.Orientation = Orientation.Horizontal;
			//
			// mainSplit.Panel1
			//
			mainSplit.Panel1.Controls.Add(browseSplit);
			//
			// mainSplit.Panel2
			//
			mainSplit.Panel2.Controls.Add(transferList);
			mainSplit.Size = new Size(1084, 610);
			mainSplit.SplitterDistance = 440;
			mainSplit.TabIndex = 2;
			//
			// browseSplit
			//
			browseSplit.Dock = DockStyle.Fill;
			browseSplit.Location = new Point(0, 0);
			browseSplit.Name = "browseSplit";
			//
			// browseSplit.Panel1
			//
			browseSplit.Panel1.Controls.Add(directoryTree);
			//
			// browseSplit.Panel2
			//
			browseSplit.Panel2.Controls.Add(fileList);
			browseSplit.Size = new Size(1084, 440);
			browseSplit.SplitterDistance = 260;
			browseSplit.TabIndex = 0;
			//
			// directoryTree
			//
			directoryTree.AllowDrop = true;
			directoryTree.ContextMenuStrip = treeContextMenu;
			directoryTree.Dock = DockStyle.Fill;
			directoryTree.HideSelection = false;
			directoryTree.Location = new Point(0, 0);
			directoryTree.Name = "directoryTree";
			directoryTree.Size = new Size(260, 440);
			directoryTree.TabIndex = 0;
			directoryTree.BeforeExpand += DirectoryTree_BeforeExpand;
			directoryTree.ItemDrag += DirectoryTree_ItemDrag;
			directoryTree.AfterSelect += DirectoryTree_AfterSelect;
			directoryTree.NodeMouseClick += DirectoryTree_NodeMouseClick;
			directoryTree.DragDrop += DirectoryTree_DragDrop;
			directoryTree.DragOver += DirectoryTree_DragOver;
			//
			// treeContextMenu
			//
			treeContextMenu.Items.AddRange(new ToolStripItem[] { treeNewDirectoryMenuItem, treeDownloadMenuItem, treeRefreshMenuItem });
			treeContextMenu.Name = "treeContextMenu";
			treeContextMenu.Size = new Size(140, 70);
			//
			// treeNewDirectoryMenuItem
			//
			treeNewDirectoryMenuItem.Name = "treeNewDirectoryMenuItem";
			treeNewDirectoryMenuItem.Size = new Size(139, 22);
			treeNewDirectoryMenuItem.Text = "New directory";
			treeNewDirectoryMenuItem.Click += NewDirectory_Click;
			//
			// treeDownloadMenuItem
			//
			treeDownloadMenuItem.Name = "treeDownloadMenuItem";
			treeDownloadMenuItem.Size = new Size(139, 22);
			treeDownloadMenuItem.Text = "Download...";
			treeDownloadMenuItem.Click += TreeDownload_Click;
			//
			// treeRefreshMenuItem
			//
			treeRefreshMenuItem.Name = "treeRefreshMenuItem";
			treeRefreshMenuItem.Size = new Size(139, 22);
			treeRefreshMenuItem.Text = "Refresh";
			treeRefreshMenuItem.Click += Refresh_Click;
			//
			// fileList
			//
			fileList.AllowDrop = true;
			fileList.Columns.AddRange(new ColumnHeader[] { nameColumn, sizeColumn, typeColumn, modifiedColumn, createdColumn });
			fileList.ContextMenuStrip = listContextMenu;
			fileList.Dock = DockStyle.Fill;
			fileList.FullRowSelect = true;
			fileList.HideSelection = false;
			fileList.LabelEdit = true;
			fileList.Location = new Point(0, 0);
			fileList.Name = "fileList";
			fileList.Size = new Size(820, 440);
			fileList.TabIndex = 0;
			fileList.UseCompatibleStateImageBehavior = false;
			fileList.View = View.Details;
			fileList.AfterLabelEdit += FileList_AfterLabelEdit;
			fileList.BeforeLabelEdit += FileList_BeforeLabelEdit;
			fileList.ColumnClick += FileList_ColumnClick;
			fileList.ItemActivate += FileList_ItemActivate;
			fileList.ItemDrag += FileList_ItemDrag;
			fileList.SelectedIndexChanged += FileList_SelectedIndexChanged;
			fileList.DragDrop += FileList_DragDrop;
			fileList.DragOver += FileList_DragOver;
			fileList.KeyDown += FileList_KeyDown;
			//
			// nameColumn
			//
			nameColumn.Text = "Name";
			nameColumn.Width = 280;
			//
			// sizeColumn
			//
			sizeColumn.Text = "Size";
			sizeColumn.TextAlign = HorizontalAlignment.Right;
			sizeColumn.Width = 100;
			//
			// typeColumn
			//
			typeColumn.Text = "Type";
			typeColumn.Width = 160;
			//
			// modifiedColumn
			//
			modifiedColumn.Text = "Modified";
			modifiedColumn.Width = 150;
			//
			// createdColumn
			//
			createdColumn.Text = "Created";
			createdColumn.Width = 150;
			//
			// listContextMenu
			//
			listContextMenu.Items.AddRange(new ToolStripItem[] { listOpenMenuItem, listDownloadMenuItem, listUploadMenuItem, listSeparator1, listCutMenuItem, listCopyMenuItem, listPasteMenuItem, listSeparator2, listNewDirectoryMenuItem, listRenameMenuItem, listDeleteMenuItem, listSeparator3, listCopyPathMenuItem, listRefreshMenuItem });
			listContextMenu.Name = "listContextMenu";
			listContextMenu.Size = new Size(190, 264);
			//
			// listOpenMenuItem
			//
			listOpenMenuItem.Name = "listOpenMenuItem";
			listOpenMenuItem.Size = new Size(189, 22);
			listOpenMenuItem.Text = "Open";
			listOpenMenuItem.Click += Open_Click;
			//
			// listDownloadMenuItem
			//
			listDownloadMenuItem.Name = "listDownloadMenuItem";
			listDownloadMenuItem.Size = new Size(189, 22);
			listDownloadMenuItem.Text = "Download...";
			listDownloadMenuItem.Click += Download_Click;
			//
			// listUploadMenuItem
			//
			listUploadMenuItem.Name = "listUploadMenuItem";
			listUploadMenuItem.Size = new Size(189, 22);
			listUploadMenuItem.Text = "Upload files here...";
			listUploadMenuItem.Click += UploadFiles_Click;
			//
			// listSeparator1
			//
			listSeparator1.Name = "listSeparator1";
			listSeparator1.Size = new Size(186, 6);
			//
			// listCutMenuItem
			//
			listCutMenuItem.Name = "listCutMenuItem";
			listCutMenuItem.Size = new Size(189, 22);
			listCutMenuItem.Text = "Cut";
			listCutMenuItem.Click += Cut_Click;
			//
			// listCopyMenuItem
			//
			listCopyMenuItem.Name = "listCopyMenuItem";
			listCopyMenuItem.Size = new Size(189, 22);
			listCopyMenuItem.Text = "Copy";
			listCopyMenuItem.Click += Copy_Click;
			//
			// listPasteMenuItem
			//
			listPasteMenuItem.Name = "listPasteMenuItem";
			listPasteMenuItem.Size = new Size(189, 22);
			listPasteMenuItem.Text = "Paste";
			listPasteMenuItem.Click += Paste_Click;
			//
			// listSeparator2
			//
			listSeparator2.Name = "listSeparator2";
			listSeparator2.Size = new Size(186, 6);
			//
			// listNewDirectoryMenuItem
			//
			listNewDirectoryMenuItem.Name = "listNewDirectoryMenuItem";
			listNewDirectoryMenuItem.Size = new Size(189, 22);
			listNewDirectoryMenuItem.Text = "New directory";
			listNewDirectoryMenuItem.Click += NewDirectory_Click;
			//
			// listRenameMenuItem
			//
			listRenameMenuItem.Name = "listRenameMenuItem";
			listRenameMenuItem.Size = new Size(189, 22);
			listRenameMenuItem.Text = "Rename";
			listRenameMenuItem.Click += Rename_Click;
			//
			// listDeleteMenuItem
			//
			listDeleteMenuItem.Name = "listDeleteMenuItem";
			listDeleteMenuItem.Size = new Size(189, 22);
			listDeleteMenuItem.Text = "Delete";
			listDeleteMenuItem.Click += Delete_Click;
			//
			// listSeparator3
			//
			listSeparator3.Name = "listSeparator3";
			listSeparator3.Size = new Size(186, 6);
			//
			// listCopyPathMenuItem
			//
			listCopyPathMenuItem.Name = "listCopyPathMenuItem";
			listCopyPathMenuItem.Size = new Size(189, 22);
			listCopyPathMenuItem.Text = "Copy the path";
			listCopyPathMenuItem.Click += CopyPath_Click;
			//
			// listRefreshMenuItem
			//
			listRefreshMenuItem.Name = "listRefreshMenuItem";
			listRefreshMenuItem.Size = new Size(189, 22);
			listRefreshMenuItem.Text = "Refresh";
			listRefreshMenuItem.Click += Refresh_Click;
			//
			// transferList
			//
			transferList.Columns.AddRange(new ColumnHeader[] { transferFileColumn, transferDirectionColumn, transferSizeColumn, transferProgressColumn, transferStateColumn, transferTargetColumn });
			transferList.ContextMenuStrip = transferContextMenu;
			transferList.Dock = DockStyle.Fill;
			transferList.FullRowSelect = true;
			transferList.HideSelection = false;
			transferList.Location = new Point(0, 0);
			transferList.Name = "transferList";
			transferList.Size = new Size(1084, 166);
			transferList.TabIndex = 0;
			transferList.UseCompatibleStateImageBehavior = false;
			transferList.View = View.Details;
			//
			// transferFileColumn
			//
			transferFileColumn.Text = "File";
			transferFileColumn.Width = 240;
			//
			// transferDirectionColumn
			//
			transferDirectionColumn.Text = "";
			transferDirectionColumn.Width = 80;
			//
			// transferSizeColumn
			//
			transferSizeColumn.Text = "Size";
			transferSizeColumn.TextAlign = HorizontalAlignment.Right;
			transferSizeColumn.Width = 90;
			//
			// transferProgressColumn
			//
			transferProgressColumn.Text = "Progress";
			transferProgressColumn.TextAlign = HorizontalAlignment.Right;
			transferProgressColumn.Width = 70;
			//
			// transferStateColumn
			//
			transferStateColumn.Text = "State";
			transferStateColumn.Width = 260;
			//
			// transferTargetColumn
			//
			transferTargetColumn.Text = "To";
			transferTargetColumn.Width = 320;
			//
			// transferContextMenu
			//
			transferContextMenu.Items.AddRange(new ToolStripItem[] { transferCancelMenuItem, transferCancelAllMenuItem, transferClearMenuItem, transferShowMenuItem });
			transferContextMenu.Name = "transferContextMenu";
			transferContextMenu.Size = new Size(176, 92);
			//
			// transferCancelMenuItem
			//
			transferCancelMenuItem.Name = "transferCancelMenuItem";
			transferCancelMenuItem.Size = new Size(175, 22);
			transferCancelMenuItem.Text = "Cancel";
			transferCancelMenuItem.Click += CancelSelected_Click;
			//
			// transferCancelAllMenuItem
			//
			transferCancelAllMenuItem.Name = "transferCancelAllMenuItem";
			transferCancelAllMenuItem.Size = new Size(175, 22);
			transferCancelAllMenuItem.Text = "Cancel all";
			transferCancelAllMenuItem.Click += CancelAll_Click;
			//
			// transferClearMenuItem
			//
			transferClearMenuItem.Name = "transferClearMenuItem";
			transferClearMenuItem.Size = new Size(175, 22);
			transferClearMenuItem.Text = "Clear the finished";
			transferClearMenuItem.Click += ClearFinished_Click;
			//
			// transferShowMenuItem
			//
			transferShowMenuItem.Name = "transferShowMenuItem";
			transferShowMenuItem.Size = new Size(175, 22);
			transferShowMenuItem.Text = "Show in Explorer";
			transferShowMenuItem.Click += ShowInExplorer_Click;
			//
			// MainForm
			//
			AutoScaleDimensions = new SizeF(7F, 15F);
			AutoScaleMode = AutoScaleMode.Font;
			ClientSize = new Size(1084, 681);
			Controls.Add(mainSplit);
			Controls.Add(toolStrip);
			Controls.Add(menuStrip);
			Controls.Add(statusStrip);
			Icon = (Icon)resources.GetObject("$this.Icon");
			MainMenuStrip = menuStrip;
			Name = "MainForm";
			StartPosition = FormStartPosition.CenterScreen;
			Text = "FileTransfer";
			FormClosing += MainForm_FormClosing;
			Shown += MainForm_Shown;
			menuStrip.ResumeLayout(false);
			menuStrip.PerformLayout();
			toolStrip.ResumeLayout(false);
			toolStrip.PerformLayout();
			statusStrip.ResumeLayout(false);
			statusStrip.PerformLayout();
			mainSplit.Panel1.ResumeLayout(false);
			mainSplit.Panel2.ResumeLayout(false);
			((System.ComponentModel.ISupportInitialize)mainSplit).EndInit();
			mainSplit.ResumeLayout(false);
			browseSplit.Panel1.ResumeLayout(false);
			browseSplit.Panel2.ResumeLayout(false);
			((System.ComponentModel.ISupportInitialize)browseSplit).EndInit();
			browseSplit.ResumeLayout(false);
			treeContextMenu.ResumeLayout(false);
			listContextMenu.ResumeLayout(false);
			transferContextMenu.ResumeLayout(false);
			ResumeLayout(false);
			PerformLayout();
		}

		#endregion

		private MenuStrip menuStrip;
		private ToolStripMenuItem fileMenu;
		private ToolStripMenuItem connectMenuItem;
		private ToolStripMenuItem disconnectMenuItem;
		private ToolStripSeparator fileSeparator1;
		private ToolStripMenuItem openMenuItem;
		private ToolStripMenuItem downloadMenuItem;
		private ToolStripMenuItem uploadFilesMenuItem;
		private ToolStripMenuItem uploadDirectoryMenuItem;
		private ToolStripSeparator fileSeparator2;
		private ToolStripMenuItem newDirectoryMenuItem;
		private ToolStripMenuItem renameMenuItem;
		private ToolStripMenuItem deleteMenuItem;
		private ToolStripSeparator fileSeparator3;
		private ToolStripMenuItem exitMenuItem;
		private ToolStripMenuItem editMenu;
		private ToolStripMenuItem cutMenuItem;
		private ToolStripMenuItem copyMenuItem;
		private ToolStripMenuItem pasteMenuItem;
		private ToolStripSeparator editSeparator1;
		private ToolStripMenuItem selectAllMenuItem;
		private ToolStripMenuItem copyPathMenuItem;
		private ToolStripMenuItem viewMenu;
		private ToolStripMenuItem refreshMenuItem;
		private ToolStripMenuItem upMenuItem;
		private ToolStripSeparator viewSeparator1;
		private ToolStripMenuItem systemInfoMenuItem;
		private ToolStripMenuItem transfersMenu;
		private ToolStripMenuItem cancelSelectedMenuItem;
		private ToolStripMenuItem cancelAllMenuItem;
		private ToolStripMenuItem clearFinishedMenuItem;
		private ToolStrip toolStrip;
		private ToolStripButton connectButton;
		private ToolStripSeparator toolSeparator1;
		private ToolStripButton upButton;
		private ToolStripButton refreshButton;
		private ToolStripSeparator toolSeparator2;
		private ToolStripButton downloadButton;
		private ToolStripButton uploadButton;
		private ToolStripButton newDirectoryButton;
		private ToolStripButton renameButton;
		private ToolStripButton deleteButton;
		private ToolStripSeparator toolSeparator3;
		private ToolStripLabel pathLabel;
		private ToolStripTextBox pathTextBox;
		private StatusStrip statusStrip;
		private ToolStripStatusLabel connectionStatusLabel;
		private ToolStripStatusLabel itemsStatusLabel;
		private ToolStripStatusLabel freeStatusLabel;
		private SplitContainer mainSplit;
		private SplitContainer browseSplit;
		private TreeView directoryTree;
		private ContextMenuStrip treeContextMenu;
		private ToolStripMenuItem treeNewDirectoryMenuItem;
		private ToolStripMenuItem treeDownloadMenuItem;
		private ToolStripMenuItem treeRefreshMenuItem;
		private ListView fileList;
		private ColumnHeader nameColumn;
		private ColumnHeader sizeColumn;
		private ColumnHeader typeColumn;
		private ColumnHeader modifiedColumn;
		private ColumnHeader createdColumn;
		private ContextMenuStrip listContextMenu;
		private ToolStripMenuItem listOpenMenuItem;
		private ToolStripMenuItem listDownloadMenuItem;
		private ToolStripMenuItem listUploadMenuItem;
		private ToolStripSeparator listSeparator1;
		private ToolStripMenuItem listCutMenuItem;
		private ToolStripMenuItem listCopyMenuItem;
		private ToolStripMenuItem listPasteMenuItem;
		private ToolStripSeparator listSeparator2;
		private ToolStripMenuItem listNewDirectoryMenuItem;
		private ToolStripMenuItem listRenameMenuItem;
		private ToolStripMenuItem listDeleteMenuItem;
		private ToolStripSeparator listSeparator3;
		private ToolStripMenuItem listCopyPathMenuItem;
		private ToolStripMenuItem listRefreshMenuItem;
		private ListView transferList;
		private ColumnHeader transferFileColumn;
		private ColumnHeader transferDirectionColumn;
		private ColumnHeader transferSizeColumn;
		private ColumnHeader transferProgressColumn;
		private ColumnHeader transferStateColumn;
		private ColumnHeader transferTargetColumn;
		private ContextMenuStrip transferContextMenu;
		private ToolStripMenuItem transferCancelMenuItem;
		private ToolStripMenuItem transferCancelAllMenuItem;
		private ToolStripMenuItem transferClearMenuItem;
		private ToolStripMenuItem transferShowMenuItem;
	}
}
