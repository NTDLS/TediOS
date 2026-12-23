namespace ImageBuilder
{
    /// <summary>
    /// Creates the bootable images of TediOS, for Images\Build.bat: a CD (see CdImage) or a USB stick (see UsbImage).
    /// Both start on PCs with a BIOS and with UEFI (see FatImage).
    /// The same files always give exactly the same image. Also creates empty disks for Bochs (see BochsDisk).
    /// </summary>
    internal static class Program
    {
        private const string HelpText = """
            ImageBuilder: creates the bootable images of TediOS, and disks for Bochs.

            Usage:
              ImageBuilder cd <image> <directory...>
              ImageBuilder usb <image> <size in MB> <directory...>
              ImageBuilder efi <file> <loader>
              ImageBuilder bochs <image> <cylinders> <heads> <sectors>

            For cd and usb, the contents of the directories are combined into the root of the image. They must have:
              kernel.bin           The kernel, which the boot loader starts.
              apps\shell.bxe       The shell, which the boot loader puts on disk X:.
              system\libraries\tedios.bxl   The library that the shell uses, also for disk X:.
              boot\cdboot.bin      For a CD: its boot loader, CDBoot.asm.
              boot\bootx64.efi     For a CD: its boot loader for UEFI, EfiLoader.cpp.
              boot\diskboot.bin    For a USB stick: its boot loader, DiskBoot.asm.
              boot\efiboot.bin     For a USB stick: the partition for UEFI.

            On a USB stick that is larger than the image, TediOS only uses the size of the image.

            efi makes that partition from bootx64.efi. install also writes it to a disk.

            A disk for Bochs is empty and not formatted. It never replaces one that is there.

            Exit codes: 0 done, 1 failed.
            """;

        private static int Main(string[] args)
        {
            try
            {
                if (args.Length >= 3 && args[0] == "cd")
                {
                    CdImage.Create(args[1], args[2..]);
                    return 0;
                }
                if (args.Length >= 4 && args[0] == "usb" && int.TryParse(args[2], out int megabytes))
                {
                    UsbImage.Create(args[1], megabytes, args[3..]);
                    return 0;
                }
                if (args.Length == 3 && args[0] == "efi")
                {
                    File.WriteAllBytes(args[1], FatImage.CreateForDisk(File.ReadAllBytes(args[2])));
                    return 0;
                }
                if (args.Length == 5 && args[0] == "bochs" && int.TryParse(args[2], out int cylinders)
                    && int.TryParse(args[3], out int heads) && int.TryParse(args[4], out int sectors))
                {
                    BochsDisk.Create(args[1], cylinders, heads, sectors);
                    return 0;
                }
                Console.WriteLine(HelpText);
                return 1;
            }
            catch (Exception ex) when (ex is ImageException or IOException or UnauthorizedAccessException)
            {
                Console.Error.WriteLine($"Failed to create {args[1]}: {ex.Message}");
                return 1;
            }
        }
    }

    /// <summary>The image can not be made from these files. The message says why.</summary>
    internal sealed class ImageException : Exception
    {
        public ImageException(string message)
            : base(message)
        {
        }
    }
}
