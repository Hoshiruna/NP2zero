using System.Globalization;

namespace NP2.Desktop;

internal partial class SettingsWindow
{
    private static readonly(int Multiply, int Divide, string Label)[] MouseSpeeds = {
        (3, 1, "3×"), (2, 1, "2×"), (3, 2, "1.5×"), (1, 1, "1×"), (1, 2, "1/2×"), (1, 3, "1/3×"), (1, 4, "1/4×")
    };

    private void LoadInputOptions()
    {
        KeyMode.SelectedIndex = _file.Number("KEY_MODE");
        RelayAction.IsEnabled = _file.SupportsCirrus;
        F12Action.SelectedIndex = _file.Number("F12_COPY");
        KanjiPaste.SelectedIndex = _file.Number("knjpaste");
        int locks = _file.Number("XSHIFT");
        LockShift.IsChecked = (locks & 1) != 0;
        LockCtrl.IsChecked = (locks & 2) != 0;
        LockGrph.IsChecked = (locks & 4) != 0;
        HostLayout.SelectedIndex = _file["keyboard"] == "101" ? 0 : 1;
        UseNumLock.IsChecked = _file.Flag("usenlock");
        SwapPageKeys.IsChecked = _file.Flag("xrollkey");
        SystemShortcuts.IsChecked = _file.Flag("SYSKHOOK");
        RepeatKeys.IsChecked = _file.Flag("keyrepeat_enable");
        RepeatDelay.Text = _file["keyrepeat_delay"];
        RepeatInterval.Text = _file["keyrepeat_interval"];
        RawMouse.IsVisible = OperatingSystem.IsWindows();
        if (RawMouse.IsVisible)
            RawMouse.IsChecked = _file.Flag("RAWMOUSE");

        int multiply = _file.Number("MOUSEMUL");
        int divide = _file.Number("MOUSEDIV");
        foreach (var speed in MouseSpeeds)
            MouseSpeed.Items.Add(speed.Label);
        MouseSpeed.SelectedIndex = Array.FindIndex(MouseSpeeds, s => s.Multiply * divide == s.Divide * multiply);
        if (MouseSpeed.SelectedIndex < 0)
            MouseSpeed.PlaceholderText = $"Custom ({multiply}/{divide}×)";
        LimitMouseSpeed.IsChecked = _file.Flag("SLOWMOUS");
        MouseRapid.IsChecked = _file.Flag("MS_RAPID");
        JoyReverse.IsChecked = _file.Flag("btn_MODE");
        JoyRapid.IsChecked = _file.Flag("btnRAPID");
        UncapturedInput.IsChecked = _file.Flag("MOUSE_NC");
        WheelAction.SelectedIndex = _file.Number("WHEELACT");
        ModifiedWheelAction.SelectedIndex = _file.Number("WHEELAC2");
    }

    private void SaveInputOptions(Dictionary<string, string> options)
    {
        options["KEY_MODE"] = KeyMode.SelectedIndex.ToString(CultureInfo.InvariantCulture);
        if (F12Action.SelectedIndex >= 0)
            options["F12_COPY"] = F12Action.SelectedIndex.ToString(CultureInfo.InvariantCulture);
        options["SYSKHOOK"] = Flag(SystemShortcuts);
        if (RawMouse.IsVisible)
            options["RAWMOUSE"] = Flag(RawMouse);
        options["knjpaste"] = KanjiPaste.SelectedIndex.ToString(CultureInfo.InvariantCulture);
        int locks = (_file.Number("XSHIFT") & ~7) | (LockShift.IsChecked == true ? 1 : 0) |
                    (LockCtrl.IsChecked == true ? 2 : 0) | (LockGrph.IsChecked == true ? 4 : 0);
        options["XSHIFT"] = locks.ToString(CultureInfo.InvariantCulture);
        options["keyboard"] = HostLayout.SelectedIndex == 0 ? "101" : "106";
        options["usenlock"] = Flag(UseNumLock);
        options["xrollkey"] = Flag(SwapPageKeys);
        options["keyrepeat_enable"] = Flag(RepeatKeys);
        if (RepeatKeys.IsChecked == true)
        {
            options["keyrepeat_delay"] = ReadInteger(KeyboardPage, RepeatDelay, "Delay", 0, ushort.MaxValue);
            options["keyrepeat_interval"] = ReadInteger(KeyboardPage, RepeatInterval, "Interval", 0, ushort.MaxValue);
        }

        if (MouseSpeed.SelectedIndex >= 0)
        {
            var speed = MouseSpeeds[MouseSpeed.SelectedIndex];
            if (speed.Multiply * _file.Number("MOUSEDIV") != speed.Divide * _file.Number("MOUSEMUL"))
            {
                options["MOUSEMUL"] = speed.Multiply.ToString(CultureInfo.InvariantCulture);
                options["MOUSEDIV"] = speed.Divide.ToString(CultureInfo.InvariantCulture);
            }
        }
        options["SLOWMOUS"] = Flag(LimitMouseSpeed);
        options["MS_RAPID"] = Flag(MouseRapid);
        options["btn_MODE"] = Flag(JoyReverse);
        options["btnRAPID"] = Flag(JoyRapid);
        options["MOUSE_NC"] = Flag(UncapturedInput);
        options["WHEELACT"] = WheelAction.SelectedIndex.ToString(CultureInfo.InvariantCulture);
        options["WHEELAC2"] = ModifiedWheelAction.SelectedIndex.ToString(CultureInfo.InvariantCulture);
    }
}
