using Avalonia;
using Avalonia.Controls;
using Avalonia.Threading;

namespace NP2.Desktop;

public partial class MainWindow
{
    private static readonly Dictionary<MenuCommand, string> AuxiliaryKeys =
        new() { [MenuCommand.SoftKeyboard] = "skbdwind", [MenuCommand.KeyDisplay] = "keydispl",
                [MenuCommand.ToolWindow] = "toolwind", [MenuCommand.MemoryMap] = "mdbgwind" };
    private readonly Dictionary<MenuCommand, Window> _auxiliary = new();
    private SettingsFile? _auxiliaryProfile;
    private bool _restoreAuxiliary;

    private void UpdateDesktopActivity()
    {
        if (!_closing && !_exiting)
            _session.SetDesktopActive(IsActive || _auxiliary.Values.Any(window => window.IsActive));
    }

    private void UpdateAuxiliaryWindows()
    {
        if (_auxiliaryProfile != _session.Settings)
        {
            _auxiliaryProfile = _session.Settings;
            _restoreAuxiliary = true;
            foreach (var window in _auxiliary.Values.ToArray())
                window.Close();
        }
        if (_auxiliary.GetValueOrDefault(MenuCommand.ToolWindow) is ToolWindow tools)
            tools.RefreshDrives();
        CheckAuxiliaryMenus();
    }

    private void CheckAuxiliaryMenus() => Menus.CheckAuxiliaryWindows(_auxiliary.ContainsKey(MenuCommand.SoftKeyboard),
                                                                      _auxiliary.ContainsKey(MenuCommand.KeyDisplay),
                                                                      _auxiliary.ContainsKey(MenuCommand.ToolWindow),
                                                                      _auxiliary.ContainsKey(MenuCommand.MemoryMap));

    private void RestoreAuxiliaryWindows()
    {
        if (!_restoreAuxiliary || _session.Settings is not {} file)
            return;
        _restoreAuxiliary = false;
        foreach (var (command, key) in AuxiliaryKeys)
            if ((command != MenuCommand.MemoryMap || file.SupportsMemoryMap) && file.Flag(key) &&
                !_auxiliary.ContainsKey(command))
                ToggleAuxiliaryWindow(command);
    }

    private void ToggleAuxiliaryWindow(MenuCommand command)
    {
        if (_auxiliary.TryGetValue(command, out var current))
        {
            current.Close();
            return;
        }
        if (_session.Settings is not {} file || (command == MenuCommand.MemoryMap && !file.SupportsMemoryMap))
            return;
        try
        {
            Window window;
            if (command == MenuCommand.ToolWindow)
            {
                var tools = new ToolWindow(_session);
                tools.Command += RunToolCommand;
                window = tools;
            }
            else
                window = new PanelWindow(_session, command);

            bool ownerClosing = false;
            window.Closing += (_, args) => ownerClosing =
                args.CloseReason is WindowCloseReason.OwnerWindowClosing or
                    WindowCloseReason.ApplicationShutdown or WindowCloseReason.OSShutdown;
            window.Activated += (_, _) => UpdateDesktopActivity();
            window.Deactivated += (_, _) => Dispatcher.UIThread.Post(UpdateDesktopActivity);
            window.Closed += (_, _) =>
            {
                if (_auxiliary.Remove(command) && !ownerClosing && !_closing && !_exiting && file == _session.Settings)
                {
                    SaveAuxiliaryVisibility(file, command, false);
                    CheckAuxiliaryMenus();
                }
            };
            _auxiliary.Add(command, window);
            window.Show(this);
            PlaceAuxiliaryWindow(window, command, file.AuxiliaryPosition(command));
            window.PositionChanged += (_, args) =>
            {
                if (!ownerClosing && !_closing && !_exiting && file == _session.Settings &&
                    window.WindowState == WindowState.Normal && WindowState != WindowState.Minimized &&
                    Screens.All.Any(screen => screen.Bounds.ContainsExclusive(args.Point)))
                    file.RememberPosition(command, args.Point);
            };
            SaveAuxiliaryVisibility(file, command, true);
        }
        catch (Exception ex)
        {
            if (_auxiliary.Remove(command, out var failed))
                failed.Close();
            ReportAuxiliaryError(ex.Message);
        }
        CheckAuxiliaryMenus();
    }

    private void PlaceAuxiliaryWindow(Window window, MenuCommand command, PixelPoint? saved)
    {
        var monitor =
            saved is PixelPoint point ? Screens.All.FirstOrDefault(s => s.Bounds.ContainsExclusive(point)) : null;
        if ((monitor ?? Screens.ScreenFromWindow(this)) is not {} screen)
            return;
        var area = screen.WorkingArea;
        var owner = FrameSize ?? ClientSize;
        var frame = window.FrameSize ?? window.ClientSize;
        int width = (int)Math.Ceiling(frame.Width * screen.Scaling);
        int height = (int)Math.Ceiling(frame.Height * screen.Scaling);
        int x = Position.X;
        int y = Position.Y;
        if (monitor != null && saved is {} position)
        {
            x = position.X;
            y = position.Y;
        }
        else if (command == MenuCommand.SoftKeyboard)
            y += (int)(owner.Height * RenderScaling);
        else if (command == MenuCommand.ToolWindow)
            y -= height;
        else if (command == MenuCommand.MemoryMap)
            x -= width;
        else
            x += (int)(owner.Width * RenderScaling);
        window.Position = new PixelPoint(Math.Clamp(x, area.X, Math.Max(area.X, area.Right - width)),
                                         Math.Clamp(y, area.Y, Math.Max(area.Y, area.Bottom - height)));
    }

    private void SaveAuxiliaryVisibility(SettingsFile file, MenuCommand command, bool visible)
    {
        try
        {
            file.Save(new() { [AuxiliaryKeys[command]] = visible ? "true" : "false" });
        }
        catch (Exception ex)
        {
            ReportAuxiliaryError(ex.Message);
        }
    }

    private async void ReportAuxiliaryError(string error)
    {
        if (_modal || _closing || _exiting)
            return;
        _modal = true;
        try
        {
            await ShowCommandErrorAsync("Auxiliary windows", error);
        }
        finally
        {
            _dialog = null;
            _modal = false;
            RestoreFocus();
        }
    }

    private void RunToolCommand(MenuCommand command, int drive, string? recentImage)
    {
        if (_modal || _closing || _exiting || _session.State == SessionState.Stopped)
            return;
        if (recentImage != null)
            ShowCommandDialog(MenuCommand.OpenFloppy, null, drive, recentImage: recentImage);
        else
            RunCommand(command, null, drive);
    }
}
