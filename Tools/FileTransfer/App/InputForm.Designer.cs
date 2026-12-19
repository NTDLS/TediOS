namespace FileTransfer
{
	partial class InputForm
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
			promptLabel = new Label();
			valueTextBox = new TextBox();
			okButton = new Button();
			cancelButton = new Button();
			SuspendLayout();
			//
			// promptLabel
			//
			promptLabel.AutoSize = true;
			promptLabel.Location = new Point(12, 12);
			promptLabel.Name = "promptLabel";
			promptLabel.Size = new Size(45, 15);
			promptLabel.TabIndex = 0;
			promptLabel.Text = "Prompt";
			//
			// valueTextBox
			//
			valueTextBox.Anchor = AnchorStyles.Top | AnchorStyles.Left | AnchorStyles.Right;
			valueTextBox.Location = new Point(12, 34);
			valueTextBox.Name = "valueTextBox";
			valueTextBox.Size = new Size(340, 23);
			valueTextBox.TabIndex = 1;
			//
			// okButton
			//
			okButton.Anchor = AnchorStyles.Bottom | AnchorStyles.Right;
			okButton.DialogResult = DialogResult.OK;
			okButton.Location = new Point(196, 70);
			okButton.Name = "okButton";
			okButton.Size = new Size(75, 25);
			okButton.TabIndex = 2;
			okButton.Text = "OK";
			okButton.UseVisualStyleBackColor = true;
			//
			// cancelButton
			//
			cancelButton.Anchor = AnchorStyles.Bottom | AnchorStyles.Right;
			cancelButton.DialogResult = DialogResult.Cancel;
			cancelButton.Location = new Point(277, 70);
			cancelButton.Name = "cancelButton";
			cancelButton.Size = new Size(75, 25);
			cancelButton.TabIndex = 3;
			cancelButton.Text = "Cancel";
			cancelButton.UseVisualStyleBackColor = true;
			//
			// InputForm
			//
			AcceptButton = okButton;
			AutoScaleDimensions = new SizeF(7F, 15F);
			AutoScaleMode = AutoScaleMode.Font;
			CancelButton = cancelButton;
			ClientSize = new Size(364, 107);
			Controls.Add(cancelButton);
			Controls.Add(okButton);
			Controls.Add(valueTextBox);
			Controls.Add(promptLabel);
			FormBorderStyle = FormBorderStyle.FixedDialog;
			MaximizeBox = false;
			MinimizeBox = false;
			Name = "InputForm";
			ShowInTaskbar = false;
			StartPosition = FormStartPosition.CenterParent;
			Text = "Input";
			ResumeLayout(false);
			PerformLayout();
		}

		#endregion

		private Label promptLabel;
		private TextBox valueTextBox;
		private Button okButton;
		private Button cancelButton;
	}
}
