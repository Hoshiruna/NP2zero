using Avalonia.Controls;
using Avalonia.Input;
using Avalonia.Platform.Storage;
using Avalonia.Threading;

namespace NP2.Desktop;

public partial class MainWindow : Window
{
    private const string BaseTitle = "Neko Project II Zero";

    private readonly EmulatorSession _session = new();
    private readonly HashSet<Key> _pressedShortcuts = new();
    private Window? _dialog;
    private bool _modal;
    private bool _opened;
    private bool _closing;
    private bool _exiting;
    private bool _rotated;
    private bool _fullscreen;
    private WindowState _previousState;

    public MainWindow()
    {
        InitializeComponent();
        Title = BaseTitle;
        if (Design.IsDesignMode)
            return;

        _session.Changed += UpdateWindow;
        _session.Exited += EndSession;
        _session.Shortcut += HandleShortcut;
        Menus.Invoked += RunCommand;
        Menus.ActiveChanged += OnMenuChanged;
        Display.IsVisible = OperatingSystem.IsWindows();
        Display.Ready += ScheduleStart;
        Display.Destroying += _session.Stop;
        Opened += (_, _) =>
        {
            _opened = true;
            ScheduleStart();
        };
        Activated += (_, _) => RestoreFocus();
        Deactivated += (_, _) => _pressedShortcuts.Clear();
    }

    private void ScheduleStart()
    {
        // Wait for both the top-level window and Avalonia's child HWND.
        Dispatcher.UIThread.Post(
            () =>
            {
                if (!_opened || _closing || _exiting || _session.State != SessionState.Stopped)
                    return;
                if (!OperatingSystem.IsWindows() || Display.Handle != 0)
                {
                    // SDL checks the current focus when wrapping the child HWND.
                    if (IsActive)
                        Display.FocusDisplay();
                    _session.Start(null, Display.Handle);
                    RestoreFocus();
                }
            });
    }

    private void UpdateWindow()
    {
        if (_session.Settings is not {} settings)
            return;
        Title = _session.State == SessionState.Paused ? BaseTitle + " [PAUSED]" : BaseTitle;
        Menus.SetMachine(settings.IsIA32);
        Menus.UpdateChecks(_session);
        if (!OperatingSystem.IsWindows())
            return;

        if (_fullscreen != _session.Fullscreen)
        {
            _fullscreen = _session.Fullscreen;
            if (_fullscreen)
                _previousState = WindowState;
            WindowState = _fullscreen ? WindowState.FullScreen : _previousState;
        }
        bool rotated = _session.Rotation != 0;
        if (rotated != _rotated && WindowState == WindowState.Normal)
        {
            double menuHeight = Menus.Bounds.Height > 0 ? Menus.Bounds.Height : 20;
            double width = ClientSize.Width;
            Width = ClientSize.Height - menuHeight;
            Height = width + menuHeight;
            _rotated = rotated;
        }
    }

    private void RestoreFocus() => Dispatcher.UIThread.Post(FocusIfActive);

    private void FocusIfActive()
    {
        if (!_closing && !_exiting && !_modal && IsActive && !Menus.IsMenuOpen &&
            _session.State != SessionState.Stopped)
        {
            _pressedShortcuts.Clear();
            Display.FocusDisplay();
        }
    }

    private void OnMenuChanged(bool active)
    {
        if (_closing || _exiting)
            return;
        _session.SetMenu(active);
        if (!active)
            RestoreFocus();
    }

    private void HandleShortcut(DesktopShortcut keys)
    {
        if (_modal || _closing || _exiting)
            return;
        if (keys.HasFlag(DesktopShortcut.OpenMenu))
        {
            Display.FocusMenu(this);
            Menus.ToggleMenu();
        }
        if (keys.HasFlag(DesktopShortcut.Capture))
            _session.ToggleCapture();
        if (keys.HasFlag(DesktopShortcut.Fullscreen))
            _session.SetVideo(!_session.Fullscreen, _session.Rotation);
    }

    protected override void OnKeyDown(KeyEventArgs args)
    {
        base.OnKeyDown(args);
        if (args.Handled)
            return;
        var shortcut = args.Key switch { Key.F11 => DesktopShortcut.OpenMenu,
            Key.F12 => DesktopShortcut.Capture,
            Key.Enter when args.KeyModifiers == KeyModifiers.Alt => DesktopShortcut.Fullscreen,
            _ => (DesktopShortcut)0 };
        if (shortcut != 0)
        {
            args.Handled = true;
            if (_pressedShortcuts.Add(args.Key))
                HandleShortcut(shortcut);
        }
    }

    protected override void OnKeyUp(KeyEventArgs args)
    {
        _pressedShortcuts.Remove(args.Key);
        base.OnKeyUp(args);
    }

    private void RunCommand(MenuCommand command)
    {
        if (_modal || _closing || _exiting || _session.State == SessionState.Stopped)
            return;
        switch (command)
        {
        case MenuCommand.Reset:
            _session.Reset();
            break;
        case MenuCommand.Pause:
            _session.SetPaused(_session.State == SessionState.Running);
            break;
        case MenuCommand.Exit:
            Close();
            break;
        case MenuCommand.Fullscreen:
        case MenuCommand.Windowed:
            _session.SetVideo(command == MenuCommand.Fullscreen, _session.Rotation);
            break;
        case MenuCommand.Normal:
        case MenuCommand.Left:
        case MenuCommand.Right:
            _session.SetVideo(_session.Fullscreen, (int)command - (int)MenuCommand.Normal);
            break;
        case MenuCommand.NoWait:
            _session.SetPacing(!_session.NoWait, _session.Interval);
            break;
        case MenuCommand.Frame1:
        case MenuCommand.Frame2:
        case MenuCommand.Frame3:
        case MenuCommand.Frame4:
            _session.SetPacing(_session.NoWait, 1 + (int)command - (int)MenuCommand.Frame1);
            break;
        case MenuCommand.MouseCapture:
            _session.ToggleCapture();
            break;
        default:
            ShowCommandDialog(command);
            break;
        }
    }

    private async void ShowCommandDialog(MenuCommand command)
    {
        _modal = true;
        bool resume = _session.State == SessionState.Running;
        try
        {
            _session.SetPaused(true);
            if (_session.State != SessionState.Paused || _session.Settings is not {} settings)
                return;
            if (command == MenuCommand.LoadConfig)
            {
                var files = await StorageProvider.OpenFilePickerAsync(
                    new FilePickerOpenOptions { Title = "Load VM configuration",
                        AllowMultiple = false,
                        FileTypeFilter =
                            new[] { new FilePickerFileType(
                                        "Configuration files") { Patterns = new[] { "*.cfg", "*.ini" } },
                                FilePickerFileTypes.All } });
                if (files.Count == 0 || _closing || _exiting)
                    return;
                using var file = files[0];
                string path =
                    file.TryGetLocalPath() ?? throw new IOException("Select a local configuration file.");
                _session.Start(path, Display.Handle);
                if (!resume)
                    _session.SetPaused(true);
                return;
            }

            int page = command switch { MenuCommand.DisplaySettings => 1,
                MenuCommand.JoystickSettings => 2,
                _ => 0 };
            _dialog =
                command == MenuCommand.About
                    ? new NoticeWindow("About",
                          "Neko Project II\nPC-98 emulator\n\nAvalonia desktop with SDL3 video, audio and input.")
                    : new SettingsWindow(settings, page);
            await _dialog.ShowDialog(this);
        }
        catch (OperationCanceledException)
        {
            // The picker was dismissed.
        }
        catch (Exception ex)
        {
            EndSession(NativeHost.LoadError(ex) ?? ex.Message);
        }
        finally
        {
            _dialog = null;
            _modal = false;
            if (!_closing && !_exiting)
            {
                if (resume)
                    _session.SetPaused(false);
                RestoreFocus();
            }
        }
    }

    private void EndSession(string? error)
    {
        if (_closing || _exiting)
            return;
        _exiting = true;
        Dispatcher.UIThread.Post(() => CloseAfterError(error));
    }

    private async void CloseAfterError(string? error)
    {
        if (_closing)
            return;
        _dialog?.Close();
        _session.Stop();
        if (error != null)
            await new NoticeWindow("Emulator error", error).ShowDialog(this);
        Close();
    }

    protected override void OnClosing(WindowClosingEventArgs args)
    {
        base.OnClosing(args);
        if (args.Cancel)
            return;
        _closing = true;
        _session.Stop();
    }
}
