namespace FileTransfer
{
    /// <summary>Asks for one line of text. The controls are in InputForm.Designer.cs.</summary>
    public partial class InputForm : Form
    {
        public InputForm()
        {
            InitializeComponent();
        }

        /// <summary>The text, or null if it was cancelled or left empty.</summary>
        public static string? Ask(IWin32Window owner, string title, string prompt, string value = "")
        {
            using var form = new InputForm();
            form.Text = title;
            form.promptLabel.Text = prompt;
            form.valueTextBox.Text = value;
            form.valueTextBox.SelectAll();
            string text = form.ShowDialog(owner) == DialogResult.OK ? form.valueTextBox.Text.Trim() : "";
            return text.Length > 0 ? text : null;
        }
    }
}
