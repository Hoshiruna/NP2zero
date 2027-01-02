using System.Globalization;
using Avalonia.Controls;
using Avalonia.Interactivity;

namespace NP2.Desktop;

internal partial class SettingsWindow : Window
{
    private readonly SettingsFile _file;
    private readonly EmulatorSession _session;
    private readonly DevicePicker _audio;
    private readonly DevicePicker _joystick;
    internal IReadOnlySet<string> ChangedKeys { get; private set; } = new HashSet<string>();

    internal SettingsWindow(SettingsFile file, EmulatorSession session, bool openScreen = false)
    {
        InitializeComponent();
        _file = file;
        _session = session;
        ReadOnlyHint.IsVisible = file.ReadOnly;
        if (file.ReadOnly)
            SaveButton.Content = "Apply";
        Pages.SelectedItem = openScreen ? ScreenPage : SystemPage;
        LoadSystemOptions();
        LoadScreenOptions();
        LoadAudioOptions();
        LoadInputOptions();
        LoadMidiOptions();
        LoadPortOptions();
        LoadNetworkOptions();
        LoadHostDriveOptions();

        SoundEnabled.IsChecked = file["sounddrv"] == "SDL";
        SeekEnabled.IsChecked = file.Flag("Seek_Snd");
        SetVolume(GameVolume, GameLevel, file.Number("volume_M"));
        SetVolume(HardwareVolume, HardwareLevel, file.Number("Seek_Vol"));
        SetVolume(FloppyVolume, FloppyLevel, file.Number("FDDSndVol"));
        SetVolume(RelayVolume, RelayLevel, file.Number("BrdSndVol"));

        JoystickEnabled.IsChecked = file.Flag("Joystick");
        Axes.Text = file["Joy1amap"];
        Buttons.Text = file["Joy1bmap"];
        Functions.Text = file["Joy1_btn"];
        GamePortOptions.IsVisible = file.SupportsGamePort;
        if (file.SupportsGamePort)
        {
            GamePort.IsChecked = file.Flag("GAMEPORT");
            Analog.IsChecked = file.Flag("ANLG_JOY");
        }
        _audio = new DevicePicker(
            NativeHost.DeviceKind.Playback, OutputDevice, SoundEnabled, AudioIssue, file["snddev_n"]);
        _joystick = new DevicePicker(
            NativeHost.DeviceKind.Joystick, JoystickDevice, JoystickEnabled, JoystickIssue, file["Joy1_dev"]);
    }

    private static void SetVolume(Slider slider, TextBlock display, int value)
    {
        slider.Value = value;
        display.Text = $"{value}%";
        slider.ValueChanged += (_, _) => display.Text = $"{Volume(slider)}%";
    }

    private static string Volume(Slider slider) => Math.Round(slider.Value).ToString(CultureInfo.InvariantCulture);
    private static string Flag(CheckBox toggle) => toggle.IsChecked == true ? "true" : "false";

    private string ReadInteger(TabItem page, TextBox field, string label, int min, int max)
    {
        if (int.TryParse(field.Text, NumberStyles.None, CultureInfo.InvariantCulture, out int value) && value >= min &&
            value <= max)
            return value.ToString(CultureInfo.InvariantCulture);
        Pages.SelectedItem = page;
        field.Focus();
        throw new InvalidDataException($"{label} must be a whole number from {min} to {max}.");
    }

    private static string Mapping(TextBox field, string label, int count, byte maximum = byte.MaxValue)
    {
        bool IsValid(string token) =>
            token.Length == 2 &&
            byte.TryParse(token, NumberStyles.AllowHexSpecifier, CultureInfo.InvariantCulture, out byte code) &&
            code <= maximum;

        var tokens = (field.Text ?? "").Split(' ', StringSplitOptions.RemoveEmptyEntries);
        if (tokens.Length != count || !tokens.All(IsValid))
            throw new InvalidDataException(
                $"Enter {count} space-separated values for {label}, from 00 to {maximum:x2}.");
        return string.Join(" ", tokens).ToLowerInvariant();
    }

    private Dictionary<string, string> ReadOptions()
    {
        var options =
            new Dictionary<string, string> { ["sounddrv"] = SoundEnabled.IsChecked == true ? "SDL" : "nosound",
                ["snddev_n"] = _audio.Value(),
                ["volume_M"] = Volume(GameVolume),
                ["Seek_Vol"] = Volume(HardwareVolume),
                ["FDDSndVol"] = Volume(FloppyVolume),
                ["BrdSndVol"] = Volume(RelayVolume),
                ["Seek_Snd"] = Flag(SeekEnabled),
                ["Joystick"] = Flag(JoystickEnabled),
                ["Joy1_dev"] = _joystick.Value(),
                ["Joy1amap"] = Mapping(Axes, "axis indices", 2),
                ["Joy1bmap"] = Mapping(Buttons, "button indices", 4),
                ["Joy1_btn"] = Functions.Text == _file["Joy1_btn"] ? _file["Joy1_btn"]
                                                                   : Mapping(Functions, "PC-98 actions", 4, 7) };
        if (_file.SupportsGamePort)
        {
            options["GAMEPORT"] = Flag(GamePort);
            options["ANLG_JOY"] = Flag(Analog);
        }
        SaveSystemOptions(options);
        SaveScreenOptions(options);
        SaveAudioOptions(options);
        SaveInputOptions(options);
        SaveMidiOptions(options);
        SavePortOptions(options);
        SaveNetworkOptions(options);
        SaveHostDriveOptions(options);
        return options;
    }

    private void OnRefreshAudio(object? sender, RoutedEventArgs args)
    {
        SaveErrorPanel.IsVisible = false;
        _audio.Refresh();
    }

    private void OnRefreshJoystick(object? sender, RoutedEventArgs args)
    {
        SaveErrorPanel.IsVisible = false;
        _joystick.Refresh();
    }

    private void OnCancel(object? sender, RoutedEventArgs args) => Close();

    private void OnSave(object? sender, RoutedEventArgs args)
    {
        try
        {
            var options = ReadOptions();
            ChangedKeys = options.Keys.Where(key => options[key] != _file[key]).ToHashSet();
            if (ChangedKeys.Any(key => key.StartsWith("vf1_", StringComparison.Ordinal)))
                _session.SaveVideoFilters(_file, options);
            else
                _file.Save(options);
            Close(true);
        }
        catch (Exception ex)
        {
            SaveError.Text = $"Could not save settings. {ex.Message}";
            SaveErrorPanel.IsVisible = true;
        }
    }
}
