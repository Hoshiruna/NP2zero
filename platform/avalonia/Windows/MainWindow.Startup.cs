namespace NP2.Desktop;

public partial class MainWindow
{
    internal string[] StartupArguments { get; init; } = [];

    private sealed record StartupOptions(string? Configuration, bool Fullscreen, string[] Images);

    private static StartupOptions ParseStartup(string[] args)
    {
        string? configuration = null;
        var images = new List<string>();
        bool fullscreen = false;
        bool options = true;
        for (int i = 0; i < args.Length; i++)
        {
            string arg = args[i];
            bool profile = false;
            if (options && arg == "--")
            {
                options = false;
                continue;
            }
            // Slash switches belong to Win32. On Unix, /images and /floppies are paths.
            if (options && (arg.StartsWith('-') || (OperatingSystem.IsWindows() && arg.StartsWith('/'))))
            {
                if (arg.Length == 2 && arg[1] is 'f' or 'F')
                {
                    fullscreen = true;
                    continue;
                }
                if (arg.Length > 2 && arg[1] is 'i' or 'I')
                    arg = arg[2..];
                else if (arg is "-c" or "--config" || (arg.Length == 2 && arg[1] is 'i' or 'I'))
                {
                    if (++i == args.Length)
                        throw new InvalidDataException($"Specify a configuration file after {arg}.");
                    arg = args[i];
                }
                else
                    throw new InvalidDataException($"Unknown startup option: {arg}");
                profile = true;
            }

            // Resolve all paths before the native host changes its configuration directory.
            string path = Path.GetFullPath(arg);
            if (profile || Matches(path, VmConfigurations))
            {
                if (configuration != null)
                    throw new InvalidDataException("Specify only one VM configuration at startup.");
                configuration = path;
            }
            else
                images.Add(path);
        }
        return new StartupOptions(configuration, fullscreen, images.ToArray());
    }

    private async void StartSession()
    {
        _modal = true;
        try
        {
            var options = ParseStartup(StartupArguments);
            _session.Start(options.Configuration, Display.Handle);
            if (_session.State == SessionState.Stopped || _closing || _exiting)
                return;
            if (options.Fullscreen && !_session.Fullscreen)
                _session.SetVideo(true, _session.Rotation);
            if (_session.Settings?.AutoResume != true && options.Images.Length == 0)
                return;

            _session.SetPaused(true);
            bool restored = await RestoreResumeAsync();
            if (_closing || _exiting || _session.State != SessionState.Paused)
                return;
            // A restored machine keeps its own disks.
            if (!restored && options.Images.Length != 0)
            {
                ApplyDiskChanges(options.Images, startup: true);
                if (_session.HardDisks.Any(slot => slot.Pending))
                    _session.Reset();
            }
            if (!_closing && !_exiting)
                _session.SetPaused(false);
        }
        catch (Exception ex)
        {
            EndSession(NativeHost.LoadError(ex) ?? ex.Message);
        }
        finally
        {
            _dialog = null;
            _modal = false;
            RestoreFocus();
        }
    }
}
