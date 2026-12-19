namespace FileTransfer
{
	partial class ConnectForm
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
				_attempt?.Dispose();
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
			hostLabel = new Label();
			hostComboBox = new ComboBox();
			passwordLabel = new Label();
			passwordTextBox = new TextBox();
			hintLabel = new Label();
			statusLabel = new Label();
			connectButton = new Button();
			cancelButton = new Button();
			SuspendLayout();
			//
			// hostLabel
			//
			hostLabel.AutoSize = true;
			hostLabel.Location = new Point(12, 15);
			hostLabel.Name = "hostLabel";
			hostLabel.Size = new Size(64, 15);
			hostLabel.TabIndex = 0;
			hostLabel.Text = "&Computer:";
			//
			// hostComboBox
			//
			hostComboBox.Anchor = AnchorStyles.Top | AnchorStyles.Left | AnchorStyles.Right;
			hostComboBox.FormattingEnabled = true;
			hostComboBox.Location = new Point(90, 12);
			hostComboBox.Name = "hostComboBox";
			hostComboBox.Size = new Size(262, 23);
			hostComboBox.TabIndex = 1;
			//
			// passwordLabel
			//
			passwordLabel.AutoSize = true;
			passwordLabel.Location = new Point(12, 44);
			passwordLabel.Name = "passwordLabel";
			passwordLabel.Size = new Size(60, 15);
			passwordLabel.TabIndex = 2;
			passwordLabel.Text = "&Password:";
			//
			// passwordTextBox
			//
			passwordTextBox.Anchor = AnchorStyles.Top | AnchorStyles.Left | AnchorStyles.Right;
			passwordTextBox.Location = new Point(90, 41);
			passwordTextBox.Name = "passwordTextBox";
			passwordTextBox.Size = new Size(262, 23);
			passwordTextBox.TabIndex = 3;
			passwordTextBox.UseSystemPasswordChar = true;
			//
			// hintLabel
			//
			hintLabel.ForeColor = SystemColors.GrayText;
			hintLabel.Location = new Point(12, 72);
			hintLabel.Name = "hintLabel";
			hintLabel.Size = new Size(340, 34);
			hintLabel.TabIndex = 4;
			hintLabel.Text = "An address, or address:port. Run FILESERV on TediOS first: port 2424, and a password only if it was given one.";
			//
			// statusLabel
			//
			statusLabel.ForeColor = Color.Firebrick;
			statusLabel.Location = new Point(12, 110);
			statusLabel.Name = "statusLabel";
			statusLabel.Size = new Size(340, 36);
			statusLabel.TabIndex = 5;
			//
			// connectButton
			//
			connectButton.Anchor = AnchorStyles.Bottom | AnchorStyles.Right;
			connectButton.Location = new Point(196, 152);
			connectButton.Name = "connectButton";
			connectButton.Size = new Size(75, 25);
			connectButton.TabIndex = 6;
			connectButton.Text = "Connect";
			connectButton.UseVisualStyleBackColor = true;
			connectButton.Click += ConnectButton_Click;
			//
			// cancelButton
			//
			cancelButton.Anchor = AnchorStyles.Bottom | AnchorStyles.Right;
			cancelButton.DialogResult = DialogResult.Cancel;
			cancelButton.Location = new Point(277, 152);
			cancelButton.Name = "cancelButton";
			cancelButton.Size = new Size(75, 25);
			cancelButton.TabIndex = 7;
			cancelButton.Text = "Cancel";
			cancelButton.UseVisualStyleBackColor = true;
			//
			// ConnectForm
			//
			AcceptButton = connectButton;
			AutoScaleDimensions = new SizeF(7F, 15F);
			AutoScaleMode = AutoScaleMode.Font;
			CancelButton = cancelButton;
			ClientSize = new Size(364, 189);
			Controls.Add(cancelButton);
			Controls.Add(connectButton);
			Controls.Add(statusLabel);
			Controls.Add(hintLabel);
			Controls.Add(passwordTextBox);
			Controls.Add(passwordLabel);
			Controls.Add(hostComboBox);
			Controls.Add(hostLabel);
			FormBorderStyle = FormBorderStyle.FixedDialog;
			MaximizeBox = false;
			MinimizeBox = false;
			Name = "ConnectForm";
			ShowInTaskbar = false;
			StartPosition = FormStartPosition.CenterParent;
			Text = "Connect to TediOS";
			FormClosing += ConnectForm_FormClosing;
			ResumeLayout(false);
			PerformLayout();
		}

		#endregion

		private Label hostLabel;
		private ComboBox hostComboBox;
		private Label passwordLabel;
		private TextBox passwordTextBox;
		private Label hintLabel;
		private Label statusLabel;
		private Button connectButton;
		private Button cancelButton;
	}
}
