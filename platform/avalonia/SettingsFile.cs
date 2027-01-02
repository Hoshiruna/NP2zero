using System.Globalization;
using System.Text;
using System.Text.RegularExpressions;

namespace NP2.Desktop;

internal sealed partial class SettingsFile
{
    private static readonly UTF8Encoding Utf8 = new(false, true);
    private readonly Dictionary<string, string> _values = new(StringComparer.OrdinalIgnoreCase);
    private readonly int _deviceCapacity;
    private byte[]? _original;
    private string _text;
    private readonly bool _hasBom;

    internal string FilePath { get; private set; }
    internal string Section { get; }
    internal int PathCapacity { get; }
    internal string this[string key] => _values[key];
    internal bool Flag(string key) => _values[key] == "true";
    internal int Number(string key) => int.Parse(_values[key], CultureInfo.InvariantCulture);
    internal bool SupportsPci => _values.ContainsKey("USE98PCI");
    internal bool SupportsDynamicCpu => _values.ContainsKey("ASYNCCPU");
    internal bool SupportsFastMemoryCheck => _values.ContainsKey("memckspd");
    internal bool FastMemoryCheck => SupportsFastMemoryCheck && Number("memckspd") > 1;
    internal bool SupportsSaveStates => _values.ContainsKey("STATSAVE");
    internal bool SupportsResume => _values.ContainsKey("e_resume");
    internal bool ShowStateMenu => SupportsSaveStates && Flag("STATSAVE");
    internal bool AutoResume => SupportsResume && Flag("e_resume");
    internal bool SupportsGamePort => _values.ContainsKey("GAMEPORT");
    internal bool SupportsSmpu => _values.ContainsKey("USE_SMPU");
    internal bool SupportsPc9861 => _values.ContainsKey("pc9861_e");
    internal bool SupportsLgy98 => _values.ContainsKey("USELGY98");
    internal bool SupportsTapSelection => _values.ContainsKey("NP2NETTAP");
    internal bool SupportsHostDrive => _values.ContainsKey("use_hdrv");
    internal bool SupportsCirrus => _values.ContainsKey("USE_CLGD");
    internal bool SupportsWab => _values.ContainsKey("WAB_ANSW");

    internal SettingsFile(string? configuration)
    {
        if (NativeHost.ReadSettings(configuration, (key, value) => _values[key] = value) != HostResult.Ok)
            throw new InvalidOperationException(NativeHost.CopyError());

        FilePath = Path.GetFullPath(this["path"]);
        Section = this["section"];
        _deviceCapacity = Number("device_capacity");
        PathCapacity = Number("path_capacity");
        _values.Remove("path");
        _values.Remove("section");
        _values.Remove("device_capacity");
        _values.Remove("path_capacity");

        _original = ReadCurrent();
        if (configuration != null && _original == null)
            throw new FileNotFoundException("The selected configuration file was moved.", FilePath);
        _hasBom = _original.AsSpan().StartsWith(Encoding.UTF8.Preamble);
        _text = _original == null ? "" : DecodeConfiguration(_original);
        var main = ReadSection(_text, Section);
        LoadDesktopSettings(main);
        LoadToolSettings(main);
    }

    internal async Task ValidateConfigurationAsync(string path)
    {
        ValidateConfigurationPath(path);
        DecodeConfiguration(await File.ReadAllBytesAsync(path));
    }

    private string DecodeConfiguration(byte[] bytes)
    {
        string text;
        try
        {
            int offset = bytes.AsSpan().StartsWith(Encoding.UTF8.Preamble) ? Encoding.UTF8.Preamble.Length : 0;
            text = Utf8.GetString(bytes, offset, bytes.Length - offset);
        }
        catch (DecoderFallbackException)
        {
            throw new InvalidDataException("VM configurations must use UTF-8.");
        }
        if (text.Contains('\0'))
            throw new InvalidDataException("The configuration contains null characters. Check the file encoding.");

        // Match the native INI reader so an unrelated file cannot silently load the defaults.
        using var reader = new StringReader(text);
        while (reader.ReadLine() is string line)
        {
            line = line.Trim(' ');
            if (line.StartsWith('[') && line.EndsWith(']') &&
                line[1.. ^ 1].Trim(' ').Equals(Section, StringComparison.OrdinalIgnoreCase))
                return text;
        }
        throw new InvalidDataException($"Choose a desktop configuration with a [{Section}] section.");
    }

    private byte[]? ReadCurrent()
    {
        try
        {
            return File.ReadAllBytes(FilePath);
        }
        catch (FileNotFoundException)
        {
            return null;
        }
        catch (DirectoryNotFoundException)
        {
            return null;
        }
    }

    internal void Save(Dictionary<string, string> options)
    {
        var changes = options.Where(pair => this[pair.Key] != pair.Value).ToDictionary();
        if (ReadOnly)
        {
            // Keep edits in memory until the user saves a writable copy.
            foreach (var (key, value) in changes)
                _values[key] = _sessionOptions[key] = value;
            return;
        }
        if (changes.Count != 0 || _auxiliaryChanges.Count != 0)
            Write(FilePath, changes, saveAs: false);
    }

    internal void ValidateHostFolder(string folder)
    {
        if (string.IsNullOrWhiteSpace(folder))
            throw new InvalidDataException("Choose a folder to share.");
        if (Path.IsPathRooted(folder) && !Path.IsPathFullyQualified(folder))
            throw new InvalidDataException("Enter a full path or a path relative to the configuration file.");

        // The native drive appends a relative path before resolving any dot segments.
        string path = Path.Combine(Path.GetDirectoryName(FilePath)!, folder);
        if (Utf8.GetByteCount(path) >= PathCapacity)
            throw new InvalidDataException("The shared folder path is too long. Choose a shorter path.");
        if (!Directory.Exists(path))
            throw new InvalidDataException("The shared folder does not exist or cannot be opened.");
    }

    internal void ValidateConfigurationPath(string path)
    {
        if (Utf8.GetByteCount(path) >= PathCapacity)
            throw new InvalidDataException("Choose a shorter configuration file path.");
    }

    internal void SaveAs(string path, Dictionary<string, string> media)
    {
        path = Path.GetFullPath(path);
        ValidateConfigurationPath(path);
        if (ReadOnly)
        {
            if (PathComparer.Equals(path, FilePath) || File.Exists(path))
                throw new IOException("This configuration is read-only. Choose a new filename for the writable copy.");
            foreach (var (key, value) in _sessionOptions)
                media.TryAdd(key, value);
            media["READONLY"] = "false";
        }

        // Moving the profile must not grant access to a different folder with the same name.
        string directory = Path.GetDirectoryName(FilePath)!;
        if (SupportsHostDrive && directory != Path.GetDirectoryName(path) &&
            this["hdrvroot"] is { Length : > 0 } folder && !Path.IsPathRooted(folder))
            media["hdrvroot"] = Path.Combine(directory, folder);
        Write(path, media, saveAs: true);
        _sessionOptions.Clear();
        ReadOnly = false;
    }

    private void Write(string path, Dictionary<string, string> changes, bool saveAs)
    {
        bool sameFile = path.Equals(FilePath, OperatingSystem.IsWindows() ? StringComparison.OrdinalIgnoreCase
                                                                          : StringComparison.Ordinal);
        string directory = Path.GetDirectoryName(path)!;
        string updated = changes.Count != 0 || saveAs ? UpdateSection(_text, Section, changes, saveAs) : _text;
        updated = UpdateAuxiliarySections(updated, directory != Path.GetDirectoryName(FilePath));
        byte[] bytes = Utf8.GetBytes(updated);
        if (_hasBom)
            bytes = Encoding.UTF8.GetPreamble().Concat(bytes).ToArray();
        Directory.CreateDirectory(directory);
        // A read-only copy must use create-only semantics even if the target appears after the picker closes.
        bool replace = !ReadOnly && File.Exists(path);
        string temp = Path.Combine(directory, Path.GetRandomFileName());
        var stream = new FileStream(temp, FileMode.CreateNew, FileAccess.Write, FileShare.None);
        try
        {
            using (stream)
            {
                if (replace && !OperatingSystem.IsWindows())
                    File.SetUnixFileMode(temp, File.GetUnixFileMode(path));
                stream.Write(bytes);
            }
            if (sameFile)
            {
                var current = ReadCurrent();
                if ((_original == null) != (current == null) || !_original.AsSpan().SequenceEqual(current))
                    throw new IOException("The configuration has changed on disk. Reload it before saving.");
            }
            if (new FileInfo(path).LinkTarget != null)
                throw new IOException("Select the target file to avoid overwriting a symbolic link.");
            if (replace)
                File.Replace(temp, path, null);
            else
                File.Move(temp, path);

            // Keep subsequent dialogs in this session in sync with the saved file.
            FilePath = path;
            _text = updated;
            _original = bytes;
            _auxiliaryChanges.Clear();
            foreach (var (key, value) in changes)
                _values[key] = value;
        }
        finally
        {
            File.Delete(temp);
        }
    }

    private string SettingLine(string key, string prefix, string value)
    {
        if (value.Contains('\r') || value.Contains('\n') || value.Contains('\0') || value.Trim(' ') != value)
            throw new InvalidDataException($"Cannot write the value of {key} to the configuration.");
        if (key == "snddev_n" && Utf8.GetByteCount(value) >= _deviceCapacity)
            throw new InvalidDataException("The output device name is too long.");
        if (key == "NP2NETTAP" && Utf8.GetByteCount(value) >= PathCapacity)
            throw new InvalidDataException("The TAP device name is too long.");
        if (key == "hdrvroot" && Utf8.GetByteCount(value) >= PathCapacity)
            throw new InvalidDataException("The shared folder path is too long. Choose a shorter path.");
        // The native profile reader removes one pair of surrounding quotes.
        if (value.Length >= 2 && value[0] == '"' && value[^1] == '"')
            value = $"\"{value}\"";
        string line = prefix + value;
        // profile_enum reads each line into a 512-byte buffer.
        if (Utf8.GetByteCount(line) >= 512)
            throw new InvalidDataException(
                $"The line for {key} is too long. Shorten the value or remove extra spaces.");
        return line;
    }

    private static bool IsCapability(string key)
    {
        return key is "base_clock_20" or "base_clock_25" or "multiplier_limit" or "memory_limit" or
                      "fpu_modes" or "sound_sb16" or "sound_px";
    }

    private string UpdateSection(string text, string name, Dictionary<string, string> changes, bool saveAs = false)
    {
        // Keep the separators so mixed line endings and untouched lines survive a save.
        var lines = Regex.Split(text, @"(\r\n|\r|\n)");
        char[] whitespace = name == Section ? [' '] : [' ', '\t'];
        string newline = lines.Length > 1 ? lines[1] : Environment.NewLine;
        var positions = new Dictionary<string, int>(StringComparer.OrdinalIgnoreCase);
        int insertAt = -1;
        bool inside = false;
        for (int i = 0; i < lines.Length; i += 2)
        {
            string line = lines[i].Trim(whitespace);
            if (line.StartsWith('[') && line.EndsWith(']'))
            {
                if (inside)
                    insertAt = i;
                string section = line.Substring(1, line.Length - 2).Trim(whitespace);
                inside = section.Equals(name, StringComparison.OrdinalIgnoreCase);
                continue;
            }
            int equals = line.IndexOf('=');
            if (inside && equals >= 0)
                positions[line[..equals].TrimEnd(whitespace)] = i;
        }
        if (inside)
            insertAt = lines.Length;

        var additions = new StringBuilder();
        if (insertAt < 0)
        {
            insertAt = lines.Length;
            additions.Append('[').Append(name).Append(']').Append(newline);
        }
        foreach (var (key, value) in changes)
        {
            // Like the native reader, use the last occurrence across repeated sections.
            if (positions.TryGetValue(key, out int index))
            {
                string line = lines[index];
                int start = line.IndexOf('=') + 1;
                while (start < line.Length && line[start] == ' ')
                    start++;
                string prefix = line[..start];
                if (name != Section && Utf8.GetByteCount(prefix) + Utf8.GetByteCount(value) >= 512)
                    prefix = key + " = ";
                lines[index] = SettingLine(key, prefix, value);
            }
            else
                additions.Append(SettingLine(key, key + " = ", value)).Append(newline);
        }
        if (saveAs)
        {
            // Fill in desktop defaults without rewriting existing settings or exporting host capabilities.
            foreach (var (key, value) in _values)
            {
                if (!IsCapability(key) && !positions.ContainsKey(key) && !changes.ContainsKey(key))
                    additions.Append(SettingLine(key, key + " = ", value)).Append(newline);
            }
        }
        if (additions.Length == 0)
            return string.Concat(lines);
        if (insertAt == lines.Length && lines[^1].Length > 0)
            additions.Insert(0, newline);
        return string.Concat(lines.Take(insertAt)) + additions + string.Concat(lines.Skip(insertAt));
    }
}
