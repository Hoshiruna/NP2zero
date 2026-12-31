using System.Globalization;
using System.Text;
using System.Text.RegularExpressions;

namespace NP2.Desktop;

internal sealed class SettingsFile
{
    private static readonly UTF8Encoding Utf8 = new(false, true);
    private readonly Dictionary<string, string> _values = new(StringComparer.OrdinalIgnoreCase);
    private readonly string _section;
    private readonly int _deviceCapacity;
    private byte[]? _original;
    private string _text;
    private readonly bool _hasBom;

    internal string FilePath { get; }
    internal string this[string key] => _values[key];
    internal bool Flag(string key) => _values[key] == "true";
    internal int Number(string key) => int.Parse(_values[key], CultureInfo.InvariantCulture);
    internal bool IsIA32 => _section == "NekoProject21kai";
    internal bool SupportsGamePort => _values.ContainsKey("GAMEPORT");

    internal SettingsFile(string? configuration)
    {
        if (NativeHost.ReadSettings(configuration, (key, value) => _values[key] = value) != HostResult.Ok)
            throw new InvalidOperationException(NativeHost.CopyError());

        FilePath = Path.GetFullPath(this["path"]);
        _section = this["section"];
        _deviceCapacity = Number("device_capacity");
        _values.Remove("path");
        _values.Remove("section");
        _values.Remove("device_capacity");

        _original = ReadCurrent();
        if (configuration != null && _original == null)
            throw new FileNotFoundException("The selected configuration file was moved.", FilePath);
        var bytes = _original.AsSpan();
        _hasBom = bytes.StartsWith(Encoding.UTF8.Preamble);
        try
        {
            _text = Utf8.GetString(_hasBom ? bytes[Encoding.UTF8.Preamble.Length..] : bytes);
        }
        catch (DecoderFallbackException)
        {
            throw new InvalidDataException("Save the configuration as UTF-8 before editing it.");
        }
        if (_text.Contains('\0'))
            throw new InvalidDataException("The configuration contains null characters. Check the file encoding.");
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
        var changes = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        foreach (var (key, value) in options)
        {
            if (this[key] == value)
                continue;
            if (value.Contains('\r') || value.Contains('\n') || value.Contains('\0') || value.Trim(' ') != value)
                throw new InvalidDataException($"Cannot write the value of {key} to the configuration.");
            if (key == "snddev_n" && Utf8.GetByteCount(value) >= _deviceCapacity)
                throw new InvalidDataException("The output device name is too long.");
            // The native profile reader removes one pair of surrounding quotes.
            changes.Add(key, value.Length >= 2 && value[0] == '"' && value[^1] == '"' ? $"\"{value}\"" : value);
        }
        if (changes.Count == 0)
            return;

        string updated = UpdateSection(changes);
        byte[] bytes = Utf8.GetBytes(updated);
        if (_hasBom)
            bytes = Encoding.UTF8.GetPreamble().Concat(bytes).ToArray();
        string directory = Path.GetDirectoryName(FilePath)!;
        Directory.CreateDirectory(directory);
        string temp = Path.Combine(directory, Path.GetRandomFileName());
        var stream = new FileStream(temp, FileMode.CreateNew, FileAccess.Write, FileShare.None);
        try
        {
            using (stream)
            {
                if (_original != null && !OperatingSystem.IsWindows())
                    File.SetUnixFileMode(temp, File.GetUnixFileMode(FilePath));
                stream.Write(bytes);
            }
            var current = ReadCurrent();
            if ((_original == null) != (current == null) || !_original.AsSpan().SequenceEqual(current))
                throw new IOException("The configuration has changed on disk. Reload it before saving.");
            if (current != null && new FileInfo(FilePath).LinkTarget != null)
                throw new IOException("Select the target file to avoid overwriting a symbolic link.");
            if (_original == null)
                File.Move(temp, FilePath);
            else
                File.Replace(temp, FilePath, null);

            // Keep subsequent dialogs in this session in sync with the saved file.
            _text = updated;
            _original = bytes;
            foreach (var (key, value) in options)
                _values[key] = value;
        }
        finally
        {
            File.Delete(temp);
        }
    }

    private static string SettingLine(string prefix, string value)
    {
        string line = prefix + value;
        // profile_enum reads each line into a 512-byte buffer.
        if (Utf8.GetByteCount(line) >= 512)
            throw new InvalidDataException(
                "The setting exceeds the line length limit. Shorten the device name or remove extra spaces.");
        return line;
    }

    private string UpdateSection(Dictionary<string, string> changes)
    {
        // Keep the separators so mixed line endings and untouched lines survive a save.
        var lines = Regex.Split(_text, @"(\r\n|\r|\n)");
        string newline = lines.Length > 1 ? lines[1] : Environment.NewLine;
        var positions = new Dictionary<string, int>(StringComparer.OrdinalIgnoreCase);
        int insertAt = -1;
        bool inside = false;
        for (int i = 0; i < lines.Length; i += 2)
        {
            string line = lines[i].Trim(' ');
            if (line.StartsWith('[') && line.EndsWith(']'))
            {
                if (inside)
                    insertAt = i;
                string section = line.Substring(1, line.Length - 2).Trim(' ');
                inside = section.Equals(_section, StringComparison.OrdinalIgnoreCase);
                continue;
            }
            int equals = line.IndexOf('=');
            if (inside && equals >= 0)
                positions[line[..equals].TrimEnd(' ')] = i;
        }
        if (inside)
            insertAt = lines.Length;

        var additions = new StringBuilder();
        if (insertAt < 0)
        {
            insertAt = lines.Length;
            additions.Append('[').Append(_section).Append(']').Append(newline);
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
                lines[index] = SettingLine(line[..start], value);
            }
            else
                additions.Append(SettingLine(key + " = ", value)).Append(newline);
        }
        if (additions.Length == 0)
            return string.Concat(lines);
        if (insertAt == lines.Length && lines[^1].Length > 0)
            additions.Insert(0, newline);
        return string.Concat(lines.Take(insertAt)) + additions + string.Concat(lines.Skip(insertAt));
    }
}
