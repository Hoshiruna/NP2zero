using Avalonia;
using Avalonia.Automation;
using Avalonia.Controls;
using Avalonia.Controls.Primitives;
using Avalonia.Layout;
using Avalonia.Media;
using Avalonia.Platform.Storage;

namespace NP2.Desktop;

internal partial class ToolWindow
{
    private ToolSkin? _skin;
    private Border? _skinDiskLight;

    private void BuildSkinMenu()
    {
        var menu = new MenuFlyout();
        var standard = new MenuItem { Header = "Default" };
        standard.Click += (_, _) => ApplySkin("", remember: true);
        var open = new MenuItem { Header = "Open skin..." };
        open.Click += async (_, _) => await PickSkinAsync();
        menu.Items.Add(standard);
        menu.Items.Add(open);
        if (_settings.RecentSkins.Count != 0)
            menu.Items.Add(new Separator());
        foreach (string path in _settings.RecentSkins)
        {
            var item = new MenuItem { Header = Path.GetFileName(path) };
            ToolTip.SetTip(item, path);
            item.Click += (_, _) => ApplySkin(path, remember: true);
            menu.Items.Add(item);
        }
        SkinMenu.Flyout = menu;
        ToolTip.SetTip(SkinMenu, _skin == null ? "Default" : _settings.SkinFile);
    }

    private async Task PickSkinAsync()
    {
        try
        {
            var filter = new FilePickerFileType("NP2 tool skins") { Patterns = ["*.ini", "*.txt"] };
            var files = await StorageProvider.OpenFilePickerAsync(
                new FilePickerOpenOptions { Title = "Open tool window skin", AllowMultiple = false,
                                            FileTypeFilter = [filter, FilePickerFileTypes.All] });
            if (files.Count == 0)
                return;
            using var file = files[0];
            if (IsVisible && _session.Settings == _settings)
                ApplySkin(file.TryGetLocalPath() ?? throw new IOException("Choose a local skin file."), remember: true);
        }
        catch (OperationCanceledException)
        {
        }
        catch (Exception ex)
        {
            ShowSkinError(ex.Message);
        }
    }

    private void ShowSkinError(string message)
    {
        SkinError.Text = message;
        SkinError.IsVisible = true;
    }

    private void ApplySkin(string path, bool remember)
    {
        SkinError.IsVisible = false;
        ToolSkin? next = null;
        try
        {
            if (path.Length != 0)
                next = new ToolSkin(path);
            if (remember)
                _settings.SelectSkin(path);
        }
        catch (Exception ex)
        {
            next?.Dispose();
            ShowSkinError($"Could not open the skin. {ex.Message}");
            if (remember)
                return;
            next = null;
        }

        _rows.Clear();
        Drives.Children.Clear();
        Artwork.Child = null;
        _skin?.Dispose();
        _skin = next;
        _skinDiskLight = null;
        Artwork.IsVisible = next != null;
        Reset.IsVisible = Power.IsVisible = true;
        Width = 500;
        Canvas? canvas = null;
        if (next != null)
        {
            canvas = new Canvas { Width = next.Width, Height = next.Height };
            canvas.Children.Add(new Image { Source = next.Background, Width = next.Width, Height = next.Height,
                                            Stretch = Stretch.Fill });
            _skinDiskLight = new Border();
            Place(canvas, _skinDiskLight, "HDDACC");
            var reset = new Button { Content = "Reset" };
            var power = new Button { Content = "Power" };
            reset.Click += (_, _) => Command?.Invoke(MenuCommand.Reset, 0, null);
            power.Click += (_, _) => Command?.Invoke(MenuCommand.Exit, 0, null);
            Reset.IsVisible = !Place(canvas, reset, "RESETBTN");
            Power.IsVisible = !Place(canvas, power, "POWERBTN");
            double scale = Math.Min(1, Math.Min(800.0 / next.Width, 360.0 / next.Height));
            Artwork.Width = next.Width * scale;
            Artwork.Height = next.Height * scale;
            Artwork.Child = canvas;
            Width = Math.Max(500, Artwork.Width + 20);
        }
        for (int i = 0; i < _session.Floppies.Count; i++)
            if (_session.Floppies[i] != null)
                AddDrive(i, canvas);
        Drives.IsVisible = Drives.Children.Count != 0;
        RefreshDrives();
        BuildSkinMenu();
        if (remember)
        {
            try
            {
                _settings.Save(new());
            }
            catch (Exception ex)
            {
                ShowSkinError($"Could not save the skin selection. {ex.Message}");
            }
        }
    }

    private bool Place(Canvas canvas, Control control, string key)
    {
        if (_skin == null || _skin.Find(key) is not {} slot)
            return false;
        Canvas.SetLeft(control, slot.X);
        Canvas.SetTop(control, slot.Y);
        control.MinWidth = control.MinHeight = 0;
        control.Width = slot.Width;
        control.Height = slot.Height;
        control.HorizontalAlignment = HorizontalAlignment.Left;
        if (control is Border light)
        {
            light.CornerRadius = new CornerRadius(0);
            light.Background = _skin.Idle;
        }
        if (control is TemplatedControl field)
        {
            field.FontSize = _skin.FontSize;
            if (_skin.Font != null)
                field.FontFamily = _skin.Font;
            field.Padding = new Thickness(0);
        }
        if (control is Button button)
        {
            string label = button.Content?.ToString() ?? "";
            ToolTip.SetTip(button, label);
            AutomationProperties.SetName(button, label);
            if (slot.Painted)
            {
                // Owner-drawn skins already include the button face in MAIN.
                button.Content = null;
                button.Background = Brushes.Transparent;
                button.BorderThickness = new Thickness(0);
            }
            else if (key.EndsWith("BROWSE", StringComparison.Ordinal))
                button.Content = "...";
        }
        canvas.Children.Add(control);
        return true;
    }
}
