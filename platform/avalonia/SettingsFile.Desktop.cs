using System.Globalization;

namespace NP2.Desktop;

internal sealed partial class SettingsFile
{
    private readonly Dictionary<string, string> _sessionOptions = new();
    internal string WindowTitle { get; private set; } = "";
    internal bool ReadOnly { get; private set; }
    internal bool ConfirmActions => Flag("comfirm_");
    internal bool ListFloppyFolder => Flag("dirfdlst");
    internal bool SupportsBanks => _values.ContainsKey("Use_BMS_");
    internal bool SupportsPegc => _values.ContainsKey("USEPEGCP");
    internal bool SupportsVideoFilters => _values.ContainsKey("vf1_enable");
    internal IReadOnlyList<int> Multipliers { get; private set; } = [];
    internal IReadOnlyList<int> Speeds { get; private set; } = [];

    private void LoadDesktopSettings(Dictionary<string, string> main)
    {
        bool Enabled(string key) =>
            main.GetValueOrDefault(key, "").Equals("true", StringComparison.OrdinalIgnoreCase) ||
            main.GetValueOrDefault(key) == "1";
        ReadOnly = Enabled("READONLY");
        WindowTitle = main.GetValueOrDefault("np2title", "").Trim();
        // The spelling is part of the original Win32 configuration format.
        _values["comfirm_"] = Enabled("comfirm_") ? "true" : "false";
        _values["dirfdlst"] = Enabled("dirfdlst") ? "true" : "false";
        int maximum = Math.Min(Number("multiplier_limit"), (int)(uint.MaxValue / Number("clk_base")));
        Multipliers = Presets(main.GetValueOrDefault("CPUMMENU"), 8, maximum, [2, 8, 16, 30, 42, 52, 62]);
        Speeds = Presets(main.GetValueOrDefault("CPUSMENU"), 9, ushort.MaxValue, [50, 75, 100, 150, 200, 400, 800]);
    }

    private static int[] Presets(string? text, int slots, int maximum, int[] defaults)
    {
        var result = new List<int>(slots);
        foreach (string item in (text ?? "").Split(',').Take(slots))
        {
            if (!int.TryParse(item, NumberStyles.Integer, CultureInfo.InvariantCulture, out int value))
                continue;
            if (value == 0)
                break;
            if (value > 0 && value <= maximum && !result.Contains(value))
                result.Add(value);
        }
        return result.Count == 0 ? defaults.Where(value => value <= maximum).ToArray() : result.ToArray();
    }
}
