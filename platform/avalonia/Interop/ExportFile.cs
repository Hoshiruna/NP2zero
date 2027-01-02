namespace NP2.Desktop;

internal sealed class ExportFile
{
    private readonly record struct FileStamp(long Length, DateTime LastWriteUtc);

    private readonly string _target;
    private readonly string _temp;
    private readonly FileStamp? _previous;
    internal ExportKind Kind { get; }
    internal bool IsRecording => Kind is ExportKind.S98 or ExportKind.Wav;

    internal ExportFile(ExportKind kind, string path)
    {
        string extension = "." + kind.ToString().ToLowerInvariant();
        if (!Path.HasExtension(path))
        {
            path = Path.ChangeExtension(path, extension);
            if (File.Exists(path))
                throw new IOException($"Select the existing {extension} file to confirm replacement.");
        }
        if (!Path.GetExtension(path).Equals(extension, StringComparison.OrdinalIgnoreCase))
            throw new IOException($"Choose a filename ending in {extension}.");

        Kind = kind;
        _target = Path.GetFullPath(path);
        _temp = Path.Combine(Path.GetDirectoryName(_target)!, Path.GetRandomFileName());
        _previous = DestinationInfo();
    }

    private FileStamp? DestinationInfo()
    {
        var info = new FileInfo(_target);
        return info.Exists ? new FileStamp(info.Length, info.LastWriteTimeUtc) : null;
    }

    internal string? Start()
    {
        File.Open(_temp, FileMode.CreateNew, FileAccess.Write, FileShare.None).Dispose();
        bool cleanup = true;
        try
        {
            if (NativeHost.Export(Kind, _temp) != HostResult.Ok)
                return NativeHost.CopyError();
            string? error = IsRecording ? null : Publish();
            cleanup = error != null;
            return error;
        }
        finally
        {
            if (cleanup)
                File.Delete(_temp);
        }
    }

    internal string? Stop()
    {
        if (NativeHost.StopRecording() != HostResult.Ok)
        {
            string error = NativeHost.CopyError();
            return File.Exists(_temp) ? $"{error}\n\nPartial file: {_temp}" : error;
        }
        return Publish();
    }

    private string? Publish()
    {
        try
        {
            // A recording can run long after the save dialog confirms replacement.
            if (DestinationInfo() != _previous)
                throw new IOException("The destination file changed while the export was in progress.");
            File.Move(_temp, _target, overwrite: _previous.HasValue);
            return null;
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
        {
            return IsRecording && File.Exists(_temp) ? $"{ex.Message}\n\nRecording saved at: {_temp}" : ex.Message;
        }
    }
}
