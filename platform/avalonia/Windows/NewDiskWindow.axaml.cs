using System.Globalization;
using Avalonia.Controls;
using Avalonia.Interactivity;
using Avalonia.Platform.Storage;

namespace NP2.Desktop;

internal partial class NewDiskWindow : Window
{
    private readonly DiskFormat[] _formats;
    private CancellationTokenSource? _operation;

    internal NewDiskWindow(bool floppy)
    {
        InitializeComponent();
        Title = floppy ? "New floppy disk image" : "New hard disk image";
        _formats = floppy ? DiskFormat.Floppies : DiskFormat.HardDisks;
        HardDiskOptions.IsVisible = !floppy;
        DensityBox.ItemsSource = new[] { "2DD", "2HD (1.23 MB)", "2HD (1.44 MB)" };
        DensityBox.SelectedIndex = 1;
        FormatBox.ItemsSource = _formats.Select(f => f.Name).ToArray();
        FormatBox.SelectedIndex = 0;
        FormatBox.SelectionChanged += (_, _) => UpdateOptions();
        Expanding.IsCheckedChanged += (_, _) => UpdateOptions();
        UpdateOptions();
    }

    private void UpdateOptions()
    {
        if (FormatBox.SelectedIndex < 0)
            return;
        var format = _formats[FormatBox.SelectedIndex];
        FloppyOptions.IsVisible = format.HasLabel;
        SizeRange.Text = $"({format.MinimumMb}–{format.MaximumMb})";
        Expanding.IsVisible = format.Extension == "vhd";
        Blank.IsVisible = format.CanOmitBootCode && !(Expanding.IsVisible && Expanding.IsChecked == true);
        ErrorText.IsVisible = false;
        Hint.Text = format.Extension switch {
            "hdd" or "hdn" => "After creation, open the image from a SCSI slot under Harddisk.",
            "thd" => "After creation, open the image from an IDE or SASI slot under Harddisk.",
            "vhd" when Expanding.IsChecked == true => "The image starts empty and grows as the guest writes data.",
            _ when HardDiskOptions.IsVisible => "Open the image under Harddisk, then choose Emulate > Reset.",
            _ => "After creation, open the image from a floppy drive menu."
        };
    }

    private DiskImage ReadOptions()
    {
        var format = _formats[FormatBox.SelectedIndex];
        int size = 0;
        if (HardDiskOptions.IsVisible &&
            (!int.TryParse(Capacity.Text, NumberStyles.None, CultureInfo.InvariantCulture, out size) ||
             size < format.MinimumMb || size > format.MaximumMb))
        {
            Capacity.Focus();
            throw new InvalidDataException($"Enter a whole number from {format.MinimumMb} to {format.MaximumMb} MB.");
        }

        // D88 stores the density in the high nibble, with bit 0 for 1.44 MB.
        int density = DensityBox.SelectedIndex switch {
            0 => 0x10,
            1 => 0x20,
            _ => 0x21
        };
        string label = format.HasLabel ? DiskLabel.Text ?? "" : "";
        return new DiskImage(format, size, density, label, Blank.IsVisible && Blank.IsChecked == true,
                             Expanding.IsVisible && Expanding.IsChecked == true);
    }

    private async void OnCreate(object? sender, RoutedEventArgs args)
    {
        if (_operation != null)
            return;
        using var operation = new CancellationTokenSource();
        _operation = operation;
        ErrorText.IsVisible = false;
        bool close = false;
        try
        {
            var image = ReadOptions();
            Options.IsEnabled = CreateButton.IsEnabled = false;
            string ext = image.Format.Extension;
            var type = new FilePickerFileType(image.Format.Name) { Patterns = new[] { $"*.{ext}" } };
            using var file = await StorageProvider.SaveFilePickerAsync(
                new FilePickerSaveOptions { Title = Title, SuggestedFileName = $"newdisk.{ext}", DefaultExtension = ext,
                                            FileTypeChoices = new[] { type }, ShowOverwritePrompt = false });
            if (file == null)
                return;
            string path = file.TryGetLocalPath() ?? throw new IOException("Select a local folder.");
            Hint.Text = $"Creating {Path.GetFileName(path)}…";
            WriteProgress.Value = 0;
            WriteProgress.IsVisible = true;
            var progress = new Progress<int>(value => WriteProgress.Value = value);
            await Task.Run(() => image.Create(path, progress, operation.Token), operation.Token);
            close = true;
        }
        catch (OperationCanceledException)
        {
        }
        catch (Exception ex)
        {
            UpdateOptions();
            ErrorText.Text = NativeHost.LoadError(ex) ?? ex.Message;
            ErrorText.IsVisible = true;
        }
        finally
        {
            _operation = null;
            Options.IsEnabled = CreateButton.IsEnabled = true;
            WriteProgress.IsVisible = false;
            if (close || operation.IsCancellationRequested)
                Close();
        }
    }

    protected override void OnClosing(WindowClosingEventArgs args)
    {
        base.OnClosing(args);
        if (_operation != null)
        {
            args.Cancel = true;
            _operation.Cancel();
        }
    }

    private void OnCancel(object? sender, RoutedEventArgs args) => Close();
}
