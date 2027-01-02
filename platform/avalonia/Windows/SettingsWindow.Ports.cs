using System.Globalization;
using System.Text.RegularExpressions;
using Avalonia.Controls;
using Avalonia.Interactivity;
using Microsoft.Win32;

namespace NP2.Desktop;

internal partial class SettingsWindow
{
    private sealed record PortChoice(string? Device, string Label)
    {
        public override string ToString() => Label;
    }

    private IEnumerable<(int Number, ComboBox Device, ComboBox Rate)> SerialPorts()
    {
        yield return (1, Com1Device, Com1Rate);
        if (_file.SupportsPc9861)
        {
            yield return (2, Com2Device, Com2Rate);
            yield return (3, Com3Device, Com3Rate);
        }
    }

    private static IEnumerable<string> HostPorts()
    {
        if (OperatingSystem.IsWindows())
        {
            using var key = Registry.LocalMachine.OpenSubKey(@"HARDWARE\DEVICEMAP\SERIALCOMM");
            if (key == null)
                yield break;
            foreach (string entry in key.GetValueNames())
                if (key.GetValue(entry) is string name &&
                    Regex.IsMatch(name, @"\ACOM[1-9][0-9]*\z", RegexOptions.IgnoreCase))
                    yield return name.ToUpperInvariant();
            yield break;
        }

        foreach (string path in Directory.EnumerateFileSystemEntries("/dev"))
            if (Regex.IsMatch(path, @"\A/dev/(tty(S|USB|ACM)[0-9]+|cu\.[\w.-]+)\z"))
                yield return path;
    }

    private static string PortName(string name)
    {
        if (!OperatingSystem.IsWindows())
            return name;
        return (name.StartsWith(@"\\.\", StringComparison.Ordinal) ? name[4..] : name).ToUpperInvariant();
    }

    private void LoadPortOptions()
    {
        JastSound.IsChecked = _file.Flag("jast_snd");
        PrinterCapture.IsChecked = _file.Flag("PRNCAP") && !_file.Flag("jast_snd");
        JastSound.IsCheckedChanged += (_, _) =>
        {
            if (JastSound.IsChecked == true)
                PrinterCapture.IsChecked = false;
        };
        PrinterCapture.IsCheckedChanged += (_, _) =>
        {
            if (PrinterCapture.IsChecked == true)
                JastSound.IsChecked = false;
        };
        ExpansionPorts.IsVisible = _file.SupportsPc9861;
        Pc9861Enabled.IsChecked = _file.SupportsPc9861 && _file.Flag("pc9861_e");
        foreach (var (number, device, rate) in SerialPorts())
        {
            string prefix = $"com{number}";
            string speed = _file[prefix + "_bps"];
            var rates = new List<string> { "Automatic", "75",   "110",  "150",   "300",   "600",   "1200",
                                           "2400",      "4800", "9600", "19200", "38400", "57600", "115200" };
            if (!rates.Contains(speed))
                rates.Add(speed);
            rate.ItemsSource = rates;
            rate.SelectedItem = _file.Flag(prefix + "dir") ? rates[0] : speed;
            device.SelectionChanged += (_, _) =>
            { rate.IsEnabled = device.SelectedItem is PortChoice { Device.Length : > 0 }; };
        }
        RefreshPorts();
    }

    private PortChoice SavedPort(int number)
    {
        string prefix = $"com{number}";
        int route = _file.Number(prefix + "port");
        string name = _file[prefix + "mmap"];
        if (route == 0)
            return new("", "None");
        if (route == number && name.Length > 0)
            return new(name, PortName(name));
        // Older configurations can route through another slot or use this field for MIDI.
        if (route == MidiPort)
            return new(null, "Keep MIDI");
        if (route is >= 1 and <= 4)
            return new(null, $"Keep COM{route} mapping");
        return new(null, "Keep existing port");
    }

    private void RefreshPorts()
    {
        string[] devices;
        try
        {
            devices = HostPorts().Distinct().OrderBy(name => name.Length).ThenBy(name => name).ToArray();
        }
        catch (Exception ex)
            when (ex is IOException or UnauthorizedAccessException or System.Security.SecurityException)
        {
            devices = [];
        }

        foreach (var (number, list, _) in SerialPorts())
        {
            var saved = SavedPort(number);
            var selected = list.SelectedItem as PortChoice ?? saved;
            var choices = new List<PortChoice> { new("", "None") };
            choices.AddRange(devices.Select(path => new PortChoice(path, path)));
            if (saved.Device == null)
                choices.Add(saved);
            if (selected.Device is { Length : > 0 } name)
            {
                name = PortName(name);
                selected = choices.Find(item => item.Device == name) ?? new PortChoice(name, $"{name} (unavailable)");
                if (!choices.Contains(selected))
                    choices.Add(selected);
            }
            list.ItemsSource = choices;
            list.SelectedIndex = choices.IndexOf(selected);
        }
    }

    private void OnRefreshPorts(object? sender, RoutedEventArgs args) => RefreshPorts();

    private void SavePortOptions(Dictionary<string, string> options)
    {
        options["jast_snd"] = Flag(JastSound);
        options["PRNCAP"] = Flag(PrinterCapture);
        if (_file.SupportsPc9861)
            options["pc9861_e"] = Flag(Pc9861Enabled);

        foreach (var (number, list, rate) in SerialPorts())
        {
            if (number > 1 && Pc9861Enabled.IsChecked != true)
                continue;
            if (list.SelectedItem is not PortChoice { Device : string device })
                continue;

            string prefix = $"com{number}";
            options[prefix + "port"] = device.Length == 0 ? "0" : number.ToString(CultureInfo.InvariantCulture);
            if (device.Length == 0)
                continue;
            if (PortName(_file[prefix + "mmap"]) != device)
                options[prefix + "mmap"] = device;
            options[prefix + "dir"] = rate.SelectedIndex == 0 ? "true" : "false";
            if (rate.SelectedIndex > 0 && rate.SelectedItem is string speed)
                options[prefix + "_bps"] = speed;
        }

        if (Pc9861Enabled.IsChecked == true)
            CheckSerialAssignments(options);
    }

    private void CheckSerialAssignments(Dictionary<string, string> options)
    {
        string AssignedDevice(int number, bool original)
        {
            string Value(string key) => !original && options.TryGetValue(key, out var value) ? value : _file[key];
            string slot = Value($"com{number}port");
            return slot is "1" or "2" or "3" ? PortName(Value($"com{slot}mmap")) : "";
        }

        var owners = new Dictionary<string, int>();
        foreach (var (number, list, _) in SerialPorts())
        {
            string device = AssignedDevice(number, false);
            if (device.Length == 0 || owners.TryAdd(device, number))
                continue;
            int other = owners[device];
            if (_file.Flag("pc9861_e") && AssignedDevice(number, true) == device &&
                AssignedDevice(other, true) == device)
                continue;

            Pages.SelectedItem = PortsPage;
            list.Focus();
            throw new InvalidDataException($"COM{other} and COM{number} both use {device}. Choose different devices.");
        }
    }
}
