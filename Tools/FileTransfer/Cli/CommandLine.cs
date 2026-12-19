using System.Text;

namespace FileTransfer.Cli
{
    /// <summary>
    /// The options and arguments of one command: from the command line of tft, or one line of a script. Options can be
    /// anywhere, short ones can be combined (-ry), and "--" makes everything after it an argument.
    /// </summary>
    internal sealed class CommandLine
    {
        public string? Server { get; private set; }
        public int? Port { get; private set; }
        public string? Password { get; private set; }
        public bool Recursive { get; private set; }
        public bool Replace { get; private set; }
        public bool SkipExisting { get; private set; }
        public bool Verify { get; private set; }
        public bool Force { get; private set; }
        public bool Quiet { get; private set; }
        public bool Help { get; private set; }

        /// <summary>The first argument, in lower case; null if there was none.</summary>
        public string? Command { get; private set; }

        /// <summary>The arguments after the command.</summary>
        public List<string> Arguments { get; } = new();

        /// <summary>True if the command line names the server or the password, which a script cannot.</summary>
        public bool HasConnectionOptions => Server != null || Port != null || Password != null;

        public static CommandLine Parse(IReadOnlyList<string> args)
        {
            var line = new CommandLine();
            bool onlyArguments = false;
            for (int i = 0; i < args.Count; i++)
            {
                string arg = args[i];
                if (onlyArguments || arg == "-" || !arg.StartsWith('-'))
                {
                    if (line.Command == null)
                    {
                        line.Command = arg.ToLowerInvariant();
                    }
                    else
                    {
                        line.Arguments.Add(arg);
                    }
                    continue;
                }
                if (arg == "--")
                {
                    onlyArguments = true;
                    continue;
                }

                string? value = null;
                int equals = arg.IndexOf('=');
                if (arg.StartsWith("--") && equals > 0)
                {
                    value = arg[(equals + 1)..];
                    arg = arg[..equals];
                }
                switch (arg)
                {
                    case "-s":
                    case "--server":
                        line.Server = value ?? NextValue(args, ref i, arg);
                        break;
                    case "--port":
                        line.Port = ParsePort(value ?? NextValue(args, ref i, arg));
                        break;
                    case "-p":
                    case "--password":
                        line.Password = value ?? NextValue(args, ref i, arg);
                        break;
                    case "--recursive":
                    case "--replace":
                    case "--skip-existing":
                    case "--verify":
                    case "--force":
                    case "--quiet":
                    case "--help":
                        line.SetFlag(arg);
                        break;
                    default:
                        if (arg.StartsWith("--") || arg.Length < 2)
                        {
                            throw new UsageException($"There is no option {arg}: tft help lists them.");
                        }
                        foreach (char flag in arg[1..])
                        {
                            line.SetFlag("-" + flag);
                        }
                        break;
                }
            }
            if (line.Replace && line.SkipExisting)
            {
                throw new UsageException("Give -y (replace) or -n (skip), not both.");
            }
            return line;
        }

        public static int ParsePort(string text)
        {
            if (!int.TryParse(text, out int port) || port < 1 || port > 65535)
            {
                throw new UsageException($"\"{text}\" is not a port.");
            }
            return port;
        }

        /// <summary>Splits a line of a script into arguments: at spaces, but not in "quotes". \ is just a character.</summary>
        public static List<string> Split(string text)
        {
            var parts = new List<string>();
            var current = new StringBuilder();
            bool quoted = false;
            bool any = false;
            foreach (char ch in text)
            {
                if (ch == '"')
                {
                    quoted = !quoted;
                    any = true;
                }
                else if (char.IsWhiteSpace(ch) && !quoted)
                {
                    if (any)
                    {
                        parts.Add(current.ToString());
                        current.Clear();
                        any = false;
                    }
                }
                else
                {
                    current.Append(ch);
                    any = true;
                }
            }
            if (quoted)
            {
                throw new UsageException("A quote is not closed.");
            }
            if (any)
            {
                parts.Add(current.ToString());
            }
            return parts;
        }

        private void SetFlag(string flag)
        {
            switch (flag)
            {
                case "-r":
                case "--recursive":
                    Recursive = true;
                    break;
                case "-y":
                case "--replace":
                    Replace = true;
                    break;
                case "-n":
                case "--skip-existing":
                    SkipExisting = true;
                    break;
                case "--verify":
                    Verify = true;
                    break;
                case "-f":
                case "--force":
                    Force = true;
                    break;
                case "-q":
                case "--quiet":
                    Quiet = true;
                    break;
                case "-h":
                case "-?":
                case "--help":
                    Help = true;
                    break;
                default:
                    throw new UsageException($"There is no option {flag}: tft help lists them.");
            }
        }

        private static string NextValue(IReadOnlyList<string> args, ref int i, string option)
        {
            if (i + 1 >= args.Count)
            {
                throw new UsageException($"{option} needs a value.");
            }
            return args[++i];
        }
    }
}
