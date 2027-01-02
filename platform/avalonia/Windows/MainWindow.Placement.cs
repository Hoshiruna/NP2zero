using System.Runtime.InteropServices;
using Avalonia;
using Avalonia.Controls;

namespace NP2.Desktop;

public partial class MainWindow
{
    private SettingsFile? _placementProfile;
    private PixelPoint? _pendingPosition;
    private bool _snapX;
    private bool _snapY;

    private bool MenuHidden => OperatingSystem.IsWindows() && _session.WindowStyle != DesktopWindowStyle.Standard;

    private void RegisterPlacementEvents()
    {
        var screens = Screens;
        screens.Changed += OnScreensChanged;
        Closed += (_, _) => screens.Changed -= OnScreensChanged;
    }

    private void OnScreensChanged(object? sender, EventArgs args) => ScheduleResize();

    private void ToggleDesktopMenu()
    {
        Display.FocusMenu(this);
        if (!Menus.IsVisible)
        {
            Menus.IsVisible = true;
            Menus.UpdateLayout();
        }
        Menus.ToggleMenu();
    }

    private void UpdatePlacement()
    {
        if (_placementProfile != _session.Settings)
        {
            _placementProfile = _session.Settings;
            _pendingPosition = _session.WindowPosition;
            // Enter fullscreen on the saved monitor when starting in normal window state.
            if (_session.Fullscreen && WindowState == WindowState.Normal && !_fullscreen)
                RestoreWindowPosition();
            ScheduleResize();
        }

        Topmost = _session.AlwaysOnTop;
        var decorations =
            _session.WindowStyle == DesktopWindowStyle.Borderless ? WindowDecorations.None : WindowDecorations.Full;
        bool showMenu = !MenuHidden || Menus.IsMenuOpen;
        if (WindowDecorations != decorations || Menus.IsVisible != showMenu)
        {
            WindowDecorations = decorations;
            Menus.IsVisible = showMenu;
            ScheduleResize();
        }
    }

    private void CenterOnMonitor()
    {
        if (_session.Fullscreen || WindowState != WindowState.Normal ||
            Screens.ScreenFromWindow(this) is not {} monitor)
            return;
        var area = monitor.WorkingArea;
        var frame = FrameSize ?? ClientSize;
        int x = Math.Max(0, area.Width - (int)Math.Ceiling(frame.Width * monitor.Scaling)) / 2;
        int y = Math.Max(0, area.Height - (int)Math.Ceiling(frame.Height * monitor.Scaling)) / 2;
        Position = new PixelPoint(area.X + x, area.Y + y);
        _session.WindowPosition = Position;
    }

    private PixelPoint? RestoreWindowPosition()
    {
        if (_pendingPosition is not {} point)
            return null;
        // Validate before moving. Windows can report negative coordinates on secondary displays.
        var saved = Screens.All.FirstOrDefault(screen => screen.Bounds.ContainsExclusive(point));
        if ((saved ?? Screens.Primary) is not {} target)
            return null;
        var area = target.WorkingArea;
        Size frame = FrameSize ?? ClientSize;
        int horizontal = Math.Max(0, area.Width - (int)Math.Ceiling(frame.Width * target.Scaling));
        int vertical = Math.Max(0, area.Height - (int)Math.Ceiling(frame.Height * target.Scaling));
        Position = saved == null ? new PixelPoint(area.X + horizontal / 2, area.Y + vertical / 2)
                                 : new PixelPoint(Math.Clamp(point.X, area.X, area.X + horizontal),
                                                  Math.Clamp(point.Y, area.Y, area.Y + vertical));
        // The initial move selects the monitor. Apply the original point after calculating the new frame size.
        return saved == null ? null : point;
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct MoveRect
    {
        public int Left, Top, Right, Bottom;
    }

    // WM_MOVING supplies the proposed outer rectangle in desktop pixels.
    private bool HandleWindowMove(uint message, nint address)
    {
        const uint enterSizeMove = 0x0231, exitSizeMove = 0x0232, moving = 0x0216;
        if (message == enterSizeMove)
            _snapX = _snapY = false;
        if (message != moving && message != exitSizeMove)
            return false;
        if (_closing || _exiting || _fullscreen || WindowState != WindowState.Normal ||
            _session.Settings is not {} file)
            return false;
        if (message == exitSizeMove)
        {
            _session.WindowPosition = Position;
            return false;
        }
        if (address == 0 || !file.Flag("Win_Snap"))
            return false;

        var rect = Marshal.PtrToStructure<MoveRect>(address);
        var bounds = new PixelRect(rect.Left, rect.Top, rect.Right - rect.Left, rect.Bottom - rect.Top);
        if (Screens.ScreenFromBounds(bounds) is not {} screen)
            return false;
        var area = screen.WorkingArea;
        int dx = SnapOffset(area.X - rect.Left, area.Right - rect.Right, ref _snapX);
        int dy = SnapOffset(area.Y - rect.Top, area.Bottom - rect.Bottom, ref _snapY);
        if (dx == 0 && dy == 0)
            return false;
        rect.Left += dx;
        rect.Right += dx;
        rect.Top += dy;
        rect.Bottom += dy;
        Marshal.StructureToPtr(rect, address, false);
        return true;
    }

    private static int SnapOffset(int start, int end, ref bool snapped)
    {
        // Match Win32's 12-pixel pull and 16-pixel release distances.
        int offset = Math.Abs(start) <= Math.Abs(end) ? start : end;
        snapped = Math.Abs(offset) < (snapped ? 16 : 12);
        return snapped ? offset : 0;
    }
}
