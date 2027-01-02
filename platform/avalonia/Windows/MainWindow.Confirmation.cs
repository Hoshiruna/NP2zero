namespace NP2.Desktop;

public partial class MainWindow
{
    private bool _exitApproved;

    private Task<bool> ConfirmResetAsync() => ConfirmAsync("Reset",
                                                           "Reset the PC-98? Unsaved work in the guest will be lost.",
                                                           "Reset");

    private async void ConfirmExit()
    {
        bool running = _session.State == SessionState.Running;
        bool approved;
        try
        {
            _session.SetPaused(true);
            approved = await ConfirmAsync("Exit", "Close the emulator?", "Exit");
        }
        finally
        {
            _dialog = null;
            _modal = false;
            if (running && !_closing && !_exiting)
                _session.SetPaused(false);
        }
        if (approved && !_closing && !_exiting)
            CloseApproved();
        else
            RestoreFocus();
    }

    // A canceled print or save can interrupt this close attempt. Ask again on the next one.
    private void CloseApproved()
    {
        _exitApproved = true;
        try
        {
            Close();
        }
        finally
        {
            _exitApproved = false;
        }
    }
}
