using Avalonia.Controls;
using Avalonia.Input;
using Avalonia.Media.Imaging;
using Avalonia.Threading;

namespace NP2.Desktop;

internal partial class PanelWindow : Window
{
    private readonly DispatcherTimer _timer = new() { Interval = TimeSpan.FromMilliseconds(33) };
    private readonly EmulatorSession _session;
    private readonly SettingsFile _settings;
    private PanelKind _kind;
    private WriteableBitmap? _image;
    private IPointer? _pointer;
    private string? _warning;

    internal PanelWindow(EmulatorSession session, MenuCommand command)
    {
        InitializeComponent();
        _session = session;
        _settings = session.Settings!;
        Modes.IsVisible = command == MenuCommand.KeyDisplay;
        if (command == MenuCommand.MemoryMap)
        {
            Title = "Memory map";
            _kind = PanelKind.Memory;
            Width = 804;
            // Walking guest page tables is more expensive than updating the keyboard lights.
            _timer.Interval = TimeSpan.FromMilliseconds(250);
        }
        else if (command == MenuCommand.SoftKeyboard)
        {
            Title = "Soft keyboard";
            _kind = PanelKind.Keyboard;
            Picture.PointerPressed += PressKey;
            Picture.PointerReleased += (_, e) => ReleaseKey(e.Pointer);
            Picture.PointerCaptureLost += (_, e) => ReleaseKey(e.Pointer);
            Deactivated += (_, _) => ReleaseKey();
        }
        else
        {
            Title = "Key display";
            _kind = _settings.Number("keydmode") == 128 ? PanelKind.Midi : PanelKind.Fm;
            Fm.IsChecked = _kind == PanelKind.Fm;
            Midi.IsChecked = _kind == PanelKind.Midi;
            Fm.IsCheckedChanged += (_, _) => SelectMode(PanelKind.Fm, Fm.IsChecked);
            Midi.IsCheckedChanged += (_, _) => SelectMode(PanelKind.Midi, Midi.IsChecked);
        }
        _timer.Tick += (_, _) => RefreshPanel();
        Opened += (_, _) =>
        {
            _timer.Start();
            RefreshPanel();
        };
        Closed += (_, _) =>
        {
            _timer.Stop();
            ReleaseKey();
            if (command == MenuCommand.KeyDisplay && _session.Settings == _settings)
                _session.StopKeyDisplay();
            Picture.Source = null;
            _image?.Dispose();
        };
    }

    private void SelectMode(PanelKind kind, bool? selected)
    {
        if (selected != true || _settings != _session.Settings)
            return;
        _kind = kind;
        try
        {
            _settings.Save(new() { ["keydmode"] = kind == PanelKind.Midi ? "128" : "0" });
            _warning = null;
        }
        catch (Exception ex)
        {
            _warning = ex.Message;
        }
        RefreshPanel();
    }

    private void RefreshPanel()
    {
        if (_session.Settings != _settings)
            return;
        if (_session.Suspended)
            ReleaseKey();
        try
        {
            if (_session.DrawPanel(_kind, ref _image) && _image != null)
            {
                Picture.Source = _image;
                Picture.Width = _image.PixelSize.Width * 2;
                Picture.Height = _image.PixelSize.Height * 2;
                Picture.InvalidateVisual();
            }
            Status.Text = _warning ?? PanelStatus();
        }
        catch (Exception ex)
        {
            _timer.Stop();
            Picture.Source = null;
            Status.Text = NativeHost.LoadError(ex) ?? ex.Message;
        }
    }

    private string PanelStatus()
    {
        if (_session.Suspended)
            return "Paused";
        if (_kind == PanelKind.Keyboard)
            return "Press and hold a key to send it to the PC-98.";
        if (_kind == PanelKind.Memory)
            return "First 16 MiB of physical memory. Each block represents a 4 KiB page.";
        if (_kind == PanelKind.Midi)
            return "MIDI output · channels 1–16";
        return _image?.PixelSize.Height <= 1 ? "No FM channels available." : "FM and PSG channels";
    }

    private void PressKey(object? sender, PointerPressedEventArgs e)
    {
        if (_pointer != null || _image == null || _session.Suspended || _settings != _session.Settings ||
            !e.GetCurrentPoint(Picture).Properties.IsLeftButtonPressed)
            return;
        var point = e.GetPosition(Picture);
        double x = point.X * _image.PixelSize.Width / Picture.Bounds.Width;
        double y = point.Y * _image.PixelSize.Height / Picture.Bounds.Height;
        if (!(x >= 0 && y >= 0 && x < _image.PixelSize.Width && y < _image.PixelSize.Height))
            return;
        _pointer = e.Pointer;
        e.Pointer.Capture(Picture);
        Canvas.SetLeft(Press, point.X - 11);
        Canvas.SetTop(Press, point.Y - 11);
        Press.IsVisible = true;
        _session.SoftKey((int)x, (int)y);
        e.Handled = true;
    }

    private void ReleaseKey(IPointer? pointer = null)
    {
        if (_pointer == null || (pointer != null && pointer != _pointer))
            return;
        var held = _pointer;
        _pointer = null;
        Press.IsVisible = false;
        if (held.Captured == Picture)
            held.Capture(null);
        if (_settings == _session.Settings)
            _session.SoftKey(-1, -1);
    }
}
