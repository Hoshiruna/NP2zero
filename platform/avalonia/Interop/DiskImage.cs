namespace NP2.Desktop;

internal sealed record DiskFormat(string Name, string Extension, int MinimumMb = 0, int MaximumMb = 0)
{
    internal static readonly DiskFormat[] Floppies = { new("D88 disk image", "d88"), new("D98 disk image", "d98"),
                                                       new("88D disk image", "88d"), new("98D disk image", "98d"),
                                                       new("HDM (1.23 MB)", "hdm"),  new("HD4 (1.44 MB)", "hd4") };

    internal static readonly DiskFormat[] HardDisks = { new("NHD (T98-Next)", "nhd", 5, 8000),
                                                        new("HDI (Anex86)", "hdi", 5, 4095),
                                                        new("THD (T98)", "thd", 5, 256),
                                                        new("VHD (Virtual PC)", "vhd", 5, 8000),
                                                        new("HDD (Virtual98, SCSI)", "hdd", 2, 512),
                                                        new("HDN (RaSCSI)", "hdn", 2, 6399) };

    internal bool HasLabel => Extension is "d88" or "d98" or "88d" or "98d";
    internal bool CanOmitBootCode => Extension is "nhd" or "hdi" or "vhd";
}

internal sealed record DiskImage(DiskFormat Format, int SizeMb, int Density, string Label, bool Blank, bool Expanding)
{
    internal void Create(string path, IProgress<int> progress, CancellationToken token)
    {
        token.ThrowIfCancellationRequested();
        if (!Path.HasExtension(path))
            path = Path.ChangeExtension(path, Format.Extension);
        if (!Path.GetExtension(path).Equals("." + Format.Extension, StringComparison.OrdinalIgnoreCase))
            throw new IOException($"Choose a filename ending in .{Format.Extension}.");
        // The host stores mounted paths in a fixed-size UTF-8 buffer.
        int pathCapacity = OperatingSystem.IsWindows() ? 260 : 4096;
        if (System.Text.Encoding.UTF8.GetByteCount(path) >= pathCapacity)
            throw new IOException("The emulator cannot open a path this long. Choose a shorter path.");
        if (File.Exists(path) || Directory.Exists(path))
            throw new IOException("That name is already in use. Choose a new filename.");

        // The core can truncate its output. Only give it a private file on the same volume.
        string temp = Path.Combine(Path.GetDirectoryName(path)!, Path.GetRandomFileName());
        File.Open(temp, FileMode.CreateNew, FileAccess.Write, FileShare.None).Dispose();
        try
        {
            int last = -1;
            int OnProgress(int percent)
            {
                if (percent != last)
                {
                    last = percent;
                    progress.Report(percent);
                }
                return token.IsCancellationRequested ? 1 : 0;
            }

            string format = Format.HasLabel ? "d88" : Format.Extension;
            long expected = NativeHost.CreateDisk(temp, format, SizeMb, Density, Label, Blank ? 1 : 0,
                                                  Expanding ? 1 : 0, OnProgress);
            token.ThrowIfCancellationRequested();
            if (expected == -1)
                throw new IOException("The image folder path is too long. Choose a shorter path.");
            if (expected == -2)
                throw new IOException("Use a disk label that fits in 16 bytes and contains only Shift-JIS characters.");
            if (expected <= 0 || !File.Exists(temp) || new FileInfo(temp).Length != expected)
                throw new IOException("Could not write the complete disk image. Check free space and permissions.");
            File.Move(temp, path, overwrite: false);
        }
        catch
        {
            File.Delete(temp);
            throw;
        }
    }
}
