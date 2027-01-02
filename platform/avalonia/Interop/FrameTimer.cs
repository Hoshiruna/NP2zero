using System.Runtime.InteropServices;
using Avalonia.Threading;
using Microsoft.Win32.SafeHandles;

namespace NP2.Desktop;

internal sealed partial class FrameTimer : IDisposable
{
    private readonly Timer _timer;
    private readonly FrameWaitHandle? _deadline;
    private readonly RegisteredWaitHandle? _registration;
    private readonly Action _tick;
    private readonly DispatcherPriority _wakePriority;
    private readonly bool _periodRequested;
    private bool _disposed;

    internal int DelayMs { get; set; }

    internal FrameTimer(Action tick, bool suspended)
    {
        _tick = tick;
        _wakePriority = suspended ? DispatcherPriority.Background : DispatcherPriority.Input;
        _timer = new Timer(PostTick);
        if (!suspended && OperatingSystem.IsWindows())
        {
            _deadline = FrameWaitHandle.TryCreate();
            if (_deadline != null)
                _registration = ThreadPool.RegisterWaitForSingleObject(_deadline, (_, _) => PostTick(null), null,
                                                                       Timeout.Infinite, false);
            else
                _periodRequested = BeginPeriod(1) == 0;
        }
        DelayMs = suspended ? 33 : 0;
        Schedule();
    }

    private void Schedule()
    {
        // Unthrottled frames must still yield to input and window updates.
        if (DelayMs == 0)
            Dispatcher.UIThread.Post(Tick, DispatcherPriority.Background);
        else if (_deadline?.Arm(DelayMs) != true)
            _timer.Change(DelayMs, Timeout.Infinite);
    }

    private void PostTick(object? state) => Dispatcher.UIThread.Post(Tick, _wakePriority);

    private void Tick()
    {
        // A queued callback can outlive a pause, restart or close.
        if (_disposed)
            return;
        _tick();
        if (!_disposed)
            Schedule();
    }

    public void Dispose()
    {
        if (_disposed)
            return;
        _disposed = true;
        _registration?.Unregister(null);
        _deadline?.Dispose();
        _timer.Dispose();
        if (_periodRequested)
            EndPeriod(1);
    }

    private sealed class FrameWaitHandle : WaitHandle
    {
        private FrameWaitHandle(SafeWaitHandle handle) => SafeWaitHandle = handle;

        internal static FrameWaitHandle? TryCreate()
        {
            const uint highResolution = 0x2;
            const uint synchronizeAndModify = 0x00100002;
            var handle = CreateWaitableTimerExW(0, 0, highResolution, synchronizeAndModify);
            if (!handle.IsInvalid)
                return new FrameWaitHandle(handle);
            handle.Dispose();
            return null;
        }

        internal bool Arm(int delayMs)
        {
            // A negative due time is relative, in units of 100 ns.
            long due = -delayMs * TimeSpan.TicksPerMillisecond;
            return SetWaitableTimer(SafeWaitHandle, in due, 0, 0, 0, 0) != 0;
        }
    }

    [LibraryImport("kernel32.dll")]
    private static partial SafeWaitHandle CreateWaitableTimerExW(nint attributes, nint name, uint flags, uint access);

    [LibraryImport("kernel32.dll")]
    private static partial int SetWaitableTimer(SafeWaitHandle timer, in long due, int period, nint callback,
                                                nint argument, int resume);

    [LibraryImport("winmm.dll", EntryPoint = "timeBeginPeriod")]
    private static partial uint BeginPeriod(uint period);

    [LibraryImport("winmm.dll", EntryPoint = "timeEndPeriod")]
    private static partial uint EndPeriod(uint period);
}
