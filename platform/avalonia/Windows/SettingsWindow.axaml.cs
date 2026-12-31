using System.Globalization;
using Avalonia.Controls;
using Avalonia.Interactivity;

namespace NP2.Desktop;

public partial class SettingsWindow : Window
{
    private readonly SettingsFile _file;
    private readonly DevicePicker _audio;
    private readonly DevicePicker _joystick;

    internal SettingsWindow(SettingsFile file, int page)
    {
        InitializeComponent();
        _file = file;
        Pages.SelectedIndex = page;
        FileName.Text = file.FilePath;
        ToolTip.SetTip(FileName, file.FilePath);

        SoundEnabled.IsChecked = file["sounddrv"] == "SDL";
        SeekEnabled.IsChecked = file.Flag("Seek_Snd");
        SetVolume(GameVolume, GameLevel, file.Number("volume_M"));
        SetVolume(HardwareVolume, HardwareLevel, file.Number("Seek_Vol"));
        SetVolume(FloppyVolume, FloppyLevel, file.Number("FDDSndVol"));
        SetVolume(RelayVolume, RelayLevel, file.Number("BrdSndVol"));

        Fullscreen.IsChecked = file.Flag("Fullscreen");
        Rotation.SelectedIndex = file.Number("Rotation");
        FrameInterval.Text = file["SkpFrame"];
        NoWait.IsChecked = file.Flag("s_NOWAIT");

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
        if (!byte.TryParse(FrameInterval.Text, NumberStyles.None, CultureInfo.InvariantCulture, out byte interval))
            throw new InvalidDataException("Frame interval must be a whole number from 0 to 255.");
        if (Rotation.SelectedIndex is < 0 or > 2)
            throw new InvalidDataException("Select a screen rotation.");

        var options =
            new Dictionary<string, string> { ["sounddrv"] = SoundEnabled.IsChecked == true ? "SDL" : "nosound",
                ["snddev_n"] = _audio.Value(),
                ["volume_M"] = Volume(GameVolume),
                ["Seek_Vol"] = Volume(HardwareVolume),
                ["FDDSndVol"] = Volume(FloppyVolume),
                ["BrdSndVol"] = Volume(RelayVolume),
                ["Seek_Snd"] = Flag(SeekEnabled),
                ["Fullscreen"] = Flag(Fullscreen),
                ["Rotation"] = Rotation.SelectedIndex.ToString(CultureInfo.InvariantCulture),
                ["SkpFrame"] = interval.ToString(CultureInfo.InvariantCulture),
                ["s_NOWAIT"] = Flag(NoWait),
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
            _file.Save(ReadOptions());
            Close();
        }
        catch (Exception ex)
        {
            SaveError.Text = $"Could not save settings. {ex.Message}";
            SaveErrorPanel.IsVisible = true;
        }
    }
}
