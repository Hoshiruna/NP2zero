using System.Globalization;
using Avalonia.Controls;

namespace NP2.Desktop;

internal partial class SettingsWindow
{
    private static readonly int[] MultiplierPresets = { 1,  2,  4,  5,  6,  8,   10,  12,  16,  20,  24, 30,
                                                        32, 34, 36, 40, 42, 44,  46,  48,  50,  52,  54, 56,
                                                        58, 60, 62, 64, 66, 68,  70,  72,  74,  76,  78, 80,
                                                        82, 84, 86, 88, 90, 100, 120, 140, 163, 180, 204 };

    // The profile stores extended memory in MB. The menu includes the first 640 KB.
    private static readonly int[] MemoryPresets = { 0, 1, 3, 7, 11, 13, 16, 32, 64, 120, 230, 512, 1024 };

    private static void AddChoice(ComboBox list, string label, int value, bool selected)
    {
        var item = new ComboBoxItem { Content = label, Tag = value };
        list.Items.Add(item);
        if (selected)
            list.SelectedItem = item;
    }

    private void LoadSystemOptions()
    {
        ItfWork.IsChecked = _file.Flag("ITF_WORK");
        FastMemoryCheck.IsVisible = _file.SupportsFastMemoryCheck;
        FastMemoryCheck.IsChecked = _file.FastMemoryCheck;
        Drive3.IsChecked = _file.Flag("FDDRIVE3");
        Drive4.IsChecked = _file.Flag("FDDRIVE4");
        ConfirmActions.IsChecked = _file.ConfirmActions;
        FloppyFolder.IsChecked = _file.ListFloppyFolder;
        UseBios.IsChecked = _file.Flag("USE_BIOS");
        BiosIo.IsChecked = _file.Flag("BIOSIOEM");
        RamD.IsChecked = _file.Flag("USERAM_D");
        BankOptions.IsVisible = _file.SupportsBanks;
        if (_file.SupportsBanks)
        {
            UseBanks.IsChecked = _file.Flag("Use_BMS_");
            BankPort.Text = _file["BMS_Port"];
            BankCount.Text = _file["BMS_Size"];
        }

        int baseClock = _file.Number("clk_base");
        foreach (int hz in new[] { _file.Number("base_clock_20"), _file.Number("base_clock_25") })
            AddChoice(CpuBaseClock, FormatFrequency(hz), hz, hz == baseClock);

        int multiplier = _file.Number("clk_mult");
        int limit = _file.Number("multiplier_limit");
        foreach (int value in MultiplierPresets.Where(v => v <= limit))
            AddChoice(CpuMultiplier, value.ToString(CultureInfo.InvariantCulture), value, value == multiplier);
        AddChoice(CpuMultiplier, "Custom", 0, CpuMultiplier.SelectedIndex < 0);
        CustomMultiplier.Text = _file["clk_mult"];
        CpuBaseClock.SelectionChanged += (_, _) => UpdateCpuFrequency();
        CpuMultiplier.SelectionChanged += (_, _) => UpdateCpuFrequency();
        CustomMultiplier.TextChanged += (_, _) => UpdateCpuFrequency();
        UpdateCpuFrequency();

        CpuStabilizer.IsChecked = _file.Number("CPUSTABF") > 0;
        DynamicCpuOptions.IsVisible = _file.SupportsDynamicCpu;
        if (_file.SupportsDynamicCpu)
        {
            DynamicCpu.IsChecked = _file.Flag("ASYNCCPU");
            int priority = _file.Number("ASYNCLVL");
            AddChoice(CpuPriority, "Performance", 100, priority == 100);
            AddChoice(CpuPriority, "Timing stability", 0, priority == 0);
            if (priority is > 0 and < 100)
                AddChoice(CpuPriority, $"Custom ({priority})", priority, true);
        }

        LoadFpuModes();
        int memory = _file.Number("ExMemory");
        int memoryLimit = _file.Number("memory_limit");
        foreach (int value in MemoryPresets.Append(memory).Distinct().Order().Where(v => v <= memoryLimit))
            AddChoice(TotalMemory, value == 0 ? "640 KB" : $"{value}.6 MB", value, value == memory);
        TotalMemory.IsEnabled = memoryLimit > 0;

        PciOptions.IsVisible = _file.SupportsPci;
        if (_file.SupportsPci)
        {
            PciEnabled.IsChecked = _file.Flag("USE98PCI");
            Bios32Enabled.IsChecked = _file.Flag("P_BIOS32");
        }
        StateOptions.IsVisible = _file.SupportsSaveStates || _file.SupportsResume;
        ShowStateMenu.IsVisible = _file.SupportsSaveStates;
        ShowStateMenu.IsChecked = _file.ShowStateMenu;
        AutoResume.IsVisible = _file.SupportsResume;
        AutoResume.IsChecked = _file.AutoResume;
    }

    private void LoadFpuModes()
    {
        // Bit positions are the native FPU_TYPE values, independent of the visible list order.
        int modes = _file.Number("fpu_modes");
        FpuOptions.IsVisible = modes != 0;
        if (modes == 0)
            return;

        string[] names = { "80-bit extended", "64-bit double", "64-bit double with INT64 load/store" };
        for (int id = 0; id < names.Length; id++)
        {
            if ((modes & (1 << id)) != 0)
                AddChoice(FpuPrecision, names[id], id, id == _file.Number("FPU_TYPE"));
        }

        if (FpuPrecision.SelectedIndex < 0)
            FpuPrecision.PlaceholderText = "Saved mode unavailable";
    }

    private static string FormatFrequency(decimal hz) => FormattableString.Invariant($"{hz / 1_000_000:0.0000} MHz");

    private int SelectedBaseClock =>
        CpuBaseClock.SelectedItem is ComboBoxItem { Tag : int hz } ? hz : _file.Number("clk_base");

    // The core stores the resulting frequency in a 32-bit unsigned integer.
    private int MultiplierLimit => Math.Min(_file.Number("multiplier_limit"), (int)(uint.MaxValue / SelectedBaseClock));

    private int SelectedMultiplier()
    {
        if (CpuMultiplier.SelectedItem is ComboBoxItem { Tag : int preset } && preset > 0)
            return preset;
        return int.TryParse(CustomMultiplier.Text, NumberStyles.None, CultureInfo.InvariantCulture, out int value)
                   ? value
                   : 0;
    }

    private void UpdateCpuFrequency()
    {
        CustomMultiplier.IsVisible = CpuMultiplier.SelectedItem is ComboBoxItem { Tag : 0 };
        int multiplier = SelectedMultiplier();
        int limit = MultiplierLimit;
        CpuFrequency.Text = multiplier > 0 && multiplier <= limit
                                ? $"= {FormatFrequency(SelectedBaseClock * (decimal)multiplier)}"
                                : $"Enter 1–{limit}";
    }

    private void SaveSystemOptions(Dictionary<string, string> options)
    {
        options["ITF_WORK"] = Flag(ItfWork);
        // Preserve custom speeds when saving unrelated settings.
        if (_file.SupportsFastMemoryCheck && FastMemoryCheck.IsChecked != _file.FastMemoryCheck)
            options["memckspd"] = FastMemoryCheck.IsChecked == true ? "8" : "1";
        options["FDDRIVE3"] = Flag(Drive3);
        options["FDDRIVE4"] = Flag(Drive4);
        options["comfirm_"] = Flag(ConfirmActions);
        options["dirfdlst"] = Flag(FloppyFolder);
        options["USE_BIOS"] = Flag(UseBios);
        options["BIOSIOEM"] = Flag(BiosIo);
        options["USERAM_D"] = Flag(RamD);
        if (_file.SupportsBanks)
        {
            options["Use_BMS_"] = Flag(UseBanks);
            if (UseBanks.IsChecked == true)
            {
                if (!ushort.TryParse(BankPort.Text, NumberStyles.HexNumber, CultureInfo.InvariantCulture, out var port))
                {
                    Pages.SelectedItem = SystemPage;
                    BankPort.Focus();
                    throw new InvalidDataException("Enter a hexadecimal bank port from 0000 to FFFF.");
                }
                options["BMS_Port"] = port.ToString("x4", CultureInfo.InvariantCulture);
                options["BMS_Size"] = ReadInteger(SystemPage, BankCount, "Bank count", 1, 255);
            }
        }

        int multiplier = SelectedMultiplier();
        int limit = MultiplierLimit;
        bool clockChanged = SelectedBaseClock != _file.Number("clk_base") || multiplier != _file.Number("clk_mult");
        if (clockChanged && (multiplier < 1 || multiplier > limit))
        {
            Pages.SelectedItem = SystemPage;
            CustomMultiplier.Focus();
            throw new InvalidDataException($"Enter a whole CPU multiplier from 1 to {limit}.");
        }
        options["clk_base"] = SelectedBaseClock.ToString(CultureInfo.InvariantCulture);
        options["clk_mult"] = multiplier.ToString(CultureInfo.InvariantCulture);
        options["CPUSTABF"] =
            CpuStabilizer.IsChecked == true ? _session.CatchUpLimit.ToString(CultureInfo.InvariantCulture) : "0";
        if (_file.SupportsDynamicCpu)
        {
            options["ASYNCCPU"] = Flag(DynamicCpu);
            if (CpuPriority.SelectedItem is ComboBoxItem { Tag : int priority })
                options["ASYNCLVL"] = priority.ToString(CultureInfo.InvariantCulture);
        }
        if (FpuPrecision.SelectedItem is ComboBoxItem { Tag : int mode })
            options["FPU_TYPE"] = mode.ToString(CultureInfo.InvariantCulture);
        if (TotalMemory.IsEnabled && TotalMemory.SelectedItem is ComboBoxItem { Tag : int memory })
            options["ExMemory"] = memory.ToString(CultureInfo.InvariantCulture);
        if (_file.SupportsPci)
        {
            options["USE98PCI"] = Flag(PciEnabled);
            options["P_BIOS32"] = Flag(Bios32Enabled);
        }
        if (_file.SupportsSaveStates)
            options["STATSAVE"] = Flag(ShowStateMenu);
        if (_file.SupportsResume)
            options["e_resume"] = Flag(AutoResume);
    }
}
