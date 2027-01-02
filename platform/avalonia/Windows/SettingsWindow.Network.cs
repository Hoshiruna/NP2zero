using System.Globalization;
using System.Net.NetworkInformation;
using Avalonia.Controls;
using Avalonia.Interactivity;

namespace NP2.Desktop;

internal partial class SettingsWindow
{
    private void LoadNetworkOptions()
    {
        NetworkPage.IsVisible = _file.SupportsLgy98;
        if (!_file.SupportsLgy98)
            return;

        Lgy98Enabled.IsChecked = _file.Flag("USELGY98");
        Lgy98Mac.Text = _file["LGY98MAC"].Replace(' ', ':');

        int port = _file.Number("LGY98_IO");
        for (int address = 0x00d0; address <= 0x70d0; address += 0x1000)
            AddChoice(Lgy98Port, $"{address:X4}h", address, address == port);
        if (Lgy98Port.SelectedIndex < 0)
            AddChoice(Lgy98Port, port == 0 ? "Default (10D0h)" : $"Saved ({port:X4}h)", port, true);

        int irq = _file.Number("LGY98IRQ");
        AddChoice(Lgy98Interrupt, "INT0 (IRQ 3)", 3, irq == 3);
        AddChoice(Lgy98Interrupt, "INT1 (IRQ 5)", 5, irq == 5);
        AddChoice(Lgy98Interrupt, "INT2 (IRQ 6)", 6, irq == 6);
        AddChoice(Lgy98Interrupt, "INT5 (IRQ 12)", 12, irq == 12);
        if (Lgy98Interrupt.SelectedIndex < 0)
        {
            string label = irq is 0 or >= 16 ? "Default (IRQ 5)" : $"Saved (IRQ {irq})";
            AddChoice(Lgy98Interrupt, label, irq, true);
        }

        TapOptions.IsVisible = _file.SupportsTapSelection;
        if (_file.SupportsTapSelection)
        {
            TapDevice.SelectionChanged += (_, _) => ShowTapName();
            RefreshTapDevices();
        }
    }

    private sealed record TapChoice(string? Name, string Label)
    {
        public override string ToString() => Label;
    }

    private void ShowTapName() => TapNameRow.IsVisible = TapDevice.SelectedItem is TapChoice { Name : null };

    private void RefreshTapDevices()
    {
        var selected = TapDevice.SelectedItem as TapChoice;
        string? name = selected == null ? _file["NP2NETTAP"] : selected.Name;
        var choices = new List<TapChoice> { new("", "Default (TAP1)") };
        try
        {
            foreach (var adapter in NetworkInterface.GetAllNetworkInterfaces())
            {
                if (adapter.Description.StartsWith("TAP-", StringComparison.OrdinalIgnoreCase))
                    choices.Add(new(adapter.Name, adapter.Name));
            }
        }
        catch (NetworkInformationException)
        {
            // Manual entry remains available if adapter discovery fails.
        }

        choices.Add(new(null, "Other..."));
        int index = choices.FindIndex(item => string.Equals(item.Name, name, StringComparison.OrdinalIgnoreCase));
        if (index < 0)
        {
            index = choices.Count - 1;
            TapName.Text = name;
        }
        TapDevice.ItemsSource = choices;
        TapDevice.SelectedIndex = index;
    }

    private void OnRefreshTap(object? sender, RoutedEventArgs args) => RefreshTapDevices();

    private void SaveNetworkOptions(Dictionary<string, string> options)
    {
        if (!_file.SupportsLgy98)
            return;

        options["USELGY98"] = Flag(Lgy98Enabled);
        if (Lgy98Enabled.IsChecked != true)
            return;

        if (Lgy98Port.SelectedItem is ComboBoxItem { Tag : int port })
            options["LGY98_IO"] = port.ToString(CultureInfo.InvariantCulture);
        if (Lgy98Interrupt.SelectedItem is ComboBoxItem { Tag : int irq })
            options["LGY98IRQ"] = irq.ToString(CultureInfo.InvariantCulture);

        string mac = (Lgy98Mac.Text ?? "").Trim().Replace(':', ' ').Replace('-', ' ').ToLowerInvariant();
        if (mac != _file["LGY98MAC"])
        {
            string[] bytes = mac.Split(' ');
            if (bytes.Length != 6 || bytes.Any(b => b.Length != 2 || !b.All(Uri.IsHexDigit)) ||
                (Convert.ToByte(bytes[0], 16) & 1) != 0 || bytes.All(b => b == "00"))
            {
                Pages.SelectedItem = NetworkPage;
                Lgy98Mac.Focus();
                throw new InvalidDataException("Enter a unicast MAC address, such as 02:40:26:12:34:56.");
            }
            options["LGY98MAC"] = mac;
        }

        if (_file.SupportsTapSelection && TapDevice.SelectedItem is TapChoice choice)
        {
            string name = choice.Name ?? (TapName.Text ?? "").Trim();
            if (choice.Name == null && name.Length == 0)
            {
                Pages.SelectedItem = NetworkPage;
                TapName.Focus();
                throw new InvalidDataException("Enter a TAP device name or select Default (TAP1).");
            }
            if (!name.Equals(_file["NP2NETTAP"], StringComparison.OrdinalIgnoreCase))
                options["NP2NETTAP"] = name;
        }
    }
}
