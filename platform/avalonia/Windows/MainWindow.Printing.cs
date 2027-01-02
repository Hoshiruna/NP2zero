namespace NP2.Desktop;

public partial class MainWindow
{
    private async Task<bool> FinishPrintJobAsync()
    {
        try
        {
            var (data, incomplete) = _session.CopyPrintJob();
            if (data.Length == 0 && !incomplete)
            {
                await ShowCommandErrorAsync("Printer", "There is no print job to finish.");
                return true;
            }
            _dialog = new PrintWindow(data, incomplete);
            if (!await _dialog.ShowDialog<bool>(this) || _closing || _exiting)
                return false;
            _session.ClearPrintJob();
            return true;
        }
        catch (Exception ex)
        {
            await ShowCommandErrorAsync("Printer", ex.Message);
            return false;
        }
    }

    private async void FinishPrintBeforeClosing()
    {
        bool running = _session.State == SessionState.Running;
        bool finished = false;
        try
        {
            _session.SetPaused(true);
            if (!_exiting && !_closing)
                finished = await FinishPrintJobAsync();
        }
        finally
        {
            _dialog = null;
            _modal = false;
        }
        if (_closing || _exiting)
            return;
        if (running)
            _session.SetPaused(false);
        if (finished && !_closing && !_exiting)
            CloseApproved();
    }
}
