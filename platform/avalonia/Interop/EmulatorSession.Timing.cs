using System.Diagnostics;
using System.Globalization;

namespace NP2.Desktop;

internal sealed partial class EmulatorSession
{
    private readonly Dictionary<string, (string Configured, string Selected)> _pacingOverrides = new();
    internal int CatchUpLimit { get; private set; }
    private int _displayMask;
    private long _sampleTime;
    private ulong _cycles;
    private uint _draws;
    private long _lastStepEnd;
    private double _peakStepMs;
    private double _peakLateMs;

    private bool Stabilize { get; set; }
    private bool DynamicCpu { get; set; }
    private int CpuPriority { get; set; }
    internal bool ShowClock => (_displayMask & 1) != 0;
    internal bool ShowFrames => (_displayMask & 2) != 0;
    internal bool ShowAudioStats { get; private set; }
    internal string Performance { get; private set; } = "";
    internal event Action? PerformanceChanged;

    private void InitializeTiming(SettingsFile file)
    {
        _pacingOverrides.Clear();
        Stabilize = file.Number("CPUSTABF") > 0;
        CatchUpLimit = Stabilize ? file.Number("CPUSTABF") : 90;
        DynamicCpu = file.SupportsDynamicCpu && file.Flag("ASYNCCPU");
        CpuPriority = file.SupportsDynamicCpu ? file.Number("ASYNCLVL") : 0;
        _displayMask = file.Number("DspClock");
        ShowAudioStats = false;
    }

    internal void ApplyTimingSettings(IReadOnlySet<string> changed)
    {
        void Apply()
        {
            if (Settings is not {} file)
                return;
            if (changed.Contains("DispSync") || changed.Contains("Real_Pal"))
            {
                int sync = file.Flag("DispSync") ? 1 : 0;
                int palettes = file.Flag("Real_Pal") ? 1 : 0;
                if (!Succeeded(NativeHost.SetDisplayTiming(sync, palettes)))
                    return;
            }
            if (changed.Contains("CPUSTABF") || changed.Contains("ASYNCCPU") || changed.Contains("ASYNCLVL"))
            {
                int limit = file.Number("CPUSTABF");
                bool dynamicCpu = file.SupportsDynamicCpu && file.Flag("ASYNCCPU");
                int priority = file.SupportsDynamicCpu ? file.Number("ASYNCLVL") : 0;
                if (!Succeeded(NativeHost.SetCpuTiming(limit, dynamicCpu ? 1 : 0, priority)))
                    return;
                Stabilize = limit > 0;
                DynamicCpu = dynamicCpu;
                CpuPriority = priority;
            }
            if (changed.Contains("s_NOWAIT") || changed.Contains("SkpFrame"))
            {
                // Changing the interval alone must not cancel a temporary No wait shortcut.
                bool noWait = changed.Contains("s_NOWAIT") ? file.Flag("s_NOWAIT") : NoWait;
                int interval = file.Number("SkpFrame");
                if (!Succeeded(NativeHost.SetFramePacing(noWait ? 1 : 0, interval)))
                    return;
                if (changed.Contains("s_NOWAIT"))
                    _pacingOverrides.Remove("s_NOWAIT");
                NoWait = noWait;
                Interval = interval;
            }
        }
        WhileActive(Apply);
    }

    internal void ToggleCounter(bool clock)
    {
        _displayMask ^= clock ? 1 : 2;
        ResetCounters();
        Changed?.Invoke();
    }

    internal void ToggleAudioStats()
    {
        ShowAudioStats = !ShowAudioStats;
        ResetCounters();
        Changed?.Invoke();
    }

    private HostResult MeasureStep()
    {
        long start = Stopwatch.GetTimestamp();
        var result = NativeHost.Step();
        long end = Stopwatch.GetTimestamp();
        _peakStepMs = Math.Max(_peakStepMs, Stopwatch.GetElapsedTime(start, end).TotalMilliseconds);
        if (_lastStepEnd != 0)
        {
            // Include UI work between calls, excluding the wait requested by the frame clock.
            double gap = Stopwatch.GetElapsedTime(_lastStepEnd, start).TotalMilliseconds;
            _peakLateMs = Math.Max(_peakLateMs, gap - _timer!.DelayMs);
        }
        _lastStepEnd = end;
        return result;
    }

    private string AudioStats()
    {
        if (NativeHost.GetAudioStatus(out int queued, out uint underruns, out uint dropped) != HostResult.Ok)
            return "  Audio unavailable";
        string buffer = queued < 0 ? "off" : $"{queued} ms";
        return $"  Audio {buffer}  underruns {underruns}  dropped {dropped}" +
               $"  step {_peakStepMs:F1} ms  late {_peakLateMs:F1} ms";
    }

    private void ResetCounters()
    {
        _sampleTime = 0;
        _lastStepEnd = 0;
        _peakStepMs = _peakLateMs = 0;
        Performance = "";
    }

    private void SampleCounters()
    {
        if ((_displayMask == 0 && !ShowAudioStats) || State != SessionState.Running)
            return;
        long now = Environment.TickCount64;
        long elapsed = now - _sampleTime;
        if (_sampleTime != 0 && elapsed < 1000)
            return;
        string rates = "";
        if (_displayMask != 0 && NativeHost.GetClockStatus(out ulong cycles, out uint draws, out _) == HostResult.Ok)
        {
            // Long stalls distort average rates but are important to audio diagnostics.
            if (_sampleTime != 0 && elapsed <= 2000)
            {
                double mhz = unchecked(cycles - _cycles) / (elapsed * 1000.0);
                double fps = unchecked(draws - _draws) * 1000.0 / elapsed;
                rates = (ShowFrames ? $"  {fps:F1} FPS" : "") + (ShowClock ? $"  {mhz:F3} MHz" : "");
            }
            _cycles = cycles;
            _draws = draws;
        }
        if (_sampleTime != 0 && (ShowAudioStats || rates.Length > 0))
        {
            Performance = (ShowAudioStats ? AudioStats() : "") + rates;
            _peakStepMs = _peakLateMs = 0;
            PerformanceChanged?.Invoke();
        }
        _sampleTime = now;
    }

    internal (bool Real, int Date, int Time, long Offset) ReadCalendar()
    {
        if (_inCall || State != SessionState.Paused)
            throw new InvalidOperationException("Pause the emulator before reading the calendar.");
        if (NativeHost.GetCalendar(out int real, out int date, out int time, out long offset) != HostResult.Ok)
            throw new InvalidOperationException(NativeHost.CopyError());
        return (real != 0, date, time, offset);
    }

    internal string? SetCalendar(bool real, DateTime value)
    {
        if (_inCall || State != SessionState.Paused)
            return "Pause the emulator before setting the calendar.";
        int date = value.Year * 10000 + value.Month * 100 + value.Day;
        int time = value.Hour * 10000 + value.Minute * 100 + value.Second;
        return NativeHost.SetCalendar(real ? 1 : 0, date, time) == HostResult.Ok ? null : NativeHost.CopyError();
    }

    private void RememberPacing(string key, string value) => _pacingOverrides[key] = (Settings![key], value);

    private void SaveTiming(SettingsFile file, Dictionary<string, string> values)
    {
        // A later edit in Configure takes precedence over the temporary menu selection.
        foreach (var (key, change) in _pacingOverrides)
            if (file[key] == change.Configured)
                values[key] = change.Selected;

        var calendar = ReadCalendar();
        values["calendar"] = calendar.Real ? "true" : "false";
        values["CAL_VOFS"] = calendar.Offset.ToString(CultureInfo.InvariantCulture);
        values["DspClock"] = _displayMask.ToString(CultureInfo.InvariantCulture);
        values["CPUSTABF"] = (Stabilize ? CatchUpLimit : 0).ToString(CultureInfo.InvariantCulture);
        if (file.SupportsDynamicCpu)
        {
            values["ASYNCCPU"] = DynamicCpu ? "true" : "false";
            values["ASYNCLVL"] = CpuPriority.ToString(CultureInfo.InvariantCulture);
        }
    }
}
