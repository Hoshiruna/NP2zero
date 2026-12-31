using Avalonia.Threading;

namespace NP2.Desktop;

internal enum SessionState
{
    Stopped,
    Running,
    Paused
}

internal sealed class EmulatorSession
{
    private readonly DispatcherTimer _timer = new(DispatcherPriority.Background);
    private readonly Queue<Action> _pending = new();
    private bool _inCall;

    internal SessionState State { get; private set; }
    internal SettingsFile? Settings { get; private set; }
    internal bool Fullscreen { get; private set; }
    internal int Rotation { get; private set; }
    internal bool NoWait { get; private set; }
    internal int Interval { get; private set; }
    internal bool Capture { get; private set; }

    internal event Action? Changed;
    internal event Action<DesktopShortcut>? Shortcut;
    internal event Action<string?>? Exited;

    internal EmulatorSession()
    {
        _timer.Tick += (_, _) =>
        {
            if (!_inCall && State != SessionState.Stopped)
                Execute(Step);
        };
    }

    internal void Start(string? path, nint child) => Execute(
        () =>
        {
            CloseMachine();
            // Keep the on-disk snapshot separate from temporary menu overrides.
            var file = new SettingsFile(path);
            var result =
                OperatingSystem.IsWindows() ? NativeHost.OpenEmbedded(path, child) : NativeHost.Open(path);
            if (!Succeeded(result))
                return;

            Settings = file;
            State = SessionState.Running;
            Fullscreen = file.Flag("Fullscreen");
            Rotation = file.Number("Rotation");
            NoWait = file.Flag("s_NOWAIT");
            Interval = file.Number("SkpFrame");
            Capture = false;
            _timer.Interval = TimeSpan.Zero;
            _timer.Start();
            Changed?.Invoke();
        });

    internal void Stop() => Execute(CloseMachine);

    internal void SetPaused(bool pause) => WhileActive(
        () =>
        {
            if (pause == (State == SessionState.Paused) || !Succeeded(NativeHost.SetPaused(pause ? 1 : 0)))
                return;
            State = pause ? SessionState.Paused : SessionState.Running;
            _timer.Interval = pause ? TimeSpan.FromMilliseconds(33) : TimeSpan.Zero;
            Changed?.Invoke();
        });

    internal void Reset() => WhileActive(() => Succeeded(NativeHost.Reset()));

    internal void SetMenu(bool open) => WhileActive(() => Succeeded(NativeHost.SetMenuActive(open ? 1 : 0)));

    internal void ToggleCapture()
    {
        WhileActive(() =>
                    {
                        if (!Succeeded(NativeHost.SetMouseCapture(Capture ? 0 : 1)))
                            return;
                        Capture = !Capture;
                        Changed?.Invoke();
                    });
    }

    internal void SetVideo(bool fullscreen, int rotation) => WhileActive(
        () =>
        {
            if (Succeeded(NativeHost.SetVideoMode(fullscreen ? 1 : 0, rotation)))
            {
                Fullscreen = fullscreen;
                Rotation = rotation;
                Changed?.Invoke();
            }
        });

    internal void SetPacing(bool noWait, int interval) => WhileActive(
        () =>
        {
            if (Succeeded(NativeHost.SetFramePacing(noWait ? 1 : 0, interval)))
            {
                NoWait = noWait;
                Interval = interval;
                Changed?.Invoke();
            }
        });

    private void Step()
    {
        var result = NativeHost.Step();
        if (result != HostResult.Wait && !Succeeded(result))
            return;

        if (State == SessionState.Running)
        {
            var delay = result == HostResult.Wait ? TimeSpan.FromMilliseconds(1) : TimeSpan.Zero;
            if (_timer.Interval != delay)
                _timer.Interval = delay;
        }

        var keys = NativeHost.TakeShortcuts();
        if (keys != 0)
            Shortcut?.Invoke(keys);
    }

    private bool Succeeded(HostResult result)
    {
        if (result == HostResult.Ok)
            return true;

        // Copy the borrowed error before closing the native session.
        string? error = result switch { HostResult.Exit => null,
            HostResult.Error => NativeHost.CopyError(),
            _ => $"Unexpected emulator status code {(int)result}." };
        CloseMachine();
        Exited?.Invoke(error);
        return false;
    }

    private void CloseMachine()
    {
        _timer.Stop();
        if (State == SessionState.Stopped)
            return;
        State = SessionState.Stopped;
        Settings = null;
        NativeHost.Close();
    }

    private void WhileActive(Action action)
    {
        Execute(() =>
                {
                    if (State != SessionState.Stopped)
                        action();
                });
    }

    private void Execute(Action operation)
    {
        Dispatcher.UIThread.VerifyAccess();
        // A native window message can reenter the UI during a host operation.
        if (_inCall)
        {
            _pending.Enqueue(operation);
            return;
        }

        _inCall = true;
        try
        {
            operation();
            while (_pending.TryDequeue(out var next))
                next();
        }
        catch (Exception ex)
        {
            string error = NativeHost.LoadError(ex) ?? ex.Message;
            try
            {
                CloseMachine();
            }
            catch (EntryPointNotFoundException)
            {
                error = "The native library does not export np2_host_close.";
            }
            Exited?.Invoke(error);
        }
        finally
        {
            _pending.Clear();
            _inCall = false;
        }
    }
}
