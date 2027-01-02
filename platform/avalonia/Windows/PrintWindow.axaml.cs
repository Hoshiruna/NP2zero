using Avalonia.Controls;
using Avalonia.Interactivity;
using Avalonia.Platform.Storage;

namespace NP2.Desktop;

internal partial class PrintWindow : Window
{
    private readonly byte[] _data;
    private bool _busy;

    internal PrintWindow(byte[] data, bool incomplete)
    {
        InitializeComponent();
        _data = data;
        JobSize.Text = $"Parallel port · {data.Length:N0} bytes";
        Incomplete.IsVisible = incomplete;
        ModeOptions.IsVisible = !incomplete;
        ModeList.SelectionChanged += (_, _) => UpdateMode();
        UpdateMode();
        QueueOptions.IsVisible = OperatingSystem.IsWindows() && !incomplete;
        Queues.SelectionChanged += (_, _) => PrintButton.IsEnabled = Queues.SelectedItem is string;
        if (QueueOptions.IsVisible)
            Opened += LoadQueues;
    }

    private PrinterMode SelectedMode => ModeList.SelectedIndex switch {
        1 => PrinterMode.Pr201,
        2 => PrinterMode.EscP,
        _ => PrinterMode.Raw
    };

    private void UpdateMode()
    {
        bool raw = SelectedMode == PrinterMode.Raw;
        PdfButton.IsEnabled = !raw;
        PrintButton.Content = raw ? "Print raw" : "Print pages";
        ModeHint.Text = raw ? "Select PR201 or ESC/P to save a PDF. Raw printing requires a compatible printer."
                            : "Match the guest's printer driver. The print area is 8 × 11 inches.";
        ErrorText.IsVisible = false;
    }

    private async void LoadQueues(object? sender, EventArgs args)
    {
        try
        {
            var names = await Task.Run(WindowsPrinter.ListQueues);
            Queues.ItemsSource = names;
            if (names.Length == 0)
                Queues.PlaceholderText = "No printers found";
        }
        catch (Exception ex)
        {
            ReportError(ex.Message);
        }
    }

    private void ReportError(string message)
    {
        ErrorText.Text = message;
        ErrorText.IsVisible = true;
    }

    private async Task FinishAsync(Func<Task<bool>> operation)
    {
        if (_busy)
            return;
        _busy = true;
        Options.IsEnabled = false;
        bool completed = false;
        try
        {
            completed = await operation();
        }
        catch (OperationCanceledException)
        {
            // Keep the job available for another destination.
        }
        catch (Exception ex)
        {
            ReportError(ex.Message);
        }
        finally
        {
            _busy = false;
            Options.IsEnabled = true;
        }
        if (completed)
            Close(true);
    }

    private async void OnPrint(object? sender, RoutedEventArgs args)
    {
        if (Queues.SelectedItem is not string name)
            return;
        PrinterMode mode = SelectedMode;
        async Task<bool> Send()
        {
            if (mode == PrinterMode.Raw)
                await Task.Run(() => WindowsPrinter.Send(name, _data));
            else
                await Task.Run(() => WindowsPagePrinter.Send(name, _data, mode));
            return true;
        }
        await FinishAsync(Send);
    }

    private async void OnDiscard(object? sender, RoutedEventArgs args)
    {
        var prompt = new NoticeWindow("Discard print job", "Discard all buffered printer data?", "Discard");
        await FinishAsync(() => prompt.ShowDialog<bool>(this));
    }

    private async void OnSave(object? sender,
                              RoutedEventArgs args) => await FinishAsync(() => SaveFileAsync(PrinterMode.Raw));

    private async void OnSavePdf(object? sender,
                                 RoutedEventArgs args) => await FinishAsync(() => SaveFileAsync(SelectedMode));

    private async Task<bool> SaveFileAsync(PrinterMode mode)
    {
        bool raw = mode == PrinterMode.Raw;
        string extension = raw ? "prn" : "pdf";
        var type =
            new FilePickerFileType(raw ? "Printer data" : "PDF document") { Patterns = new[] { "*." + extension } };
        using var file = await StorageProvider.SaveFilePickerAsync(
            new FilePickerSaveOptions { Title = raw ? "Save printer data" : "Save printed pages",
                                        SuggestedFileName = $"NP2_{DateTime.Now:yyyyMMdd_HHmmss}.{extension}",
                                        DefaultExtension = extension, FileTypeChoices = new[] { type },
                                        ShowOverwritePrompt = false });
        if (file == null)
            return false;
        string path = file.TryGetLocalPath() ?? throw new IOException("Choose a local file.");
        if (!Path.HasExtension(path))
            path = Path.ChangeExtension(path, extension);
        if (!Path.GetExtension(path).Equals("." + extension, StringComparison.OrdinalIgnoreCase))
            throw new IOException($"Choose a filename ending in .{extension}.");
        if (File.Exists(path))
            throw new IOException("Choose a new filename to keep the existing file.");
        string temp = Path.Combine(Path.GetDirectoryName(path)!, Path.GetRandomFileName());
        var stream = new FileStream(temp, FileMode.CreateNew, FileAccess.Write, FileShare.None, 65536, true);
        try
        {
            await using (stream)
            {
                if (raw)
                    await stream.WriteAsync(_data);
                else
                    await Task.Run(() => PrinterPage.SavePdf(stream, _data, mode));
            }
            File.Move(temp, path);
            return true;
        }
        catch
        {
            File.Delete(temp);
            throw;
        }
    }

    protected override void OnClosing(WindowClosingEventArgs args)
    {
        base.OnClosing(args);
        if (_busy)
            args.Cancel = true;
    }

    private void OnCancel(object? sender, RoutedEventArgs args) => Close(false);
}
