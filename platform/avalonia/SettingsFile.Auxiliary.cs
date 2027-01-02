using System.Globalization;
using System.Text.RegularExpressions;
using Avalonia;

namespace NP2.Desktop;

internal sealed partial class SettingsFile
{
    private const string ToolSection = "NP2 tool";
    private static readonly StringComparer PathComparer =
        OperatingSystem.IsWindows() ? StringComparer.OrdinalIgnoreCase : StringComparer.Ordinal;
    private readonly Dictionary<string, Dictionary<string, string>> _auxiliaryChanges = new();
    private readonly List<string>[] _disks = [[], [], [], []];
    private readonly List<string> _skins = [];
    private int _historyLimit;

    internal string SkinFile { get; private set; } = "";
    internal IReadOnlyList<string> RecentSkins => _skins;
    internal IReadOnlyList<string> RecentDisks(int drive) => _disks[drive];

    internal static Dictionary<string, string> ReadSection(string text, string name)
    {
        var values = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        using var reader = new StringReader(text);
        bool inside = false;
        while (reader.ReadLine() is string line)
        {
            line = line.Trim(' ', '\t');
            if (line.StartsWith('[') && line.EndsWith(']'))
            {
                inside = line[1.. ^ 1].Trim(' ', '\t').Equals(name, StringComparison.OrdinalIgnoreCase);
                continue;
            }
            int equals = line.IndexOf('=');
            if (!inside || equals <= 0 || line[0] is ';' or '#')
                continue;
            string value = line[(equals + 1)..].Trim(' ', '\t');
            if (value.Length >= 2 && value[0] == '"' && value[^1] == '"')
                value = value[1.. ^ 1];
            values[line[..equals].TrimEnd(' ', '\t')] = value;
        }
        return values;
    }

    private void SetAuxiliary(string section, string key, string value)
    {
        if (!_auxiliaryChanges.TryGetValue(section, out var changes))
            _auxiliaryChanges[section] = changes = new(StringComparer.OrdinalIgnoreCase);
        changes[key] = value;
    }

    internal bool SupportsMemoryMap => _values.ContainsKey("mdbgwind");

    private static string WindowSection(MenuCommand command) => command switch {
        MenuCommand.ToolWindow => ToolSection, MenuCommand.SoftKeyboard => "Soft Keyboard",
        MenuCommand.KeyDisplay => "Key Display", MenuCommand.MemoryMap => "Memory Map",
        _ => throw new ArgumentOutOfRangeException(nameof(command))
    };

    internal PixelPoint? AuxiliaryPosition(MenuCommand command)
    {
        string section = WindowSection(command);
        var values = ReadSection(_text, section);
        if (_auxiliaryChanges.TryGetValue(section, out var pending))
            foreach (var (key, value) in pending)
                values[key] = value;
        if (int.TryParse(values.GetValueOrDefault("WindposX"), CultureInfo.InvariantCulture, out int x) &&
            int.TryParse(values.GetValueOrDefault("WindposY"), CultureInfo.InvariantCulture, out int y) &&
            x != int.MinValue && y != int.MinValue)
            return new PixelPoint(x, y);
        return null;
    }

    internal void RememberPosition(MenuCommand command, PixelPoint point)
    {
        string section = WindowSection(command);
        SetAuxiliary(section, "WindposX", point.X.ToString(CultureInfo.InvariantCulture));
        SetAuxiliary(section, "WindposY", point.Y.ToString(CultureInfo.InvariantCulture));
    }

    private string ResolveToolPath(string? value)
    {
        if (string.IsNullOrWhiteSpace(value))
            return "";
        try
        {
            string path = value.Replace('\\', Path.DirectorySeparatorChar);
            // Preserve Windows absolute paths when saving a profile from a different platform.
            if (!OperatingSystem.IsWindows() && (path.StartsWith("//") || (path.Length >= 2 && path[1] == ':')))
                return "";
            if (Path.IsPathRooted(path) && !Path.IsPathFullyQualified(path))
                return "";
            return Path.GetFullPath(path, Path.GetDirectoryName(FilePath)!);
        }
        catch (Exception ex) when (ex is ArgumentException or NotSupportedException or IOException)
        {
            return "";
        }
    }

    private void LoadToolSettings(Dictionary<string, string> main)
    {
        _historyLimit =
            int.TryParse(main.GetValueOrDefault("TWNDHIST"), out int count) && count > 0 ? Math.Min(count, 64) : 8;
        var tool = ReadSection(_text, ToolSection);
        SkinFile = ResolveToolPath(tool.GetValueOrDefault("SkinFile"));
        void LoadList(List<string> paths, string prefix, int limit)
        {
            for (int i = 0; i < limit; i++)
            {
                string path = ResolveToolPath(tool.GetValueOrDefault($"{prefix}{i:X}"));
                if (path.Length != 0 && !paths.Contains(path, PathComparer))
                    paths.Add(path);
            }
        }
        LoadList(_skins, "SkinMRU", 4);
        for (int drive = 0; drive < _disks.Length; drive++)
            LoadList(_disks[drive], $"FD{drive + 1}NAME", _historyLimit);
    }

    private static bool CanSavePath(string path) => path.IndexOfAny(['\r', '\n']) < 0 && path.TrimEnd() == path
                                                    && Utf8.GetByteCount(path) < 500;

    private void RememberPath(List<string> paths, string prefix, int limit, string path)
    {
        if (paths.Count > 0 && PathComparer.Equals(paths[0], path))
            return;
        paths.RemoveAll(item => PathComparer.Equals(item, path));
        paths.Insert(0, path);
        if (paths.Count > limit)
            paths.RemoveAt(limit);
        // A long mounted path can still be shown without exceeding the native INI line limit.
        int slot = 0;
        foreach (string item in paths)
            if (CanSavePath(item))
                SetAuxiliary(ToolSection, $"{prefix}{slot++:X}", item);
    }

    internal void RememberDisk(int drive, string? image)
    {
        string path = ResolveToolPath(image);
        if (path.Length != 0)
            RememberPath(_disks[drive], $"FD{drive + 1}NAME", _historyLimit, path);
    }

    internal void SelectSkin(string path)
    {
        if (path.Length != 0)
        {
            if (!CanSavePath(path))
                throw new InvalidDataException("Choose a shorter skin path without trailing spaces or line breaks.");
            RememberPath(_skins, "SkinMRU", 4, path);
        }
        SkinFile = path;
        SetAuxiliary(ToolSection, "SkinFile", path);
    }

    private string UpdateAuxiliarySections(string text, bool directoryChanged)
    {
        var changes = new Dictionary<string, Dictionary<string, string>>(_auxiliaryChanges);
        if (directoryChanged)
        {
            // Rebase even inactive drive slots without changing the live profile if Save As fails.
            var paths = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
            foreach (var (key, value) in ReadSection(_text, ToolSection))
            {
                if (!Regex.IsMatch(key, @"^(SkinFile|SkinMRU[0-3]|FD[1-4]NAME[0-9A-F]{1,2})$",
                                   RegexOptions.IgnoreCase | RegexOptions.CultureInvariant))
                    continue;
                if (!Path.IsPathRooted(value) && ResolveToolPath(value) is { Length : > 0 } absolute)
                    paths[key] = absolute;
            }
            if (changes.TryGetValue(ToolSection, out var pending))
                foreach (var (key, value) in pending)
                    paths[key] = value;
            if (paths.Count > 0)
                changes[ToolSection] = paths;
        }
        foreach (var (section, options) in changes)
            text = UpdateSection(text, section, options);
        return text;
    }
}
