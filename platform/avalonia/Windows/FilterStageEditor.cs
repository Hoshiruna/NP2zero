using System.Globalization;
using Avalonia.Automation;
using Avalonia.Controls;
using Avalonia.Layout;

namespace NP2.Desktop;

internal sealed class FilterStageEditor
{
    private sealed record Parameter(string Label, int Min, int Max, int Default);
    private sealed record Filter(string Name, params Parameter[] Fields);

    // Indices and field order match the legacy vf1_pN_pN rows.
    private static readonly Filter[] Filters = [
        new("Pass through"), new("Invert"), new("Reduce color depth", new Parameter("Bits off", 0, 7, 6)),
        new("Grayscale", new("Depth", 0, 8, 8), new("Hue", 0, 360, 0), new("Saturation", 0, 255, 0),
            new("Value", 0, 255, 255)),
        new("Gamma", new Parameter("Gamma ×10", 1, 255, 10)), new("Rotate hue", new Parameter("Degrees", 0, 360, 0)),
        new("HSV smoothing", new("Radius ×10", 5, 25, 15), new("Samples", 1, 5, 3), new("H limit", 0, 180, 30),
            new("S limit", 0, 128, 30), new("V limit", 0, 128, 90), new("Weight", 0, 2, 0)),
        new("RGB smoothing", new("Radius ×10", 5, 25, 15), new("Samples", 1, 5, 3), new("R limit", 0, 128, 30),
            new("G limit", 0, 128, 30), new("B limit", 0, 128, 30), new("Weight", 0, 2, 0))
    ];

    internal int Profile { get; }
    internal StackPanel View { get; } = new() { Spacing = 3 };
    private readonly string _key;
    private readonly string[] _original;
    private readonly CheckBox _enabled = new();
    private readonly ComboBox _type = new() { Width = 192 };
    private readonly WrapPanel _parameters = new();
    private readonly TextBlock _hint = new() { Classes = { "note" } };
    private readonly List<TextBox> _inputs = [];
    private readonly Dictionary<int, string?[]> _drafts = [];
    private int _shownType = -1;

    internal FilterStageEditor(SettingsFile file, int profile, int stage)
    {
        Profile = profile;
        _key = $"vf1_p{profile}_p{stage}";
        _original = file[_key].Split(',');
        _enabled.Content = $"Filter {stage + 1}";
        _enabled.IsChecked = _original[0] != "0";
        AutomationProperties.SetName(_type, $"Filter {stage + 1} type");
        _type.ItemsSource = Filters.Select(filter => filter.Name).ToArray();
        _type.SelectedIndex =
            int.TryParse(_original[1], out int type) && type >= 0 && type < Filters.Length ? type : -1;
        _type.SelectionChanged += (_, _) => ShowParameters();
        var header = new StackPanel { Orientation = Orientation.Horizontal, Spacing = 12 };
        header.Children.Add(_enabled);
        header.Children.Add(_type);
        View.Children.Add(header);
        View.Children.Add(_parameters);
        View.Children.Add(_hint);
        ShowParameters();
    }

    private void ShowParameters()
    {
        if (_shownType >= 0)
            _drafts[_shownType] = _inputs.Select(input => input.Text).ToArray();
        _inputs.Clear();
        _parameters.Children.Clear();
        int type = _shownType = _type.SelectedIndex;
        _hint.Text = type switch { -
                                   1 => "Unknown filter. Choose a type to replace it, or leave it unchanged.",
                                   3 => "Depth 0 uses 8 bits. Hue, saturation and value set the white point.",
                                   6 or
                                   7 => "Weight: 0 = uniform, 1 = linear, 2 = cosine. Use at least 8 for radius ×10 " +
                                        "and 2 samples to reach nearby pixels.",
                                   _ => null };
        _hint.IsVisible = _hint.Text != null;
        if (type < 0)
            return;
        var fields = Filters[type].Fields;
        bool originalType = _original[1] == type.ToString(CultureInfo.InvariantCulture);
        for (int i = 0; i < fields.Length; i++)
        {
            var field = fields[i];
            string initial = originalType ? _original[i + 2] : field.Default.ToString(CultureInfo.InvariantCulture);
            var input = new TextBox { Text = _drafts.TryGetValue(type, out var draft) ? draft[i] : initial };
            string label = $"{field.Label} ({field.Min}–{field.Max})";
            AutomationProperties.SetName(input, label);
            ToolTip.SetTip(input, label);
            var column = new StackPanel { Width = 68, Margin = new Avalonia.Thickness(0, 0, 5, 0) };
            column.Children.Add(new TextBlock { Text = field.Label });
            column.Children.Add(input);
            _parameters.Children.Add(column);
            _inputs.Add(input);
        }
    }

    internal bool TryRead(Dictionary<string, string> changes, out string error)
    {
        error = "";
        int type = _type.SelectedIndex;
        string[] row = (string[])_original.Clone();
        if ((_enabled.IsChecked == true) != (row[0] != "0"))
            row[0] = _enabled.IsChecked == true ? "1" : "0";
        if (type >= 0)
        {
            row[1] = type.ToString(CultureInfo.InvariantCulture);
            for (int i = 0; i < _inputs.Count; i++)
            {
                var field = Filters[type].Fields[i];
                string? text = _inputs[i].Text;
                // Do not normalize an untouched value from another version of the emulator.
                if (row[1] == _original[1] && text == _original[i + 2])
                    continue;
                if (!int.TryParse(text, NumberStyles.Integer, CultureInfo.InvariantCulture, out int value) ||
                    value < field.Min || value > field.Max)
                {
                    error =
                        $"Profile {Profile + 1}, {_enabled.Content}: enter {field.Label} from {field.Min} to {field.Max}.";
                    return false;
                }
                row[i + 2] = value.ToString(CultureInfo.InvariantCulture);
            }
        }
        changes[_key] = string.Join(',', row);
        return true;
    }
}
