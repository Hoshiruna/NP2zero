using System.Globalization;
using Avalonia.Controls;

namespace NP2.Desktop;

internal sealed class DevicePicker
{
    private sealed record Choice(string Key, string Label, string? Error = null)
    {
        public override string ToString() => Label;
    }

    private readonly NativeHost.DeviceKind _kind;
    private readonly ComboBox _list;
    private readonly CheckBox _enabled;
    private readonly SelectableTextBlock _issue;
    private readonly string _savedKey;
    private Choice? Selected => _list.SelectedItem as Choice;

    internal DevicePicker(
        NativeHost.DeviceKind kind, ComboBox list, CheckBox enabled, SelectableTextBlock issue, string savedKey)
    {
        _kind = kind;
        _list = list;
        _enabled = enabled;
        _issue = issue;
        _savedKey = savedKey;
        _list.SelectionChanged += (_, _) => ShowIssue();
        _enabled.IsCheckedChanged += (_, _) => ShowIssue();
        Populate(savedKey);
    }

    private void ShowIssue()
    {
        _issue.Text = Selected?.Error;
        _issue.IsVisible = Selected is { Error : not null } choice && NeedsDevice(choice);
    }

    private bool NeedsDevice(Choice choice) => _enabled.IsChecked == true ||
                                               (choice.Key != "" && choice.Key != _savedKey);

    internal void Refresh() => Populate(Selected?.Key ?? _savedKey);

    private void Populate(string key)
    {
        bool audio = _kind == NativeHost.DeviceKind.Playback;
        var devices = new List<Choice>();
        var result = NativeHost.ListDevices(
            _kind, (id, name) => devices.Add(new Choice(id, audio ? name : $"{id} · {name}")));
        string? error = result == HostResult.Ok ? null : NativeHost.CopyError();
        if (error == null && devices.Count == 0)
            error = audio ? "No playback devices found." : "Connect a joystick and refresh the list.";

        var choices = new List<Choice> { new("", audio ? "System default" : "Automatic (first joystick)", error) };
        foreach (var group in devices.GroupBy(device => device.Key))
        {
            if (group.Key.Length == 0)
                continue;
            var device = group.First();
            if (group.Count() > 1)
                choices.Add(new Choice(device.Key,
                    $"{device.Label} (duplicate)",
                    "Multiple devices have this name. Select another device or use the system default."));
            else
                choices.Add(device with { Error = error });
        }

        // A missing saved device must remain selected, even across a refresh.
        // The joystick parser accepts leading zeros. Keep the original spelling on save.
        string lookup = key;
        if (!audio && int.TryParse(key, NumberStyles.None, CultureInfo.InvariantCulture, out int index))
            lookup = index.ToString(CultureInfo.InvariantCulture);
        var selected = choices.Find(choice => choice.Key == lookup);
        if (selected != null && lookup != key)
        {
            int position = choices.IndexOf(selected);
            selected = selected with { Key = key };
            choices[position] = selected;
        }
        if (selected == null)
        {
            selected = new Choice(key,
                $"{key} (unavailable)",
                error ?? "Reconnect the selected device and refresh the list, or choose another device.");
            choices.Add(selected);
        }
        _list.ItemsSource = choices;
        _list.SelectedItem = selected;
        ShowIssue();
    }

    internal string Value()
    {
        // A device can disappear while the settings dialog is open.
        if (Selected is {} current && NeedsDevice(current))
            Refresh();
        var choice = Selected ?? throw new InvalidDataException("Select a device.");
        if (NeedsDevice(choice) && choice.Error != null)
        {
            string source = _kind == NativeHost.DeviceKind.Playback ? "Audio" : "Joystick";
            throw new InvalidDataException($"{source} settings. {choice.Error}");
        }
        return choice.Key;
    }
}
