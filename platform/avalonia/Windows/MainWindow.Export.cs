using Avalonia.Platform.Storage;

namespace NP2.Desktop;

public partial class MainWindow
{
    private async Task ExportAsync(MenuCommand command)
    {
        var (kind, title, label) =
            command switch { MenuCommand.SaveBmp => (ExportKind.Bmp, "Save screenshot", "Bitmap image"),
                             MenuCommand.SaveText => (ExportKind.Txt, "Save text screen", "Shift-JIS text"),
                             MenuCommand.LogS98 => (ExportKind.S98, "Start S98 log", "S98 sound chip log"),
                             MenuCommand.RecordWav => (ExportKind.Wav, "Start WAV recording", "WAV audio"),
                             _ => throw new ArgumentOutOfRangeException(nameof(command)) };

        if (_session.Recording == kind)
        {
            if (_session.StopRecording() is string error)
                await ShowCommandErrorAsync("Could not save the recording", error);
            return;
        }

        string extension = kind.ToString().ToLowerInvariant();
        var type = new FilePickerFileType(label) { Patterns = new[] { "*." + extension } };
        try
        {
            using var file = await StorageProvider.SaveFilePickerAsync(new FilePickerSaveOptions {
                Title = title, SuggestedFileName = $"NP2_{DateTime.Now:yyyyMMdd_HHmmss}.{extension}",
                DefaultExtension = extension, FileTypeChoices = new[] { type }, ShowOverwritePrompt = true
            });
            if (file == null || _closing || _exiting)
                return;
            string path = file.TryGetLocalPath() ?? throw new IOException("Choose a local file.");
            if (_session.Export(new ExportFile(kind, path)) is string error)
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

    private async void ReportRecordingError(string error)
    {
        try
        {
            await ShowCommandErrorAsync("Could not save the recording", error);
        }
        finally
        {
            _dialog = null;
            _modal = false;
            RestoreFocus();
        }
    }
}
