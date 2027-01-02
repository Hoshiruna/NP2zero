namespace NP2.Desktop;

public partial class MainWindow
{
    private bool _skipExitSave;

    private async Task<bool> ConfirmAsync(string title, string message, string action)
    {
        if (_closing || _exiting)
            return false;
        _dialog = new NoticeWindow(title, message, action);
        return await _dialog.ShowDialog<bool>(this) && !_closing && !_exiting;
    }

    private async void ConfirmExitWithoutSaving(string error, bool running)
    {
        try
        {
            if (await ConfirmAsync("Could not save the session", error + "\n\nExit without saving?", "Exit"))
            {
                _skipExitSave = true;
                Close();
            }
        }
        finally
        {
            _skipExitSave = false;
            _dialog = null;
            _modal = false;
            if (!_closing && !_exiting)
            {
                if (running)
                    _session.SetPaused(false);
                RestoreFocus();
            }
        }
    }

    private async Task UseSlotAsync(SettingsFile settings, MenuCommand command, int slot)
    {
        bool save = command == MenuCommand.SaveState;
        string title = save ? $"Save to slot {slot}" : $"Load slot {slot}";
        try
        {
            string path = SaveStates.PathFor(settings, slot);
            if (!save)
            {
                await LoadStateAsync(title, path);
                return;
            }
            bool overwrite = File.Exists(path);
            if (overwrite && !await ConfirmAsync(title, $"Replace the state in slot {slot}?", "Replace"))
                return;
            if (_session.SaveState(path, overwrite) is string error)
                await ShowCommandErrorAsync(title, error);
        }
        catch (IOException ex)
        {
            await ShowCommandErrorAsync(title, ex.Message);
        }
    }

    private async Task<bool> RestoreResumeAsync()
    {
        if (_session.Settings is not { AutoResume : true } settings || _session.State != SessionState.Paused)
            return false;
        try
        {
            string path = SaveStates.PathFor(settings);
            if (!File.Exists(path))
                return false;

            // A cancelled or failed restore must not overwrite the previous session on exit.
            _session.ProtectResume(path);
            if (await LoadStateAsync("Resume session", path, automatic: true))
            {
                _session.ProtectResume(null);
                return true;
            }
        }
        catch (IOException ex)
        {
            await ShowCommandErrorAsync("Resume session", ex.Message);
        }
        return false;
    }

    private async Task<bool> LoadStateAsync(string title, string path, bool automatic = false)
    {
        const string keepPrevious = "This session won't autosave. Use a manual slot to keep your progress.";
        var (result, message) = _session.LoadState(path, allowDiskChanges: false);
        if (result == HostResult.DiskChanged)
        {
            string warning = $"Disk images have changed or are missing:\n\n{message?.Trim()}\n\n" +
                             "Loading this state could corrupt disk data.";
            if (automatic)
                warning += "\n\nIf you cancel, the previous save stays intact. " + keepPrevious;
            if (!await ConfirmAsync(title, warning, "Load anyway"))
                return false;
            (result, message) = _session.LoadState(path, allowDiskChanges: true);
        }
        if (message != null)
            await ShowCommandErrorAsync(title, automatic ? message + "\n\n" + keepPrevious : message);
        return result == HostResult.Ok;
    }
}
