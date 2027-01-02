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

    public MainWindow()
    {
        InitializeComponent();
        Title = BaseTitle;
        if (Design.IsDesignMode)
            return;

        _session.Changed += UpdateWindow;
        _session.PerformanceChanged += UpdateTitle;
        _session.Exited += EndSession;
        _session.Shortcut += HandleShortcut;
        Menus.Invoked += RunCommand;
        Menus.FloppySelected += (drive, image) => RunToolCommand(MenuCommand.OpenFloppy, drive, image);
        Menus.ActiveChanged += OnMenuChanged;
        RegisterDesktopInput();
        Display.IsVisible = OperatingSystem.IsWindows();
        Display.Ready += ScheduleStart;
        Display.Destroying += _session.Stop;
        Opened += (_, _) =>
        {
            _opened = true;
            ScheduleStart();
        };
        RegisterWindowEvents();
    }

    private void ScheduleStart() => Dispatcher.UIThread.Post(StartWhenReady);

    private void StartWhenReady()
    {
        // Both Opened and the child HWND can signal readiness during a configuration import.
        if (!_opened || _modal || _closing || _exiting || _session.State != SessionState.Stopped)
            return;
        if (OperatingSystem.IsWindows() && Display.Handle == 0)
            return;
        // SDL checks the current focus when wrapping the child HWND.
        if (IsActive)
            Display.FocusDisplay();
        _session.SetDesktopActive(IsActive);
        StartSession();
    }

    private void UpdateTitle()
    {
        string title = _session.Settings?.WindowTitle is { Length : > 0 } name ? name : BaseTitle;
        if (_session.Settings?.ReadOnly == true)
            title += " [Read-only]";
        if (_session.Suspended)
            title += " [PAUSED]";
        if (_session.Recording is ExportKind kind)
            title += kind == ExportKind.S98 ? " [S98]" : " [WAV]";
        string performance = _session.Performance.TrimStart();
        Title = performance.Length == 0 ? title : $"{title} - {performance}";
    }

    private void UpdateWindow()
    {
        if (_session.Settings == null)
            return;
        UpdateTitle();
        Menus.UpdateChecks(_session);
        UpdateAuxiliaryWindows();
        DragDrop.SetAllowDrop(this, _session.AllowDrop);
        if (OperatingSystem.IsWindows())
            UpdateWindowLayout();
    }

    private void RestoreFocus() => Dispatcher.UIThread.Post(FocusIfActive);

    private void FocusIfActive()
    {
        if (!_closing && !_exiting && !_modal)
            RestoreAuxiliaryWindows();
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
        {
            Menus.IsVisible = !MenuHidden;
            RestoreFocus();
        }
    }

    private void HandleShortcut(DesktopShortcut keys)
    {
        if (_modal || _closing || _exiting)
            return;
        if (keys.HasFlag(DesktopShortcut.OpenMenu))
        {
            ToggleDesktopMenu();
        }
        if (keys.HasFlag(DesktopShortcut.Capture))
            _session.ToggleCapture();
        if (keys.HasFlag(DesktopShortcut.ToggleNoWait))
            _session.ToggleNoWait();
        if (keys.HasFlag(DesktopShortcut.Fullscreen))
            _session.SetVideo(!_session.Fullscreen, _session.Rotation);
        if (keys.HasFlag(DesktopShortcut.Close))
            Dispatcher.UIThread.Post(Close);
    }

    protected override void OnKeyDown(KeyEventArgs args)
    {
        base.OnKeyDown(args);
        if (args.Handled)
            return;
        int mask = args.KeyModifiers == KeyModifiers.Alt ? _session.ShortcutMask : 0;
        var shortcut = args.Key switch { Key.F11 => DesktopShortcut.OpenMenu,
                                         Key.Enter when (mask & 1) !=
                                             0 => DesktopShortcut.Fullscreen,
                                         Key.F4 when (mask & 2) !=
                                             0 => DesktopShortcut.Close,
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

    private void RunCommand(MenuCommand command, HardDiskSlot? slot, int value)
    {
        if (_modal || _closing || _exiting || _session.State == SessionState.Stopped)
            return;
        switch (command)
        {
        case MenuCommand.SoftKeyboard:
        case MenuCommand.KeyDisplay:
        case MenuCommand.ToolWindow:
        case MenuCommand.MemoryMap:
            ToggleAuxiliaryWindow(command);
            break;
        case MenuCommand.Reset:
            if (_session.Settings?.ConfirmActions == true)
                ShowCommandDialog(command, null, 0);
            else
                _session.Reset();
            break;
        case MenuCommand.CenterWindow:
            CenterOnMonitor();
            break;
        case MenuCommand.Pause:
            _session.SetPaused(_session.State == SessionState.Running);
            break;
        case MenuCommand.Exit:
            Close();
            break;
        case MenuCommand.Fullscreen:
            _session.SetVideo(!_session.Fullscreen, _session.Rotation);
            break;
        case MenuCommand.Windowed:
            _session.SetVideo(false, _session.Rotation);
            break;
        case MenuCommand.Normal:
        case MenuCommand.Left:
        case MenuCommand.Right:
            _session.SetVideo(_session.Fullscreen, (int)command - (int)MenuCommand.Normal);
            break;
        case MenuCommand.CpuMultiplier:
            _session.SetCpuMultiplier(value);
            break;
        case MenuCommand.EmulationSpeed:
            _session.SetEmulationSpeed(value);
            break;
        case MenuCommand.NoWait:
            _session.ToggleNoWait();
            break;
        case MenuCommand.ShowClock:
        case MenuCommand.ShowFrames:
            _session.ToggleCounter(command == MenuCommand.ShowClock);
            break;
        case MenuCommand.ShowAudioStats:
            _session.ToggleAudioStats();
            break;
        case MenuCommand.MouseCapture:
            _session.ToggleCapture();
            break;
        case MenuCommand.MidiPanic:
            _session.MidiPanic();
            break;
        default:
            ShowCommandDialog(command, slot, value);
            break;
        }
    }

    private async void ShowCommandDialog(MenuCommand command, HardDiskSlot? slot, int value, FileDrop? drop = null,
                                         string? recentImage = null)
    {
        _modal = true;
        bool resume = _session.State == SessionState.Running;
        try
        {
            _session.SetPaused(true);
            if (_session.State != SessionState.Paused || _session.Settings is not {} settings)
                return;
            if (command == MenuCommand.Reset)
            {
                if (await ConfirmResetAsync())
                    _session.Reset();
                return;
            }
            if (drop != null)
            {
                await OpenDropAsync(drop);
                return;
            }
            if (command is MenuCommand.WindowScale or MenuCommand.StandardWindow or MenuCommand.HideMenu or
                    MenuCommand.Borderless or MenuCommand.AlwaysOnTop or MenuCommand.RunInBackground or
                        MenuCommand.BackgroundSound)
            {
                await ChangeWindowOptionAsync(command, value, settings);
                return;
            }
            if (command is MenuCommand.CopyText or MenuCommand.CopyPc98 or MenuCommand.CopyWab)
            {
                await CopyToClipboardAsync(command);
                return;
            }
            if (command is MenuCommand.SendCtrlAltDel or MenuCommand.Paste or MenuCommand.AltEnter or
                    MenuCommand.AltF4 or MenuCommand.AllowDrop)
            {
                await RunInputCommandAsync(command, settings);
                return;
            }
            if (command is MenuCommand.SaveBmp or MenuCommand.SaveText or MenuCommand.LogS98 or MenuCommand.RecordWav)
            {
                await ExportAsync(command);
                return;
            }
            if (command is MenuCommand.SaveState or MenuCommand.LoadState)
            {
                await UseSlotAsync(settings, command, value);
                return;
            }
            if (slot != null || command is MenuCommand.OpenFloppy or MenuCommand.EjectFloppy)
            {
                await ChangeDiskAsync(command, slot, value, recentImage);
                return;
            }
            if (command is MenuCommand.ChangeFont or MenuCommand.SaveConfig)
            {
                await ChooseVmFileAsync(command, settings);
                return;
            }
            if (command == MenuCommand.LoadConfig)
            {
                if (await PickConfigurationAsync() is string path)
                    await LoadConfigurationAsync(path, settings.ConfirmActions);
                return;
            }

            if (command == MenuCommand.Calendar)
            {
                try
                {
                    _dialog = new CalendarWindow(_session);
                    await _dialog.ShowDialog(this);
                }
                catch (InvalidOperationException ex)
                {
                    await ShowCommandErrorAsync("Calendar", ex.Message);
                }
                return;
            }
            if (command == MenuCommand.FinishPrintJob)
            {
                await FinishPrintJobAsync();
                return;
            }
            _dialog = command switch {
                MenuCommand.Help => new HelpWindow(),
                MenuCommand.About => new AboutWindow(),
                MenuCommand.NewFloppy => new NewDiskWindow(floppy: true),
                MenuCommand.NewHardDisk => new NewDiskWindow(floppy: false),
                MenuCommand.IdeOptions => new IdeOptionsWindow(settings),
                _ => new SettingsWindow(settings, _session, openScreen: command == MenuCommand.ScreenOptions)
            };
            if (_dialog is SettingsWindow options)
            {
                if (OperatingSystem.IsWindows() && WindowState == WindowState.Normal)
                    _session.WindowPosition = Position;
                if (await options.ShowDialog<bool>(this) && !_closing && !_exiting)
                {
                    _session.ApplyTimingSettings(options.ChangedKeys);
                    _session.ApplyMachineSwitches();
                }
            }
            else
                await _dialog.ShowDialog(this);
            if (!_closing && !_exiting)
                UpdateWindow();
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

    private static readonly FilePickerFileType VmConfigurations =
        new("VM configurations") { Patterns = new[] { "*.npcfg", "*.cfg" } };

    private async Task<string?> PickConfigurationAsync()
    {
        const string title = "Load VM configuration";
        try
        {
            var files = await StorageProvider.OpenFilePickerAsync(
                new FilePickerOpenOptions { Title = title, AllowMultiple = false,
                                            FileTypeFilter = new[] { VmConfigurations, FilePickerFileTypes.All } });
            if (files.Count == 0 || _closing || _exiting)
                return null;
            using var file = files[0];
            return file.TryGetLocalPath() ?? throw new IOException("Select a local configuration file.");
        }
        catch (OperationCanceledException)
        {
            return null;
        }
        catch (Exception ex)
        {
            await ShowCommandErrorAsync(title, ex.Message);
            return null;
        }
    }

    private async Task LoadConfigurationAsync(string path, bool confirmRestart = false)
    {
        if (_session.Settings is not {} settings)
            return;

        // Reject an invalid file before stopping the current machine.
        try
        {
            path = Path.GetFullPath(path);
            await settings.ValidateConfigurationAsync(path);
            if (_closing || _exiting)
                return;
            if (confirmRestart &&
                !await ConfirmAsync("Load VM configuration", $"Restart the emulator with this configuration?\n\n{path}",
                                    "Restart"))
                return;
            if (_session.HasPrintJob() && !await FinishPrintJobAsync())
                return;
            if (_closing || _exiting)
                return;
            _session.SaveWindowPreferences();
        }
        catch (Exception ex) when (ex is IOException or InvalidDataException or UnauthorizedAccessException or
                                       ArgumentException or NotSupportedException)
        {
            await ShowCommandErrorAsync("Could not load the configuration", ex.Message);
            return;
        }
        if (_session.StopRecording() is string recordingError)
        {
            await ShowCommandErrorAsync("Could not save the recording", recordingError);
            return;
        }
        if (_session.SaveResume() is string error)
        {
            await ShowCommandErrorAsync("Could not save the current session", error);
            return;
        }
        _session.Start(path, Display.Handle);
        _session.SetPaused(true);
        await RestoreResumeAsync();
    }

    private static readonly FilePickerFileType GuestFonts =
        new("Emulator fonts") { Patterns =
                                    new[] { "*.bmp", "font.rom", "pc88.fnt", "kanji1.rom", "kanji2.rom", "subsys_c.rom",
                                            "kanji.rom", "fnt0808.x1", "fnt0816.x1", "fnt1616.x1", "cgrom.dat" } };

    private async Task ChooseVmFileAsync(MenuCommand command, SettingsFile settings)
    {
        bool save = command == MenuCommand.SaveConfig;
        string title = save ? "Save VM configuration" : "Select emulator font";
        try
        {
            if (save)
            {
                string? image = _session.Floppies.FirstOrDefault(path => !string.IsNullOrEmpty(path));
                if (string.IsNullOrEmpty(image))
                    image = _session.HardDisks.FirstOrDefault(d => d.IsDisk && d.Configured.Length > 0)?.Configured;
                string name = Path.GetFileNameWithoutExtension(image ?? settings.FilePath);
                using var target = await StorageProvider.SaveFilePickerAsync(
                    new FilePickerSaveOptions { Title = title, SuggestedFileName = name + ".npcfg",
                                                DefaultExtension = "npcfg", ShowOverwritePrompt = !settings.ReadOnly,
                                                FileTypeChoices = new[] { VmConfigurations } });
                if (target == null || _closing || _exiting)
                    return;
                _session.SaveConfiguration(target.TryGetLocalPath() ??
                                           throw new IOException("Choose a local configuration file."));
                UpdateTitle();
                return;
            }

            var files = await StorageProvider.OpenFilePickerAsync(
                new FilePickerOpenOptions { Title = title, AllowMultiple = false,
                                            FileTypeFilter = new[] { GuestFonts, FilePickerFileTypes.All } });
            if (files.Count == 0 || _closing || _exiting)
                return;
            using var file = files[0];
            string path = file.TryGetLocalPath() ?? throw new IOException("Choose a local font file.");
            if (_session.ChangeFont(path) is string error)
                await ShowCommandErrorAsync(title, error);
        }
        catch (OperationCanceledException)
        {
            return;
        }
        catch (Exception ex)
        {
            await ShowCommandErrorAsync(title, NativeHost.LoadError(ex) ?? ex.Message);
        }
    }

    private static readonly FilePickerFileType FloppyImages =
        new("Floppy disk images") { Patterns = new[] { "*.d88", "*.88d", "*.d98", "*.98d", "*.fdi", "*.xdf", "*.hdm",
                                                       "*.dup", "*.2hd", "*.tfd", "*.nfd", "*.hd4", "*.hd5", "*.hd9",
                                                       "*.fdd", "*.h01", "*.hdb", "*.ddb", "*.dd6", "*.dd9", "*.dcp",
                                                       "*.dcu", "*.flp", "*.bin", "*.fim", "*.img", "*.ima" } };

    private static readonly FilePickerFileType IdeImages =
        new("IDE / SASI hard disk images") { Patterns = new[] { "*.hdi", "*.nhd", "*.thd", "*.slh", "*.vhd" } };

    private static readonly FilePickerFileType ScsiImages =
        new("SCSI hard disk images") { Patterns = new[] { "*.hdd", "*.hdn", "*.hds", "*.hdi", "*.nhd", "*.vhd" } };

    private static readonly FilePickerFileType CdImages =
        new("CD-ROM images") { Patterns = new[] { "*.iso", "*.cue", "*.ccd", "*.cdm", "*.mds", "*.nrg" } };

    private async Task ChangeDiskAsync(MenuCommand command, HardDiskSlot? slot, int floppyDrive, string? path)
    {
        int drive = slot?.Address ?? floppyDrive;
        string title = slot?.Label ?? $"FDD{drive + 1}";
        bool open = command is MenuCommand.OpenFloppy or MenuCommand.OpenHardDisk or MenuCommand.OpenCdRom;
        if (path == null && open)
        {
            var filter = slot?.Kind switch { null => FloppyImages, HardDiskKind.CdRom => CdImages,
                                             HardDiskKind.Scsi => ScsiImages,
                                             _ => IdeImages };
            try
            {
                var files = await StorageProvider.OpenFilePickerAsync(
                    new FilePickerOpenOptions { Title = $"Open disk image for {title}", AllowMultiple = false,
                                                FileTypeFilter = new[] { filter, FilePickerFileTypes.All } });
                if (files.Count == 0)
                    return;
                using var file = files[0];
                path = file.TryGetLocalPath();
                if (string.IsNullOrEmpty(path))
                    throw new IOException("Select a local disk image.");
            }
            catch (OperationCanceledException)
            {
                return;
            }
            catch (Exception ex)
            {
                await ShowCommandErrorAsync(title, ex.Message);
                return;
            }
        }

        if (_closing || _exiting)
            return;
        var error = slot?.Kind switch { null => _session.ChangeFloppy(drive, path),
                                        HardDiskKind.CdRom => _session.ChangeCdRom(drive, path),
                                        _ => _session.ChangeHardDisk(drive, path) };
        if (error != null)
            await ShowCommandErrorAsync(title, error);
    }

    private async Task ShowCommandErrorAsync(string title, string error)
    {
        if (!_closing && !_exiting)
        {
            _dialog = new NoticeWindow(title, error);
            await _dialog.ShowDialog(this);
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
        if (!_closing && !_exiting && !_skipExitSave && !_exitApproved && _session.Settings?.ConfirmActions == true)
        {
            args.Cancel = true;
            if (!_modal)
            {
                _modal = true;
                Dispatcher.UIThread.Post(ConfirmExit);
            }
            return;
        }
        if (!_closing && !_exiting && !_skipExitSave && _session.PrinterEnabled)
        {
            if (_modal)
            {
                args.Cancel = true;
                return;
            }
            if (_session.HasPrintJob())
            {
                args.Cancel = true;
                _modal = true;
                Dispatcher.UIThread.Post(FinishPrintBeforeClosing);
                return;
            }
        }
        if (!_closing && !_exiting && _session.Recording != null)
        {
            if (_modal)
            {
                args.Cancel = true;
                return;
            }
            if (_session.StopRecording() is string error)
            {
                args.Cancel = true;
                _modal = true;
                Dispatcher.UIThread.Post(() => ReportRecordingError(error));
                return;
            }
        }
        bool runningBeforeSave = _session.State == SessionState.Running;
        if (!_closing && !_exiting && !_skipExitSave && _session.Settings?.AutoResume == true)
        {
            if (_modal)
            {
                args.Cancel = true;
                return;
            }
            _modal = true;
            string? error = _session.SaveResume();
            if (error != null && !_exiting)
            {
                args.Cancel = true;
                Dispatcher.UIThread.Post(() => ConfirmExitWithoutSaving(error, runningBeforeSave));
                return;
            }
            _modal = false;
        }
        if (!_closing && !_exiting && !_skipExitSave)
        {
            try
            {
                _session.SaveWindowPreferences();
            }
            catch (Exception ex)
            {
                args.Cancel = true;
                _modal = true;
                _session.SetPaused(true);
                Dispatcher.UIThread.Post(() => ConfirmExitWithoutSaving(ex.Message, runningBeforeSave));
                return;
            }
        }
        _closing = true;
        _session.Stop();
    }
}
