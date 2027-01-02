using Avalonia;
using Avalonia.Controls;
using Avalonia.Threading;

namespace NP2.Desktop;

public partial class MainWindow
{
    private bool _fullscreen;
    private WindowState _previousState;
    private Size _displaySize;
    private bool _resizePending;

    private void RegisterWindowEvents()
    {
        Activated += (_, _) =>
        {
            _session.SetDesktopActive(true);
            RestoreFocus();
        };
        Deactivated += (_, _) =>
        {
            _pressedShortcuts.Clear();
            Dispatcher.UIThread.Post(UpdateDesktopActivity);
        };
        if (!OperatingSystem.IsWindows())
            return;

        RegisterPlacementEvents();
        ScalingChanged += (_, _) => ScheduleResize();
        Menus.SizeChanged += (_, args) =>
        {
            if (args.NewSize.Height != args.PreviousSize.Height && !MenuHidden && _session.CustomWidth == 0)
                ScheduleResize();
        };
        PropertyChanged += (_, args) =>
        {
            if (args.Property == WindowStateProperty && WindowState == WindowState.Normal)
                ScheduleResize();
        };
        Resized += (_, args) =>
        {
            if (args.Reason != WindowResizeReason.User || _fullscreen || WindowState != WindowState.Normal ||
                _session.Settings == null)
                return;
            Size client = args.ClientSize;
            int width = (int)Math.Round(client.Width);
            int height = (int)Math.Round(client.Height - MenuHeight(client.Width));
            if (width < 1 || height < 1)
                return;
            _displaySize = new Size(width, height);
            if (_session.Rotation != 0)
                (width, height) = (height, width);
            _session.SetCustomSize(width, height);
            Menus.UpdateChecks(_session);
        };
    }

    private double MenuHeight(double width)
    {
        if (MenuHidden)
            return 0;
        // The menu wraps when the window is narrow or additional drives are visible.
        Menus.Measure(new Size(width, double.PositiveInfinity));
        return Menus.DesiredSize.Height;
    }

    private Size DesiredDisplaySize()
    {
        // Presets refer to physical guest pixels. Manual sizes use desktop units.
        double scale = _session.WindowScale / (8.0 * RenderScaling);
        double width = _session.CustomWidth > 0 ? _session.CustomWidth : _session.FrameWidth * scale;
        double height = _session.CustomHeight > 0 ? _session.CustomHeight : _session.FrameHeight * scale;
        return _session.Rotation == 0 ? new Size(width, height) : new Size(height, width);
    }

    private void UpdateWindowLayout()
    {
        UpdatePlacement();
        if (_fullscreen != _session.Fullscreen)
        {
            _fullscreen = _session.Fullscreen;
            if (_fullscreen)
                _previousState = WindowState == WindowState.Maximized ? WindowState.Maximized : WindowState.Normal;
            WindowState = _fullscreen ? WindowState.FullScreen : _previousState;
        }
        if (_fullscreen)
            return;
        CanResize = _session.Settings!.Flag("thickfrm");
        if (_displaySize != DesiredDisplaySize())
            ScheduleResize();
    }

    private void ScheduleResize()
    {
        if (_resizePending)
            return;
        _resizePending = true;
        Dispatcher.UIThread.Post(ResizeDisplay, DispatcherPriority.Loaded);
    }

    private void ResizeDisplay()
    {
        _resizePending = false;
        if (_closing || _exiting || _fullscreen || WindowState != WindowState.Normal || _session.Settings == null)
            return;
        PixelPoint origin = RestoreWindowPosition() ?? Position;
        _pendingPosition = null;
        _displaySize = DesiredDisplaySize();
        double width = _displaySize.Width;
        double height = _displaySize.Height;
        if (width <= 0 || height <= 0)
            return;

        if ((Screens.ScreenFromWindow(this) ?? Screens.Primary) is {} screen)
        {
            var area = screen.WorkingArea;
            Size frame = FrameSize ?? ClientSize;
            double borderWidth = Math.Max(0, frame.Width - ClientSize.Width);
            double borderHeight = Math.Max(0, frame.Height - ClientSize.Height);
            double maxWidth = Math.Max(MinWidth, area.Width / RenderScaling - borderWidth);
            double maxHeight = Math.Max(MinHeight, area.Height / RenderScaling - borderHeight);
            double fit = Math.Min(1, maxWidth / width);
            fit = Math.Min(fit, Math.Max(1, maxHeight - MenuHeight(width * fit)) / height);
            width = Math.Max(MinWidth, width * fit);
            height = Math.Clamp(height * fit + MenuHeight(width), MinHeight, maxHeight);
            int right = area.Right - (int)Math.Ceiling((width + borderWidth) * RenderScaling);
            int bottom = area.Bottom - (int)Math.Ceiling((height + borderHeight) * RenderScaling);
            Position = new PixelPoint(Math.Clamp(origin.X, area.X, Math.Max(area.X, right)),
                                      Math.Clamp(origin.Y, area.Y, Math.Max(area.Y, bottom)));
        }
        else
            height += MenuHeight(width);
        Width = width;
        Height = height;
    }

    private async Task ChangeWindowOptionAsync(MenuCommand command, int value, SettingsFile settings)
    {
        try
        {
            if (command == MenuCommand.WindowScale)
            {
                _session.SelectWindowScale(value);
                if (OperatingSystem.IsWindows())
                {
                    WindowState = WindowState.Normal;
                    ScheduleResize();
                }
                _session.SaveWindowPreferences();
            }
            else if (command == MenuCommand.AlwaysOnTop)
                _session.ToggleTopmost();
            else if (command is MenuCommand.StandardWindow or MenuCommand.HideMenu or MenuCommand.Borderless)
                _session.SetWindowStyle(command switch { MenuCommand.HideMenu => DesktopWindowStyle.HideMenu,
                                                         MenuCommand.Borderless => DesktopWindowStyle.Borderless,
                                                         _ => DesktopWindowStyle.Standard });
            else
            {
                int mask = command == MenuCommand.RunInBackground ? 1 : 2;
                string background =
                    (settings.Number("backgrnd") ^ mask).ToString(System.Globalization.CultureInfo.InvariantCulture);
                settings.Save(new() { ["backgrnd"] = background });
                UpdateDesktopActivity();
            }
        }
        catch (Exception ex)
        {
            await ShowCommandErrorAsync("Window settings", NativeHost.LoadError(ex) ?? ex.Message);
        }
        if (!_closing && !_exiting)
            UpdateWindow();
    }
}
