using Avalonia.Controls;
using Avalonia.Controls.Templates;
using Avalonia.Layout;
using Avalonia.Media;
using Avalonia.Threading;

namespace NP2.Desktop;

internal partial class ToolWindow : Window
{
    private sealed record Disk(string Path);

    private static readonly FuncDataTemplate<Disk> DiskTemplate = new((disk, _) => DiskLabel(disk));

    private static TextBlock DiskLabel(Disk disk)
    {
        var label = new TextBlock { Text = Path.GetFileName(disk.Path), TextTrimming = TextTrimming.CharacterEllipsis };
        ToolTip.SetTip(label, disk.Path);
        return label;
    }

    private sealed record DriveRow(int Index, ComboBox Images, Button Eject, Border Light)
    {
        internal string? Mounted { get; set; }
    }

    private readonly EmulatorSession _session;
    private readonly SettingsFile _settings;
    private readonly List<DriveRow> _rows = new();
    private readonly DispatcherTimer _timer = new() { Interval = TimeSpan.FromMilliseconds(50) };
    private readonly long[] _activeUntil = new long[5];
    private bool _updating;
    internal event Action<MenuCommand, int, string?>? Command;

    internal ToolWindow(EmulatorSession session)
    {
        InitializeComponent();
        _session = session;
        _settings = session.Settings!;
        ApplySkin(_settings.SkinFile, remember: false);
        Pause.Click += (_, _) => Command?.Invoke(MenuCommand.Pause, 0, null);
        Reset.Click += (_, _) => Command?.Invoke(MenuCommand.Reset, 0, null);
        Power.Click += (_, _) => Command?.Invoke(MenuCommand.Exit, 0, null);
        _timer.Tick += (_, _) => UpdateActivity();
        Opened += (_, _) =>
        {
            _session.TakeActivity();
            _timer.Start();
        };
        Closed += (_, _) =>
        {
            _timer.Stop();
            _skin?.Dispose();
        };
    }

    private void AddDrive(int index, Canvas? canvas)
    {
        var light = new Border { Width = 9, Height = 9, CornerRadius = new Avalonia.CornerRadius(5) };
        var images = new ComboBox { PlaceholderText = "Empty", HorizontalAlignment = HorizontalAlignment.Stretch,
                                    ItemTemplate = DiskTemplate };
        var open = new Button { Content = "Open...", HorizontalAlignment = HorizontalAlignment.Right };
        var eject = new Button { Content = "Eject", HorizontalAlignment = HorizontalAlignment.Right };
        var row = new DriveRow(index, images, eject, light);
        _rows.Add(row);
        images.SelectionChanged += (_, _) =>
        {
            if (!_updating && images.SelectedItem is Disk disk && disk.Path != row.Mounted)
                Command?.Invoke(MenuCommand.OpenFloppy, index, disk.Path);
        };
        open.Click += (_, _) => Command?.Invoke(MenuCommand.OpenFloppy, index, null);
        eject.Click += (_, _) => Command?.Invoke(MenuCommand.EjectFloppy, index, null);
        if (canvas != null)
        {
            string prefix = $"FD{index + 1}";
            Place(canvas, light, prefix + "ACC");
            bool list = Place(canvas, images, prefix + "LIST");
            bool browse = Place(canvas, open, prefix + "BROWSE");
            bool remove = Place(canvas, eject, prefix + "EJECT");
            if (!list || !browse || !remove)
                AddDrive(index, null);
            return;
        }
        var line = new Grid { ColumnDefinitions = new ColumnDefinitions("14,43,*,76,70") };
        var label = new TextBlock { Text = $"FDD{index + 1}", VerticalAlignment = VerticalAlignment.Center };
        foreach (var control in new Control[] { light, label, images, open, eject })
        {
            Grid.SetColumn(control, line.Children.Count);
            line.Children.Add(control);
        }
        Drives.Children.Add(line);
    }

    internal void RefreshDrives()
    {
        if (_settings != _session.Settings || _updating)
            return;
        _updating = true;
        try
        {
            Pause.Content = _session.State == SessionState.Paused ? "Resume" : "Pause";
            foreach (var row in _rows)
            {
                string path = _session.Floppies[row.Index] ?? "";
                if (row.Mounted != path)
                {
                    row.Mounted = path;
                    var recent = _settings.RecentDisks(row.Index);
                    row.Images.ItemsSource = recent.Select(item => new Disk(item)).ToArray();
                    ToolTip.SetTip(row.Images, path);
                    row.Eject.IsEnabled = path.Length != 0;
                }
                row.Images.SelectedIndex = path.Length == 0 ? -1 : 0;
            }
        }
        finally
        {
            _updating = false;
        }
    }

    private void UpdateActivity()
    {
        if (_settings != _session.Settings)
            return;
        uint bits = _session.TakeActivity();
        long now = Environment.TickCount64;
        void ShowActivity(int drive, Border light)
        {
            if ((bits & (1u << drive)) != 0)
                _activeUntil[drive] = now + 150;
            bool active = now < _activeUntil[drive];
            if (light.Parent is Canvas && _skin != null)
                light.Background = active ? _skin.Active : _skin.Idle;
            else
                light.Background = active ? Brushes.ForestGreen : Brushes.LightGray;
        }
        foreach (var row in _rows)
            ShowActivity(row.Index, row.Light);
        ShowActivity(4, DiskLight);
        if (_skinDiskLight != null)
            ShowActivity(4, _skinDiskLight);
    }
}
