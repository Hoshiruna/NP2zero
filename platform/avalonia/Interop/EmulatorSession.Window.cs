using System.Globalization;
using Avalonia;

namespace NP2.Desktop;

// These values match the Win32 windtype setting.
internal enum DesktopWindowStyle
{
    Standard = 0,
    HideMenu = 1,
    Borderless = 2
}

internal sealed partial class EmulatorSession
{
    private bool _desktopActive;
    private bool _videoActive;
    private bool _backgroundMuted;
    private bool _backgroundPaused;
    internal bool Suspended => State == SessionState.Paused || _backgroundPaused;
    internal int FrameWidth { get; private set; }
    internal int FrameHeight { get; private set; }
    internal int WindowScale { get; private set; }
    internal int CustomWidth { get; private set; }
    internal int CustomHeight { get; private set; }
    internal DesktopWindowStyle WindowStyle { get; private set; }
    internal bool AlwaysOnTop { get; private set; }
    internal PixelPoint? WindowPosition { get; set; }

    private bool InitializeWindow(SettingsFile file)
    {
        _backgroundPaused = _backgroundMuted = false;
        WindowStyle = (DesktopWindowStyle)file.Number("windtype");
        AlwaysOnTop = file.Flag("TopMost");
        int x = file.Number("WindposX"), y = file.Number("WindposY");
        WindowPosition = file.Flag("SVWINPOS") && x != int.MinValue && y != int.MinValue ? new PixelPoint(x, y) : null;
        bool remember = file.Flag("SVSCRMUL");
        WindowScale = remember ? file.Number("SCRN_MUL") : 8;
        CustomWidth = CustomHeight = 0;
        if (OperatingSystem.IsWindows() && remember && file.Number("WinWidth") > 0 && file.Number("WinHeight") > 0)
        {
            CustomWidth = file.Number("WinWidth");
            CustomHeight = file.Number("WinHeight");
        }
        if (!OperatingSystem.IsWindows() && !Succeeded(NativeHost.SetWindowScale(WindowScale)))
            return false;
        return ReadWindow(false);
    }

    private bool ReadWindow(bool notify)
    {
        if (!Succeeded(NativeHost.GetWindow(out int width, out int height, out int focused)))
            return false;
        bool resized = FrameWidth != width || FrameHeight != height;
        FrameWidth = width;
        FrameHeight = height;
        if (!notify || _videoActive != (focused != 0))
        {
            _videoActive = focused != 0;
            if (!ApplyBackground())
                return false;
        }
        if (notify && resized)
            Changed?.Invoke();
        return true;
    }

    internal void SetDesktopActive(bool active)
    {
        _desktopActive = active;
        WhileActive(() => ApplyBackground());
    }

    private bool ApplyBackground()
    {
        // Win32 bit 0 stops emulation. Bit 1 silences playback while the guest keeps running.
        bool inactive = !_desktopActive && (OperatingSystem.IsWindows() || !_videoActive);
        int flags = inactive ? Settings!.Number("backgrnd") : 0;
        bool pause = (flags & 1) != 0;
        bool mute = (flags & 2) != 0;
        if (_backgroundMuted != mute && !Succeeded(NativeHost.MuteBackground(mute ? 1 : 0)))
            return false;
        _backgroundMuted = mute;
        if (_backgroundPaused == pause)
            return true;
        if (State == SessionState.Running && !Succeeded(NativeHost.SetPaused(pause ? 1 : 0)))
            return false;
        _backgroundPaused = pause;
        ResetCounters();
        if (_timer != null)
            UpdateTimer();
        PerformanceChanged?.Invoke();
        return true;
    }

    internal void SelectWindowScale(int eighths)
    {
        if (_inCall || State != SessionState.Paused)
            throw new InvalidOperationException("Wait for the emulator to pause before resizing.");
        if (!OperatingSystem.IsWindows() && NativeHost.SetWindowScale(eighths) != HostResult.Ok)
            throw new InvalidOperationException(NativeHost.CopyError());
        WindowScale = eighths;
        CustomWidth = CustomHeight = 0;
    }

    internal void SetCustomSize(int width, int height)
    {
        CustomWidth = width;
        CustomHeight = height;
    }

    private void AddWindowSize(Dictionary<string, string> options)
    {
        options["SCRN_MUL"] = WindowScale.ToString(CultureInfo.InvariantCulture);
        if (!OperatingSystem.IsWindows())
            return;
        options["WinWidth"] = CustomWidth.ToString(CultureInfo.InvariantCulture);
        options["WinHeight"] = CustomHeight.ToString(CultureInfo.InvariantCulture);
    }

    internal void SetWindowStyle(DesktopWindowStyle style)
    {
        // Keep the standard frame accessible even if the profile becomes read-only.
        WindowStyle = style;
        Settings!.Save(new() { ["windtype"] = ((int)style).ToString(CultureInfo.InvariantCulture) });
    }

    internal void ToggleTopmost()
    {
        AlwaysOnTop = !AlwaysOnTop;
        Settings!.Save(new() { ["TopMost"] = AlwaysOnTop ? "true" : "false" });
    }

    private void AddWindowPosition(Dictionary<string, string> options)
    {
        if (OperatingSystem.IsWindows() && WindowPosition is {} position)
        {
            options["WindposX"] = position.X.ToString(CultureInfo.InvariantCulture);
            options["WindposY"] = position.Y.ToString(CultureInfo.InvariantCulture);
        }
    }

    internal void AddWindowPreferences(Dictionary<string, string> options, bool rememberSize, bool rememberPosition)
    {
        if (rememberSize)
            AddWindowSize(options);
        if (rememberPosition)
            AddWindowPosition(options);
    }

    internal void SaveWindowPreferences()
    {
        if (Settings is not {} file)
            return;
        var options = new Dictionary<string, string>();
        AddWindowPreferences(options, file.Flag("SVSCRMUL"), file.Flag("SVWINPOS"));
        file.Save(options);
    }
}
