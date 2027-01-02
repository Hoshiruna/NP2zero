using System.Globalization;
using Avalonia.Controls;
using Avalonia.Interactivity;

namespace NP2.Desktop;

internal partial class SettingsWindow
{
    private const int MidiPort = 5; // COMPORT_MIDI in commng.h

    private void LoadMidiOptions()
    {
        MpuEnabled.IsChecked = _file.Flag("USEMPU98");
        MpuAt.IsChecked = _file.Flag("optMPUAT");
        LoadMidiSwitches("optMPU98", MpuPort, MpuInterrupt);

        bool smpu = _file.SupportsSmpu;
        SmpuSettings.IsVisible = SmpuPortA.IsVisible = SmpuPortB.IsVisible = MutePortB.IsVisible = smpu;
        if (smpu)
        {
            SmpuEnabled.IsChecked = _file.Flag("USE_SMPU");
            MutePortB.IsChecked = _file.Flag("SMPUMUTB");
            LoadMidiSwitches("opt_SMPU", SmpuPort, SmpuInterrupt);
        }

        var modules = MidiChoices(NativeHost.DeviceKind.MidiModule);
        SetMidiChoice(MpuModule, modules, _file["mpu98mdl"]);
        if (smpu)
        {
            SetMidiChoice(SmpuAModule, modules, _file["smpuAmdl"]);
            SetMidiChoice(SmpuBModule, modules, _file["smpuBmdl"]);
        }
        SmpuInputs.IsVisible = smpu;
        MpuOutput.SelectionChanged += (_, _) => MpuInput.IsEnabled = UsesMidiPort;
        RefreshMidiDevices();
    }

    private bool UsesMidiPort => MpuOutput.SelectedItem is MidiChoice { Key : not null };

    private void LoadMidiSwitches(string key, ComboBox port, ComboBox interrupt)
    {
        int switches = Convert.ToByte(_file[key], 16);
        for (int i = 0; i < 16; i++)
            port.Items.Add($"{0xc0d0 + (i << 10):X4}h");
        port.SelectedIndex = switches >> 4;
        interrupt.ItemsSource = new[] { "INT0 (IRQ 3)", "INT1 (IRQ 5)", "INT2 (IRQ 6)", "INT5 (IRQ 12)" };
        interrupt.SelectedIndex = switches & 3;
    }

    private string MidiSwitches(string key, ComboBox port, ComboBox interrupt)
    {
        int reserved = Convert.ToByte(_file[key], 16) & 0x0c;
        int switches = (port.SelectedIndex << 4) | reserved | interrupt.SelectedIndex;
        return switches.ToString("x2", CultureInfo.InvariantCulture);
    }

    private sealed record MidiChoice(string? Key, string Label)
    {
        public override string ToString() => Label;
    }

    private static List<MidiChoice> MidiChoices(NativeHost.DeviceKind kind)
    {
        var devices = new List<MidiChoice>();
        if (NativeHost.ListDevices(kind, (key, name) => devices.Add(new MidiChoice(key, name))) != HostResult.Ok)
            throw new InvalidOperationException(NativeHost.CopyError());

        // WinMM can report the same name for multiple devices. A name alone cannot select one of them.
        var choices = new List<MidiChoice> { new("", "None") };
        foreach (var group in devices.GroupBy(device => device.Key))
            if (group.Count() == 1)
                choices.Add(group.First());
        return choices;
    }

    private static void SetMidiChoice(ComboBox list, List<MidiChoice> choices, string? saved)
    {
        var selected = list.SelectedItem as MidiChoice ?? new MidiChoice(saved, saved ?? "");
        var items = new List<MidiChoice>(choices);
        var match = items.Find(item => item.Key == selected.Key);
        if (match == null)
        {
            string label =
                selected.Key switch { null => selected.Label,
                                      "MIDI-OUT device" or "MIDI-IN device" => $"{selected.Key} (legacy)",
                                      _ => $"{selected.Key} (unavailable)" };
            match = selected with { Label = label };
            items.Add(match);
        }
        list.ItemsSource = items;
        list.SelectedItem = match;
    }

    private void RefreshMidiDevices()
    {
        var inputs = MidiChoices(NativeHost.DeviceKind.MidiInput);
        SetMidiChoice(MpuInput, inputs, _file["mpu98min"]);
        var outputs = MidiChoices(NativeHost.DeviceKind.MidiOutput);
        int port = _file.Number("mpu98port");
        if (port != MidiPort)
        {
            // Leave legacy serial routing alone unless the user explicitly chooses MIDI.
            var routes = new List<MidiChoice>(outputs);
            routes.Add(new MidiChoice(null, port is >= 1 and <= 4 ? $"Keep COM{port}" : "Keep existing port"));
            SetMidiChoice(MpuOutput, routes, null);
        }
        else
            SetMidiChoice(MpuOutput, outputs, _file["mpu98map"]);
        if (_file.SupportsSmpu)
        {
            SetMidiChoice(SmpuAOutput, outputs, _file["smpuAmap"]);
            SetMidiChoice(SmpuBOutput, outputs, _file["smpuBmap"]);
            SetMidiChoice(SmpuAInput, inputs, _file["smpuAmin"]);
            SetMidiChoice(SmpuBInput, inputs, _file["smpuBmin"]);
        }
    }

    private void OnRefreshMidi(object? sender, RoutedEventArgs args) => RefreshMidiDevices();

    private void SaveMidiOptions(Dictionary<string, string> options)
    {
        void SaveChoice(string key, ComboBox list)
        {
            if (list.SelectedItem is MidiChoice { Key : string value })
                options[key] = value;
        }

        options["USEMPU98"] = Flag(MpuEnabled);
        options["optMPUAT"] = Flag(MpuAt);
        options["optMPU98"] = MidiSwitches("optMPU98", MpuPort, MpuInterrupt);
        if (UsesMidiPort)
        {
            options["mpu98port"] = MidiPort.ToString(CultureInfo.InvariantCulture);
            SaveChoice("mpu98map", MpuOutput);
            SaveChoice("mpu98min", MpuInput);
        }
        SaveChoice("mpu98mdl", MpuModule);

        if (!_file.SupportsSmpu)
            return;

        options["USE_SMPU"] = Flag(SmpuEnabled);
        options["opt_SMPU"] = MidiSwitches("opt_SMPU", SmpuPort, SmpuInterrupt);
        options["SMPUMUTB"] = Flag(MutePortB);
        SaveChoice("smpuAmap", SmpuAOutput);
        SaveChoice("smpuAmdl", SmpuAModule);
        SaveChoice("smpuBmap", SmpuBOutput);
        SaveChoice("smpuBmdl", SmpuBModule);
        SaveChoice("smpuAmin", SmpuAInput);
        SaveChoice("smpuBmin", SmpuBInput);

        var assigned = new Dictionary<string, string>();
        void CheckInput(ComboBox input, string key)
        {
            if (input.SelectedItem is not MidiChoice { Key : string name } || name.Length == 0 ||
                name == "MIDI-IN device" || assigned.TryAdd(name, key))
                return;
            if (_file[key] == name && _file[assigned[name]] == name && _file.Flag("USE_SMPU") &&
                (assigned[name] != "mpu98min" || _file.Flag("USEMPU98")))
                return;
            Pages.SelectedItem = MidiPage;
            input.Focus();
            throw new InvalidDataException($"Choose a different MIDI input. {name} is already assigned.");
        }
        if (MpuEnabled.IsChecked == true && UsesMidiPort)
            CheckInput(MpuInput, "mpu98min");
        if (SmpuEnabled.IsChecked == true)
        {
            CheckInput(SmpuAInput, "smpuAmin");
            CheckInput(SmpuBInput, "smpuBmin");
        }

        if (MpuEnabled.IsChecked == true && SmpuEnabled.IsChecked == true &&
            MpuPort.SelectedIndex == SmpuPort.SelectedIndex &&
            (!_file.Flag("USEMPU98") || !_file.Flag("USE_SMPU") || _file["optMPU98"][0] != options["optMPU98"][0] ||
             _file["opt_SMPU"][0] != options["opt_SMPU"][0]))
        {
            Pages.SelectedItem = MidiPage;
            SmpuPort.Focus();
            throw new InvalidDataException("Choose different I/O ports for MPU-PC98II and S-MPU.");
        }
    }
}
