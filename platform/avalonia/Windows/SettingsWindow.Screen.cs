using System.Globalization;
using Avalonia.Controls;

namespace NP2.Desktop;

internal partial class SettingsWindow
{
    private const int CustomFrameInterval = 5;

    private void LoadScreenOptions()
    {
        Fullscreen.IsChecked = _file.Flag("Fullscreen");
        RememberSize.IsChecked = _file.Flag("SVSCRMUL");
        WindowsOptions.IsVisible = OperatingSystem.IsWindows();
        if (OperatingSystem.IsWindows())
        {
            AllowResize.IsChecked = _file.Flag("thickfrm");
            RememberPosition.IsChecked = _file.Flag("SVWINPOS");
            WindowSnap.IsChecked = _file.Flag("Win_Snap");
        }
        FiltersTab.IsVisible = _file.SupportsVideoFilters;
        if (_file.SupportsVideoFilters)
            VideoFilters.LoadProfiles(_file);
        Rotation.SelectedIndex = _file.Number("Rotation");
        WideGraphics.IsChecked = _file.Flag("GDCWOVRG");
        PegcPlane.IsVisible = _file.SupportsPegc;
        if (_file.SupportsPegc)
            PegcPlane.IsChecked = _file.Flag("USEPEGCP");
        int lcd = _file.Number("LCD_MODE");
        LcdMode.IsChecked = (lcd & 1) != 0;
        ReverseLcd.IsChecked = (lcd & 2) != 0;
        SkipLine.IsChecked = _file.Flag("skipline");
        SkipLight.Value = _file.Number("skplight");

        FrameInterval.Text = _file["SkpFrame"];
        FramePreset.SelectionChanged += (_, _) => FrameInterval.IsVisible =
            FramePreset.SelectedIndex == CustomFrameInterval;
        FramePreset.SelectedIndex = Math.Min(_file.Number("SkpFrame"), CustomFrameInterval);
        NoWait.IsChecked = _file.Flag("s_NOWAIT");
        DisplaySync.IsChecked = _file.Flag("DispSync");
        RealPalettes.IsChecked = _file.Flag("Real_Pal");
        PaletteOffset.Value = _file.Number("RPal_tim") - 32;
        var waits = ReadWaitCycles();
        SetWaitSlider(TextRamWait, waits[0]);
        SetWaitSlider(VideoRamWait, waits[2]);
        SetWaitSlider(ChargerWait, waits[4]);

        GdcModel.SelectedIndex = _file.Flag("uPD72020") ? 1 : 0;
        GraphicCharger.SelectedIndex = _file.Number("GRCG_EGC");
        Color16.IsChecked = _file.Flag("color16b");
        AcceleratorOptions.IsVisible = _file.SupportsCirrus || _file.SupportsWab;
        AnalogSwitch.IsVisible = _file.SupportsWab;
        if (_file.SupportsWab)
            AnalogSwitch.IsChecked = _file.Number("WAB_ANSW") != 0;
        CirrusOptions.IsVisible = _file.SupportsCirrus;
        if (_file.SupportsCirrus)
        {
            CirrusEnabled.IsChecked = _file.Flag("USE_CLGD");
            FakeCursor.IsChecked = _file.Flag("CLGDFCUR");
            LoadCirrusBoards(_file.Number("CLGDTYPE"));
        }
    }

    private void LoadCirrusBoards(int selected)
    {
        // IDs come from cirrus_vga_extern.h. The saved value is independent of menu order.
        void Board(int id, string label) => AddChoice(CirrusBoard, label, id, id == selected);

        Board(0x50, "PC-9821Bp / Bs / Be / Bf");
        Board(0x58, "PC-9821Xe");
        Board(0x59, "PC-9821Cb");
        Board(0x5a, "PC-9821Cf");
        Board(0x5b, "PC-9821Xe10 / Xa7e / Xb10");
        Board(0x5c, "PC-9821Cb2");
        Board(0x5d, "PC-9821Cx2");
        if (_file.SupportsPci)
            Board(0xa0, "PC-9821 PCI CL-GD5446");
        Board(0x100, "MELCO WAB-S");
        Board(0x101, "MELCO WSN-A2F");
        Board(0x102, "MELCO WSN-A4F");
        Board(0x200, "I-O DATA GA-98NBI/C");
        Board(0x201, "I-O DATA GA-98NBII");
        Board(0x202, "I-O DATA GA-98NBIV");
        Board(0x60, "PC-9801-96 (PC-9801B3-E02)");
        if (_file.SupportsPci)
        {
            Board(0xfff7, "Auto (Xe10, GA-98NBI/C, PCI)");
            Board(0xfff8, "Auto (Xe10, GA-98NBII, PCI)");
            Board(0xfff9, "Auto (Xe10, GA-98NBIV, PCI)");
            Board(0xfffa, "Auto (Xe10, WAB-S, PCI)");
            Board(0xfffc, "Auto (Xe10, WSN-A2F, PCI)");
            Board(0xfffb, "Auto (Xe10, WSN-A4F, PCI)");
        }
        Board(0xfffd, "Auto (Xe10, WAB-S)");
        Board(0xfffe, "Auto (Xe10, WSN-A2F)");
        Board(0xffff, "Auto (Xe10, WSN-A4F)");
        if (CirrusBoard.SelectedIndex < 0)
            CirrusBoard.PlaceholderText = $"Saved board (0x{selected:X4})";
    }

    private byte[] ReadWaitCycles() => Convert.FromHexString(_file["VRAMwait"].Replace(" ", ""));

    private static void SetWaitSlider(Slider slider, byte cycles)
    {
        slider.Maximum = Math.Max(slider.Maximum, cycles);
        slider.Value = cycles;
    }

    private static void UpdateWaitPair(byte[] waits, int index, Slider slider)
    {
        byte cycles = (byte)Math.Round(slider.Value);
        if (waits[index] == cycles)
            return;

        // Only edited pairs use the original dialog's one-cycle vertical blanking wait.
        waits[index] = cycles;
        waits[index + 1] = (byte)(cycles == 0 ? 0 : 1);
    }

    private void SaveScreenOptions(Dictionary<string, string> options)
    {
        string? selected = FramePreset.SelectedIndex == CustomFrameInterval
                               ? FrameInterval.Text
                               : FramePreset.SelectedIndex.ToString(CultureInfo.InvariantCulture);
        if (!byte.TryParse(selected, NumberStyles.None, CultureInfo.InvariantCulture, out byte interval))
        {
            Pages.SelectedItem = ScreenPage;
            ScreenTabs.SelectedIndex = 1;
            FrameInterval.Focus();
            throw new InvalidDataException("Frame interval must be a whole number from 0 to 255.");
        }
        if (Rotation.SelectedIndex is < 0 or > 2)
            throw new InvalidDataException("Select a screen rotation.");

        options["Fullscreen"] = Flag(Fullscreen);
        options["SVSCRMUL"] = Flag(RememberSize);
        if (OperatingSystem.IsWindows())
        {
            options["thickfrm"] = Flag(AllowResize);
            options["SVWINPOS"] = Flag(RememberPosition);
            options["Win_Snap"] = Flag(WindowSnap);
        }
        _session.AddWindowPreferences(options, RememberSize.IsChecked == true && !_file.Flag("SVSCRMUL"),
                                      RememberPosition.IsChecked == true && !_file.Flag("SVWINPOS"));
        if (_file.SupportsVideoFilters)
        {
            try
            {
                VideoFilters.ReadOptions(options);
            }
            catch (InvalidDataException)
            {
                Pages.SelectedItem = ScreenPage;
                ScreenTabs.SelectedItem = FiltersTab;
                throw;
            }
        }
        options["Rotation"] = Rotation.SelectedIndex.ToString(CultureInfo.InvariantCulture);
        options["GDCWOVRG"] = Flag(WideGraphics);
        if (_file.SupportsPegc)
            options["USEPEGCP"] = Flag(PegcPlane);
        int lcd = (LcdMode.IsChecked == true ? 1 : 0) | (ReverseLcd.IsChecked == true ? 2 : 0);
        options["LCD_MODE"] = lcd.ToString(CultureInfo.InvariantCulture);
        options["skipline"] = Flag(SkipLine);
        options["skplight"] = Math.Round(SkipLight.Value).ToString(CultureInfo.InvariantCulture);
        options["SkpFrame"] = interval.ToString(CultureInfo.InvariantCulture);
        options["s_NOWAIT"] = Flag(NoWait);
        options["DispSync"] = Flag(DisplaySync);
        options["Real_Pal"] = Flag(RealPalettes);
        options["RPal_tim"] = (Math.Round(PaletteOffset.Value) + 32).ToString(CultureInfo.InvariantCulture);
        var waits = ReadWaitCycles();
        UpdateWaitPair(waits, 0, TextRamWait);
        UpdateWaitPair(waits, 2, VideoRamWait);
        UpdateWaitPair(waits, 4, ChargerWait);
        options["VRAMwait"] = string.Join(" ", waits.Select(v => v.ToString("x2", CultureInfo.InvariantCulture)));

        options["uPD72020"] = GdcModel.SelectedIndex == 1 ? "true" : "false";
        options["GRCG_EGC"] = GraphicCharger.SelectedIndex.ToString(CultureInfo.InvariantCulture);
        options["color16b"] = Flag(Color16);
        if (_file.SupportsWab && (AnalogSwitch.IsChecked == true) != (_file.Number("WAB_ANSW") != 0))
            options["WAB_ANSW"] = AnalogSwitch.IsChecked == true ? "1" : "0";
        if (_file.SupportsCirrus)
        {
            options["USE_CLGD"] = Flag(CirrusEnabled);
            options["CLGDFCUR"] = Flag(FakeCursor);
            if (CirrusBoard.SelectedItem is ComboBoxItem { Tag : int board })
                options["CLGDTYPE"] = board.ToString(CultureInfo.InvariantCulture);
        }
    }
}
