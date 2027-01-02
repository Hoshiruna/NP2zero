using System.Globalization;
using Avalonia.Controls;
using Avalonia.Interactivity;

namespace NP2.Desktop;

internal partial class IdeOptionsWindow : Window
{
    // The profile stores the controller's device type, not the host's slot kind.
    private static readonly string[] DeviceTypes = { "Disabled", "Hard disk", "CD-ROM" };
    private readonly SettingsFile _file;
    private readonly ComboBox[] _drives;

    internal IdeOptionsWindow(SettingsFile file)
    {
        InitializeComponent();
        _file = file;
        _drives = new[] { PrimaryMaster, PrimarySlave, SecondaryMaster, SecondarySlave };
        for (int i = 0; i < _drives.Length; i++)
        {
            int type = file.Number($"IDE{i + 1}TYPE");
            _drives[i].ItemsSource = DeviceTypes;
            _drives[i].SelectedIndex = type < DeviceTypes.Length ? type : -1;
        }

        ReadDelay.Text = file["IDERWAIT"];
        WriteDelay.Text = file["IDEWWAIT"];
        UseEcc.IsChecked = file.Flag("USECDECC");
        SkipData.IsChecked = file.Flag("CDDTSKIP");
        ReadOnlyHint.IsVisible = file.ReadOnly;
        if (file.ReadOnly)
            SaveButton.Content = "Apply";
        UseIdeBios.IsChecked = file.Flag("IDE_BIOS");
        AutoBios.IsChecked = file.Flag("AIDEBIOS");
    }

    private static string Delay(TextBox field, string name)
    {
        if (!uint.TryParse(field.Text, NumberStyles.None, CultureInfo.InvariantCulture, out var cycles) ||
            cycles > 100_000_000)
        {
            field.Focus();
            throw new InvalidDataException($"{name} interrupt delay must be a whole number from 0 to 100,000,000.");
        }
        return cycles.ToString(CultureInfo.InvariantCulture);
    }

    private void OnSave(object? sender, RoutedEventArgs args)
    {
        try
        {
            var options =
                new Dictionary<string, string> { ["IDERWAIT"] = Delay(ReadDelay, "Read"),
                                                 ["IDEWWAIT"] = Delay(WriteDelay, "Write"),
                                                 ["USECDECC"] = UseEcc.IsChecked == true ? "true" : "false",
                                                 ["CDDTSKIP"] = SkipData.IsChecked == true ? "true" : "false",
                                                 ["IDE_BIOS"] = UseIdeBios.IsChecked == true ? "true" : "false",
                                                 ["AIDEBIOS"] = AutoBios.IsChecked == true ? "true" : "false" };
            for (int i = 0; i < _drives.Length; i++)
            {
                int type = _drives[i].SelectedIndex;
                if (type >= 0)
                    options[$"IDE{i + 1}TYPE"] = type.ToString(CultureInfo.InvariantCulture);
            }
            _file.Save(options);
            Close();
        }
        catch (Exception ex)
        {
            SaveError.Text = $"Could not save IDE settings. {ex.Message}";
            SaveError.IsVisible = true;
        }
    }

    private void OnCancel(object? sender, RoutedEventArgs args) => Close();
}
