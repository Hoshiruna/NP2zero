using System.Globalization;
using Avalonia.Threading;

namespace NP2.Desktop;

internal enum SessionState
{
    Stopped,
    Running,
    Paused
}

internal sealed partial class EmulatorSession
{
    private FrameTimer? _timer;
    private readonly Queue<Action> _pending = new();
    private bool _inCall;
    private HardDiskSlot? _changingDisc;
    private string? _fontPath;
    private string? _protectedResume;
    private ClipboardPaste? _paste;
    private ExportFile? _recording;
    internal ExportKind? Recording => _recording?.Kind;
    private bool _menuOpen;
    internal bool Pasting => _paste != null;
    internal int ShortcutMask { get; private set; }
    internal bool AllowDrop { get; private set; }
    internal bool PrinterEnabled { get; private set; }

    internal SessionState State { get; private set; }
    internal SettingsFile? Settings { get; private set; }
    internal bool Fullscreen { get; private set; }
    internal int Rotation { get; private set; }
    internal int CpuMultiplier { get; private set; }
    internal uint EmulationSpeed { get; private set; }
    internal bool NoWait { get; private set; }
    private int Interval { get; set; }
    internal bool Capture { get; private set; }
    private readonly string?[] _floppies = new string?[4];
    internal IReadOnlyList<string?> Floppies => _floppies;
    internal IReadOnlyList<HardDiskSlot> HardDisks { get; private set; } = Array.Empty<HardDiskSlot>();

    internal event Action? Changed;
    internal event Action<DesktopShortcut>? Shortcut;
    internal event Action<string>? PasteFailed;
    internal event Action<string?>? Exited;

    private void UpdateTimer()
    {
        _timer?.Dispose();
        _timer = new FrameTimer(Tick, Suspended);
    }

    private void Tick()
    {
        if (!_inCall && State != SessionState.Stopped)
            Execute(Step);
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
            InitializeTiming(file);
            Capture = false;
            ShortcutMask = Convert.ToInt32(file["shortcut"], 16);
            AllowDrop = file.Flag("DRAGDROP");
            PrinterEnabled = file.Flag("PRNCAP") && !file.Flag("jast_snd");
            if (!InitializeWindow(file))
                return;
            UpdateTimer();
            RefreshAfterReset();
        });

    internal void Stop() => Execute(CloseMachine);

    internal string? Export(ExportFile file)
    {
        if (_inCall || State != SessionState.Paused)
            return "Wait for the emulator to pause before exporting.";
        if (file.IsRecording && _recording != null)
            return "Stop the current recording first.";
        string? error = null;
        Execute(() =>
                {
                    try
                    {
                        error = file.Start();
                        if (error == null && file.IsRecording)
                        {
                            _recording = file;
                            Changed?.Invoke();
                        }
                    }
                    catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
                    {
                        error = ex.Message;
                    }
                });
        return error;
    }

    internal string? StopRecording()
    {
        if (_recording == null)
            return null;
        if (_inCall)
            return "The emulator is busy. Try stopping the recording again.";
        string? error = null;
        Execute(() =>
                {
                    error = FinishRecording();
                    Changed?.Invoke();
                });
        return error;
    }

    private string? FinishRecording()
    {
        var file = _recording;
        _recording = null;
        return file?.Stop();
    }

    internal string? SaveState(string path, bool overwrite)
    {
        if (_inCall || State != SessionState.Paused)
            return "Wait for the emulator to pause before saving.";
        string? error = null;
        Execute(() => error = SaveStates.Write(path, overwrite));
        return error;
    }

    internal (HostResult Result, string? Message) LoadState(string path, bool allowDiskChanges)
    {
        if (_inCall || State != SessionState.Paused)
            return (HostResult.Error, "Wait for the emulator to pause before loading.");
        if (HardDisks.Any(slot => slot.Pending))
            return (HostResult.Error, "Reset the emulator to apply pending hard disk changes before loading.");

        HostResult result = HostResult.Error;
        string? message = null;
        Execute(() =>
                {
                    result = NativeHost.LoadState(path, allowDiskChanges ? 1 : 0);
                    if (result is HostResult.Ok or HostResult.Error)
                        _paste = null;
                    if (result is HostResult.Error or HostResult.DiskChanged)
                        message = NativeHost.CopyError();
                    if (result is HostResult.Ok or HostResult.Error)
                        RefreshAfterReset();
                    else if (result != HostResult.DiskChanged)
                        Succeeded(result);
                });
        return (result, message);
    }

    internal void ProtectResume(string? path) => _protectedResume = path;

    internal string? SaveResume()
    {
        if (Settings is not { AutoResume : true })
            return null;
        if (_inCall)
            return "The emulator is busy.";
        SetPaused(true);
        if (State != SessionState.Paused)
            return "Could not pause the emulator.";
        string? error = null;
        Execute(() => error = WriteResume());
        return error;
    }

    private string? WriteResume()
    {
        if (Settings is not { AutoResume : true } settings)
            return null;
        try
        {
            string path = SaveStates.PathFor(settings);
            return path == _protectedResume ? null : SaveStates.Write(path, overwrite: true);
        }
        catch (IOException ex)
        {
            return ex.Message;
        }
    }

    internal void SetPaused(bool pause)
    {
        void Apply()
        {
            bool suspend = pause || _backgroundPaused;
            if (pause == (State == SessionState.Paused) || !Succeeded(NativeHost.SetPaused(suspend ? 1 : 0)))
                return;
            State = pause ? SessionState.Paused : SessionState.Running;
            ResetCounters();
            UpdateTimer();
            Changed?.Invoke();
        }
        WhileActive(Apply);
    }

    internal void Reset() => WhileActive(() =>
                                         {
                                             _paste = null;
                                             if (Succeeded(NativeHost.Reset()))
                                                 RefreshAfterReset();
                                         });

    private void RefreshAfterReset()
    {
        ResetCounters();
        if (!ReadSpeed())
            return;

        // Reset can finish a queued insertion before the next frame.
        HardDisks = HardDiskSlot.ReadAll().Select(CheckInsertion).ToArray();
        _changingDisc = HardDisks.FirstOrDefault(slot => slot.ChangingDisc);
        RefreshFloppies();
    }

    private void RefreshFloppies()
    {
        for (int drive = 0; drive < _floppies.Length; drive++)
        {
            _floppies[drive] = NativeHost.GetFloppyPath(drive);
            Settings?.RememberDisk(drive, _floppies[drive]);
        }
        Changed?.Invoke();
    }

    internal string? ChangeFont(string path)
    {
        void RememberFont(bool accepted)
        {
            if (accepted)
                _fontPath = path;
        }
        return ChangeMedia(() => NativeHost.SetFont(path), RememberFont);
    }

    internal void SaveConfiguration(string path)
    {
        if (State != SessionState.Paused || Settings == null || _inCall)
            throw new InvalidOperationException("Pause the emulator before saving its configuration.");

        var media = new Dictionary<string, string> { ["SVFDFILE"] = "true" };
        SaveTiming(Settings, media);
        AddWindowPreferences(media, Settings.Flag("SVSCRMUL"), Settings.Flag("SVWINPOS"));
        if (_fontPath != null)
            media["fontfile"] = _fontPath;
        for (int drive = 0; drive < _floppies.Length; drive++)
            if (_floppies[drive] is string image)
                media[$"FDD{drive + 1}FILE"] = image;
        foreach (var slot in HardDisks)
        {
            if (slot.Kind == HardDiskKind.Disabled)
                continue;
            string key = slot.Kind switch { HardDiskKind.CdRom => $"CD{slot.Address + 1}_FILE",
                                            HardDiskKind.Scsi => $"SCSIHDD{slot.Address - 0x20}",
                                            _ => $"HDD{slot.Address + 1}FILE" };
            media[key] = slot.Configured;
        }
        Settings.SaveAs(path, media);
        _pacingOverrides.Clear();
    }

    internal string? ChangeFloppy(int drive, string? path) => ChangeMedia(() => NativeHost.SetFloppy(drive, path),
                                                                          _ => RefreshFloppies());

    internal string? ChangeHardDisk(int drive, string? path) =>
        ChangeMedia(() => NativeHost.SetHardDisk(drive, path),
                    accepted =>
                    {
                        if (!accepted)
                            return;
                        UpdateSlot(HardDiskSlot.Read(drive, staged: true));
                    });

    internal string? ChangeCdRom(int drive, string? path) => ChangeMedia(() => NativeHost.SetCdRom(drive, path),
                                                                         accepted =>
                                                                         {
                                                                             if (accepted)
                                                                                 UpdateSlot(HardDiskSlot.Read(drive));
                                                                         });

    private HardDiskSlot CheckInsertion(HardDiskSlot slot)
    {
        // The file may have moved between validation and the delayed reopen.
        if (_changingDisc is {} previous && previous.Address == slot.Address && !slot.ChangingDisc &&
            slot.Mounted.Length == 0)
            return slot with { RejectedDisc = previous.Configured };
        return slot;
    }

    private void UpdateSlot(HardDiskSlot updated)
    {
        HardDisks = HardDisks.Select(slot => slot.Address == updated.Address ? updated : slot).ToArray();
        _changingDisc = HardDisks.FirstOrDefault(slot => slot.ChangingDisc);
        Changed?.Invoke();
    }

    private string? ChangeMedia(Func<HostResult> change, Action<bool> refresh)
    {
        Dispatcher.UIThread.VerifyAccess();
        if (_inCall || State != SessionState.Paused)
            return "The emulator is busy. Try again once it has paused.";

        string? error = null;
        Execute(() =>
                {
                    // Copy a recoverable error before the next host call clears it.
                    var result = change();
                    if (result == HostResult.Error)
                        error = NativeHost.CopyError();
                    else if (!Succeeded(result))
                        return;
                    refresh(result == HostResult.Ok);
                });
        return error;
    }

    private bool ReadSpeed()
    {
        if (!Succeeded(NativeHost.GetSpeed(out int multiplier, out uint percent)))
            return false;
        if (!Succeeded(NativeHost.GetClockStatus(out _, out _, out int dynamicCpu)))
            return false;
        DynamicCpu = dynamicCpu != 0;
        CpuMultiplier = multiplier;
        EmulationSpeed = percent;
        return true;
    }

    internal void SetMenu(bool open)
    {
        // A hardware reset in the guest can restore the CPU multiplier between menu visits.
        WhileActive(() =>
                    {
                        _menuOpen = open;
                        if (Succeeded(NativeHost.SetMenuActive(open ? 1 : 0)) && open && ReadSpeed())
                            Changed?.Invoke();
                    });
    }

    internal void SetCpuMultiplier(int multiplier)
    {
        WhileActive(() =>
                    {
                        if (Succeeded(NativeHost.SetCpuMultiplier(multiplier)) && ReadSpeed())
                            Changed?.Invoke();
                    });
    }

    internal void SetEmulationSpeed(int percent)
    {
        WhileActive(() =>
                    {
                        if (!Succeeded(NativeHost.SetEmulationSpeed(percent)))
                            return;
                        RememberPacing("CPUSPEED", percent.ToString(CultureInfo.InvariantCulture));
                        RememberPacing("s_NOWAIT", "false");
                        NoWait = false;
                        EmulationSpeed = (uint)percent;
                        Changed?.Invoke();
                    });
    }

    internal void MidiPanic() => WhileActive(() => Succeeded(NativeHost.MidiPanic()));

    internal bool HasPrintJob()
    {
        if (!PrinterEnabled || State == SessionState.Stopped)
            return false;
        if (_inCall)
            return true;
        return NativeHost.PrintJob(out _, out int overflow) > 0 || overflow != 0;
    }

    internal (byte[] Data, bool Incomplete) CopyPrintJob()
    {
        if (_inCall || State != SessionState.Paused)
            throw new InvalidOperationException("Pause the emulator before reading the print job.");
        int length = NativeHost.PrintJob(out nint buffer, out int overflow);
        if (length < 0)
            throw new InvalidOperationException(NativeHost.CopyError());
        var bytes = new byte[length];
        if (length > 0)
            System.Runtime.InteropServices.Marshal.Copy(buffer, bytes, 0, length);
        return (bytes, overflow != 0);
    }

    internal void ClearPrintJob()
    {
        if (_inCall || State != SessionState.Paused || NativeHost.ClearPrintJob() != HostResult.Ok)
            throw new InvalidOperationException("Could not clear the print buffer.");
    }

    internal void ApplyMachineSwitches()
    {
        void Apply()
        {
            if (Settings is not {} file)
                return;
            int speed = file.SupportsFastMemoryCheck ? file.Number("memckspd") : -1;
            if (Succeeded(NativeHost.SetMachineSwitches(file.Flag("btn_MODE") ? 1 : 0, file.Flag("btnRAPID") ? 1 : 0,
                                                        file.Flag("MS_RAPID") ? 1 : 0, file.Flag("ITF_WORK") ? 1 : 0,
                                                        speed)))
                Changed?.Invoke();
        }
        WhileActive(Apply);
    }

    internal void UpdateInputOptions(int shortcuts, bool allowDrop) =>
        WhileActive(() =>
                    {
                        if (!Succeeded(NativeHost.SetShortcuts(shortcuts)))
                            return;
                        ShortcutMask = shortcuts;
                        AllowDrop = allowDrop;
                        Changed?.Invoke();
                    });

    internal void SetPaste(ClipboardPaste? paste)
    {
        WhileActive(() =>
                    {
                        _paste = paste;
                        Changed?.Invoke();
                    });
    }

    internal string? SendCtrlAltDel()
    {
        return ChangeMedia(NativeHost.SendCtrlAltDel, accepted =>
                                                      {
                                                          if (accepted)
                                                              SetPaste(null);
                                                      });
    }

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

    internal void ToggleNoWait()
    {
        void Apply()
        {
            if (!Succeeded(NativeHost.SetFramePacing(NoWait ? 0 : 1, Interval)))
                return;
            NoWait = !NoWait;
            RememberPacing("s_NOWAIT", NoWait ? "true" : "false");
            Changed?.Invoke();
        }
        WhileActive(Apply);
    }

    private void Step()
    {
        var result = ShowAudioStats && !Suspended ? MeasureStep() : NativeHost.Step();
        if (result != HostResult.Wait && !Succeeded(result))
            return;
        // WAIT can follow a rendered frame. A separate SDL window can also regain focus while paused.
        if ((!Suspended || !OperatingSystem.IsWindows()) && !ReadWindow(true))
            return;
        if (!Suspended)
        {
            SampleCounters();
            if (!_menuOpen && _paste != null)
            {
                var status = _paste.Advance(CpuMultiplier);
                if (status != HostResult.Wait)
                {
                    _paste = null;
                    if (status == HostResult.Error)
                        PasteFailed?.Invoke(NativeHost.CopyError());
                    Changed?.Invoke();
                }
            }
            if (_changingDisc is {} disc)
            {
                // NULL means the guest still sees an empty tray during the swap.
                NativeHost.HardDisk(disc.Address, out _, out var mounted);
                if (mounted != 0)
                    UpdateSlot(CheckInsertion(HardDiskSlot.Read(disc.Address)));
            }
            _timer!.DelayMs = result == HostResult.Wait ? NativeHost.FrameDelayMs() : 0;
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
        string? error = result switch { HostResult.Exit => WriteResume(), HostResult.Error => NativeHost.CopyError(),
                                        _ => $"Unexpected emulator status code {(int)result}." };
        if (FinishRecording() is string recordingError)
            error = error == null ? recordingError : $"{error}\n\n{recordingError}";
        if (result == HostResult.Exit)
        {
            try
            {
                SaveWindowPreferences();
            }
            catch (Exception ex)
            {
                error = error == null ? ex.Message : $"{error}\n\n{ex.Message}";
            }
        }
        CloseMachine();
        Exited?.Invoke(error);
        return false;
    }

    private void CloseMachine()
    {
        _timer?.Dispose();
        _timer = null;
        if (State == SessionState.Stopped)
            return;
        FinishRecording();
        State = SessionState.Stopped;
        Settings = null;
        _fontPath = null;
        _protectedResume = null;
        _paste = null;
        _menuOpen = false;
        Array.Clear(_floppies);
        HardDisks = Array.Empty<HardDiskSlot>();
        _changingDisc = null;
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
                if (FinishRecording() is string recordingError)
                    error += $"\n\n{recordingError}";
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
