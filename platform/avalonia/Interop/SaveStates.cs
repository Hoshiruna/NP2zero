using System.Security.Cryptography;
using System.Text;

namespace NP2.Desktop;

internal static class SaveStates
{
    internal const int SlotCount = 10;

    // Keep native snapshots out of imported configuration folders and away from standalone SDL saves.
    internal static string PathFor(SettingsFile settings, int? slot = null)
    {
        if (slot is < 0 or >= SlotCount)
            throw new ArgumentOutOfRangeException(nameof(slot));
        string root = Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData,
                                                Environment.SpecialFolderOption.DoNotVerify);
        if (!Path.IsPathFullyQualified(root))
            throw new IOException("The local application data folder is unavailable.");
        string profile = settings.FilePath;
        if (OperatingSystem.IsWindows())
            profile = profile.ToUpperInvariant();
        string id = Convert.ToHexString(SHA256.HashData(Encoding.UTF8.GetBytes(profile)));
        string name = slot.HasValue ? $"np2.S{slot.Value:D2}" : "np2.sav";
        return Path.Combine(root, "NP2zero", "States", id, name);
    }

    internal static string? Write(string path, bool overwrite)
    {
        try
        {
            string directory = Path.GetDirectoryName(path)!;
            Directory.CreateDirectory(directory);
            string temp = Path.Combine(directory, Path.GetRandomFileName());
            File.Open(temp, FileMode.CreateNew, FileAccess.Write, FileShare.None).Dispose();
            try
            {
                if (NativeHost.SaveState(temp) != HostResult.Ok)
                    return NativeHost.CopyError();
                File.Move(temp, path, overwrite);
                return null;
            }
            finally
            {
                File.Delete(temp);
            }
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
        {
            return ex.Message;
        }
    }
}
