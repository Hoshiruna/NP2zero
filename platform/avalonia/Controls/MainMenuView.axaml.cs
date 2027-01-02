using Avalonia.Controls;
using Avalonia.Interactivity;

namespace NP2.Desktop;

internal enum MenuCommand
{
    Reset,
    Pause,
    Configure,
    CpuMultiplier,
    EmulationSpeed,
    NewFloppy,
    NewHardDisk,
    ChangeFont,
    LoadConfig,
    SaveConfig,
    SaveState,
    LoadState,
    OpenFloppy,
    EjectFloppy,
    OpenHardDisk,
    RemoveHardDisk,
    IdeOptions,
    OpenCdRom,
    EjectCdRom,
    Exit,
    Windowed,
    Fullscreen,
    WindowScale,
    StandardWindow,
    HideMenu,
    Borderless,
    CenterWindow,
    AlwaysOnTop,
    RunInBackground,
    BackgroundSound,
    Normal,
    Left,
    Right,
    ScreenOptions,
    NoWait,
    Calendar,
    ShowClock,
    ShowFrames,
    ShowAudioStats,
    MouseCapture,
    SendCtrlAltDel,
    CopyText,
    CopyPc98,
    CopyWab,
    Paste,
    AltEnter,
    AltF4,
    AllowDrop,
    DropFiles,
    MidiPanic,
    FinishPrintJob,
    SoftKeyboard,
    KeyDisplay,
    ToolWindow,
    MemoryMap,
    SaveBmp,
    SaveText,
    LogS98,
    RecordWav,
    Help,
    About
}

public partial class MainMenuView : UserControl
{
    private IReadOnlyList<HardDiskSlot>? _hardDisks;
    private SettingsFile? _settings;
    private readonly List<FloppyMenu> _floppyMenus = new();
    internal event Action<MenuCommand, HardDiskSlot?, int>? Invoked;
    internal event Action<bool>? ActiveChanged;
    internal bool IsMenuOpen => Bar.IsOpen;

    public MainMenuView()
    {
        InitializeComponent();
        MenuItem[] drives = [Fdd1, Fdd2, Fdd3, Fdd4];
        for (int i = 0; i < drives.Length; i++)
        {
            int drive = i;
            var open = new MenuItem { Header = "_Open..." };
            var eject = new MenuItem { Header = "_Eject" };
            open.Click += (_, args) => InvokeCommand(args, MenuCommand.OpenFloppy, value: drive);
            eject.Click += (_, args) => InvokeCommand(args, MenuCommand.EjectFloppy, value: drive);
            drives[i].Items.Add(open);
            drives[i].Items.Add(new Separator());
            drives[i].Items.Add(eject);
            _floppyMenus.Add(new FloppyMenu(drives[i], eject, path => SelectFloppy(drive, path)));
        }
        WindowOptionsMenu.IsVisible = OperatingSystem.IsWindows();
        int index = 0;
        foreach (int scale in new[] { 4, 6, 8, 10, 12, 16, 24, 32 })
            AddPreset(WindowSizeMenu, MenuCommand.WindowScale, scale,
                      FormattableString.Invariant($"{scale / 8m:0.##}×"), index++);

        for (int slot = 0; slot < SaveStates.SlotCount; slot++)
        {
            AddSlot(SaveStateMenu, MenuCommand.SaveState, slot);
            AddSlot(LoadStateMenu, MenuCommand.LoadState, slot);
        }
        Bar.Opened += (_, _) =>
        {
            ActiveChanged?.Invoke(true);
            if (_settings is not { ShowStateMenu : true } settings)
                return;
            try
            {
                UpdateSlots(settings);
                StateMenu.IsEnabled = true;
                ToolTip.SetTip(StateMenu, null);
            }
            catch (IOException ex)
            {
                StateMenu.IsEnabled = false;
                ToolTip.SetTip(StateMenu, ex.Message);
            }
        };
        Bar.Closed += (_, _) => ActiveChanged?.Invoke(false);
    }

    private void AddSlot(MenuItem menu, MenuCommand command, int slot)
    {
        var item = new MenuItem { Header = $"Slot _{slot}" };
        item.Click += (_, args) => InvokeCommand(args, command, value: slot);
        menu.Items.Add(item);
    }

    private void UpdateSlots(SettingsFile settings)
    {
        for (int slot = 0; slot < SaveStates.SlotCount; slot++)
        {
            var save = (MenuItem)SaveStateMenu.Items[slot]!;
            var load = (MenuItem)LoadStateMenu.Items[slot]!;
            string path = SaveStates.PathFor(settings, slot);
            load.IsEnabled = File.Exists(path);
            save.Header = load.Header = load.IsEnabled ? $"Slot _{slot}" : $"Slot _{slot} (empty)";
            ToolTip.SetTip(save, path);
            ToolTip.SetTip(load, path);
        }
    }

    private void LoadSpeedPresets(SettingsFile settings)
    {
        CpuSpeedMenu.Items.Clear();
        EmulationSpeedMenu.Items.Clear();
        foreach (int multiplier in settings.Multipliers)
            AddPreset(CpuSpeedMenu, MenuCommand.CpuMultiplier, multiplier, $"_x{multiplier}");
        AddPreset(CpuSpeedMenu, MenuCommand.CpuMultiplier, 0, "_Restore");
        foreach (int percent in settings.Speeds)
        {
            string label = FormattableString.Invariant($"_x{percent / 100m:0.##}");
            if (percent == 100)
                label += " (Normal)";
            AddPreset(EmulationSpeedMenu, MenuCommand.EmulationSpeed, percent, label);
        }
    }

    private void AddPreset(MenuItem menu, MenuCommand command, int value, string label, int? index = null)
    {
        var item = new MenuItem { Header = label, Tag = value };
        if (value != 0)
            item.ToggleType = MenuItemToggleType.CheckBox;
        item.Click += (_, args) => InvokeCommand(args, command, value: value);
        menu.Items.Insert(index ?? menu.Items.Count, item);
    }

    private static void CheckPreset(MenuItem menu, long value)
    {
        foreach (var item in menu.Items.OfType<MenuItem>())
            item.IsChecked = item.Tag is int preset && preset > 0 && preset == value;
    }

    internal void ToggleMenu()
    {
        if (Bar.IsOpen)
            Bar.Close();
        else
        {
            Bar.Open();
            Emulate.Focus();
            Emulate.IsSubMenuOpen = true;
        }
    }

    private void OnCommand(object? sender, RoutedEventArgs args)
    {
        if (sender is MenuItem { Tag : string name } && Enum.TryParse<MenuCommand>(name, out var command))
            InvokeCommand(args, command);
    }

    private void InvokeCommand(RoutedEventArgs args, MenuCommand command, HardDiskSlot? slot = null, int value = 0)
    {
        args.Handled = true;
        Bar.Close();
        Invoked?.Invoke(command, slot, value);
    }

    private void UpdateHardDisks(IReadOnlyList<HardDiskSlot> slots)
    {
        if (ReferenceEquals(_hardDisks, slots))
            return;
        _hardDisks = slots;
        HardDiskMenu.Items.Clear();
        HardDiskMenu.IsEnabled = slots.Count != 0;
        bool pending = slots.Any(slot => slot.Pending);
        bool failed = slots.Any(slot => slot.Failed);
        bool changing = slots.Any(slot => slot.ChangingDisc);
        HardDiskMenu.Header = failed ? "_Harddisk !" : pending ? "_Harddisk *" : "_Harddisk";
        ToolTip.SetTip(HardDiskMenu, failed    ? "A disk image could not be mounted."
                                     : pending ? "Choose Emulate > Reset to apply disk changes."
                                               : null);

        foreach (var slot in slots.Where(s => s.Kind != HardDiskKind.Scsi))
            HardDiskMenu.Items.Add(slot.IsCdRom ? CreateCdMenu(slot, changing) : CreateSlotMenu(slot));
        if (slots.Any(s => s.Kind is HardDiskKind.Ide or HardDiskKind.CdRom or HardDiskKind.Disabled))
        {
            var options = new MenuItem { Header = "_IDE option...", Tag = nameof(MenuCommand.IdeOptions) };
            options.Click += OnCommand;
            HardDiskMenu.Items.Add(options);
        }

        var scsi = slots.Where(s => s.Kind == HardDiskKind.Scsi).ToArray();
        if (scsi.Length > 0 && HardDiskMenu.Items.Count > 0)
            HardDiskMenu.Items.Add(new Separator());
        foreach (var slot in scsi)
            HardDiskMenu.Items.Add(CreateSlotMenu(slot));
    }

    private MenuItem CreateCdMenu(HardDiskSlot slot, bool changing)
    {
        string status = slot.ChangingDisc ? " (changing)" : slot.Failed ? " (not mounted)" : "";
        var menu = new MenuItem { Header = slot.Label + status };
        var open = new MenuItem { Header = "_Open...", IsEnabled = !changing };
        var eject = new MenuItem { Header = "_Eject",
                                   IsEnabled = slot.ChangingDisc || (!changing && slot.Mounted.Length != 0) };
        open.Click += (_, e) => InvokeCommand(e, MenuCommand.OpenCdRom, slot);
        eject.Click += (_, e) => InvokeCommand(e, MenuCommand.EjectCdRom, slot);
        menu.Items.Add(open);
        menu.Items.Add(new Separator());
        if (slot.ChangingDisc)
            menu.Items.Add(DiskInfo("Inserting", slot.Configured));
        else if (slot.Failed)
            menu.Items.Add(DiskInfo("Cannot mount", slot.RejectedDisc ?? slot.Configured));
        else if (slot.Mounted.Length > 0)
            menu.Items.Add(DiskInfo("Inserted", slot.Mounted));
        menu.Items.Add(eject);
        return menu;
    }

    private MenuItem CreateSlotMenu(HardDiskSlot slot)
    {
        string status = slot.Pending ? " (reset required)" : slot.Failed ? " (not mounted)" : "";
        var menu = new MenuItem { Header = slot.Label + status, IsEnabled = slot.IsDisk };
        if (!slot.IsDisk)
            return menu;

        var open = new MenuItem { Header = "_Open..." };
        var remove = new MenuItem { Header = "_Remove", IsEnabled = slot.Configured.Length > 0 };
        open.Click += (_, e) => InvokeCommand(e, MenuCommand.OpenHardDisk, slot);
        remove.Click += (_, e) => InvokeCommand(e, MenuCommand.RemoveHardDisk, slot);
        menu.Items.Add(open);
        menu.Items.Add(new Separator());
        if (slot.Mounted.Length > 0)
            menu.Items.Add(DiskInfo("Mounted", slot.Mounted));
        if (slot.Pending)
            menu.Items.Add(DiskInfo("After reset", slot.Configured));
        else if (slot.Failed)
            menu.Items.Add(DiskInfo("Cannot mount", slot.Configured));
        menu.Items.Add(remove);
        return menu;
    }

    private static MenuItem DiskInfo(string label, string path)
    {
        string name = path.Length == 0 ? "empty" : Path.GetFileName(path).Replace("_", "__");
        var item = new MenuItem { Header = $"{label}  {name}", IsEnabled = false };
        ToolTip.SetTip(item, path);
        return item;
    }

    internal void CheckAuxiliaryWindows(bool keyboard, bool notes, bool tools, bool memory)
    {
        KeyboardItem.IsChecked = keyboard;
        KeyDisplayItem.IsChecked = notes;
        ToolItem.IsChecked = tools;
        MemoryMapItem.IsVisible = _settings?.SupportsMemoryMap == true;
        MemoryMapItem.IsChecked = memory;
    }

    internal void UpdateChecks(EmulatorSession session)
    {
        if (session.Settings is {} profile && profile != _settings)
            LoadSpeedPresets(profile);
        _settings = session.Settings;
        StateMenu.IsVisible = _settings?.ShowStateMenu == true;
        UpdateHardDisks(session.HardDisks);
        for (int i = 0; i < _floppyMenus.Count; i++)
            _floppyMenus[i].Update(_settings, session.Floppies[i]);
        CheckPreset(CpuSpeedMenu, session.CpuMultiplier);
        CheckPreset(EmulationSpeedMenu, session.NoWait ? 0 : session.EmulationSpeed);
        foreach (var item in WindowSizeMenu.Items.OfType<MenuItem>())
        {
            if (item.Tag is not int scale)
                continue;
            item.IsEnabled = !session.Fullscreen;
            item.IsChecked = !session.Fullscreen && session.CustomWidth == 0 && scale == session.WindowScale;
        }
        StandardItem.IsChecked = session.WindowStyle == DesktopWindowStyle.Standard;
        HideMenuItem.IsChecked = session.WindowStyle == DesktopWindowStyle.HideMenu;
        BorderlessItem.IsChecked = session.WindowStyle == DesktopWindowStyle.Borderless;
        CenterItem.IsEnabled = !session.Fullscreen;
        TopmostItem.IsChecked = session.AlwaysOnTop;
        int background = _settings?.Number("backgrnd") ?? 0;
        BackgroundItem.IsChecked = BackgroundSoundItem.IsEnabled = (background & 1) == 0;
        BackgroundSoundItem.IsChecked = (background & 2) == 0;
        PauseItem.IsChecked = session.State == SessionState.Paused;
        WindowedItem.IsChecked = !session.Fullscreen;
        FullscreenItem.IsChecked = session.Fullscreen;
        NormalItem.IsChecked = session.Rotation == 0;
        LeftItem.IsChecked = session.Rotation == 1;
        RightItem.IsChecked = session.Rotation == 2;
        NoWaitItem.IsChecked = session.NoWait;
        ClockItem.IsChecked = session.ShowClock;
        FramesItem.IsChecked = session.ShowFrames;
        AudioStatsItem.IsChecked = session.ShowAudioStats;
        MouseCaptureItem.IsChecked = session.Capture;
        PrintItem.IsEnabled = session.PrinterEnabled;
        CopyWabItem.IsEnabled = _settings?.SupportsWab == true;
        PasteItem.Header = session.Pasting ? "Stop _Pasting" : "Paste _Clipboard Text";
        AltEnterItem.IsChecked = (session.ShortcutMask & 1) != 0;
        AltF4Item.IsChecked = (session.ShortcutMask & 2) != 0;
        DropItem.IsChecked = session.AllowDrop;
        S98Item.IsEnabled = session.Recording != ExportKind.Wav;
        WavItem.IsEnabled = session.Recording != ExportKind.S98;
        S98Item.Header = session.Recording == ExportKind.S98 ? "Stop _S98 log" : "Start _S98 log...";
        WavItem.Header = session.Recording == ExportKind.Wav ? "Stop _WAV recording" : "Start _WAV recording...";
    }
}
