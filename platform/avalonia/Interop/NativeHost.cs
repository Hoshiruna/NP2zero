using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

[assembly:DefaultDllImportSearchPaths(DllImportSearchPath.AssemblyDirectory |
                                      DllImportSearchPath.UseDllDirectoryForDependencies |
                                      DllImportSearchPath.SafeDirectories)]

namespace NP2.Desktop;

// Keep the wire values in sync with platform/sdl/host/np2_host.h.
internal enum HostResult : int
{
    Error = -1,
    Ok = 0,
    Wait = 1,
    Exit = 2,
    DiskChanged = 3
}

[Flags]
internal enum DesktopShortcut
{
    OpenMenu = 1,
    Capture = 2,
    Fullscreen = 4,
    Close = 8,
    ToggleNoWait = 16
}

internal enum PanelKind
{
    Off = 0,
    Fm = 1,
    Midi = 2,
    Keyboard = 3,
    Memory = 4
}

internal enum ScreenSource
{
    Pc98 = 0,
    Wab = 1,
    Text = 2
}

internal enum ExportKind
{
    Bmp = 1,
    Txt = 2,
    S98 = 3,
    Wav = 4
}

internal static partial class NativeHost
{
    private const string Library = "np2_host";

    internal enum DeviceKind
    {
        Playback = 0,
        Joystick = 1,
        MidiOutput = 2,
        MidiModule = 3,
        MidiInput = 4
    }

    // The host calls the visitor synchronously. The marshaler copies each borrowed string.
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    internal delegate void Visitor(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string key, [MarshalAs(UnmanagedType.LPUTF8Str)] string value);

    [DllImport(Library,
        EntryPoint = "np2_host_read_settings",
        CallingConvention = CallingConvention.Cdecl,
        ExactSpelling = true)]
    internal static extern HostResult ReadSettings(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? path, Visitor visit);

    [DllImport(Library,
        EntryPoint = "np2_host_list_devices",
        CallingConvention = CallingConvention.Cdecl,
        ExactSpelling = true)]
    internal static extern HostResult ListDevices(DeviceKind kind, Visitor visit);

    internal static string? LoadError(Exception error) => error switch {
        DllNotFoundException =>
            "Could not load np2_host or a dependency. Check that the SDL3 runtime and native libraries are next to the executable.",
        BadImageFormatException => "The native library must match the application's CPU architecture.",
        EntryPointNotFoundException => "The desktop application and np2_host versions do not match.",
        _ => null
    };

    [LibraryImport(Library, EntryPoint = "np2_host_open_embedded", StringMarshalling = StringMarshalling.Utf8)]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial HostResult OpenEmbedded(string? configuration, nint child);

    [LibraryImport(Library, EntryPoint = "np2_host_set_font", StringMarshalling = StringMarshalling.Utf8)]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial HostResult SetFont(string path);

    [LibraryImport(Library, EntryPoint = "np2_host_export", StringMarshalling = StringMarshalling.Utf8)]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial HostResult Export(ExportKind kind, string temp);

    [LibraryImport(Library, EntryPoint = "np2_host_copy_screen")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial int CopyScreen(ScreenSource source, nint data, int capacity, out int width, out int height);

    [LibraryImport(Library, EntryPoint = "np2_host_stop_recording")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial HostResult StopRecording();

    [LibraryImport(Library, EntryPoint = "np2_host_save_state", StringMarshalling = StringMarshalling.Utf8)]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial HostResult SaveState(string temp);

    [LibraryImport(Library, EntryPoint = "np2_host_load_state", StringMarshalling = StringMarshalling.Utf8)]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial HostResult LoadState(string path, int allowDiskChanges);

    [LibraryImport(Library, EntryPoint = "np2_host_floppy_path")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static partial nint FloppyPath(int drive);

    internal static string? GetFloppyPath(int drive) => Marshal.PtrToStringUTF8(FloppyPath(drive));

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    internal delegate int DiskProgress(int percent);

    [DllImport(Library, EntryPoint = "np2_host_create_disk", CallingConvention = CallingConvention.Cdecl,
               ExactSpelling = true)]
    internal static extern long CreateDisk([MarshalAs(UnmanagedType.LPUTF8Str)] string temp,
                                           [MarshalAs(UnmanagedType.LPUTF8Str)] string format, int sizeMb, int density,
                                           [MarshalAs(UnmanagedType.LPUTF8Str)] string label, int blank, int expanding,
                                           DiskProgress notify);

    [LibraryImport(Library, EntryPoint = "np2_host_set_floppy", StringMarshalling = StringMarshalling.Utf8)]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial HostResult SetFloppy(int drive, string? path);

    [LibraryImport(Library, EntryPoint = "np2_host_hard_disk")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial HardDiskKind HardDisk(int drive, out nint configured, out nint mounted);

    [LibraryImport(Library, EntryPoint = "np2_host_set_hard_disk", StringMarshalling = StringMarshalling.Utf8)]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial HostResult SetHardDisk(int drive, string? path);

    [LibraryImport(Library, EntryPoint = "np2_host_set_cdrom", StringMarshalling = StringMarshalling.Utf8)]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial HostResult SetCdRom(int drive, string? path);

    [LibraryImport(Library, EntryPoint = "np2_host_get_speed")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial HostResult GetSpeed(out int multiplier, out uint percent);

    [LibraryImport(Library, EntryPoint = "np2_host_set_cpu_timing")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial HostResult SetCpuTiming(int catchUp, int dynamicCpu, int priority);

    [LibraryImport(Library, EntryPoint = "np2_host_get_clock_status")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial HostResult GetClockStatus(out ulong cycles, out uint draws, out int dynamicCpu);

    [LibraryImport(Library, EntryPoint = "np2_host_get_audio_status")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial HostResult GetAudioStatus(out int queuedMs, out uint underruns, out uint droppedBlocks);

    [LibraryImport(Library, EntryPoint = "np2_host_get_calendar")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial HostResult GetCalendar(out int real, out int date, out int time, out long offset);

    [LibraryImport(Library, EntryPoint = "np2_host_set_calendar")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial HostResult SetCalendar(int real, int date, int time);

    [LibraryImport(Library, EntryPoint = "np2_host_set_cpu_multiplier")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial HostResult SetCpuMultiplier(int multiplier);

    [LibraryImport(Library, EntryPoint = "np2_host_set_emulation_speed")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial HostResult SetEmulationSpeed(int percent);

    [LibraryImport(Library, EntryPoint = "np2_host_set_video_mode")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial HostResult SetVideoMode(int fullscreen, int rotation);

    [LibraryImport(Library, EntryPoint = "np2_host_get_window")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial HostResult GetWindow(out int width, out int height, out int focused);

    [LibraryImport(Library, EntryPoint = "np2_host_set_window_scale")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial HostResult SetWindowScale(int eighths);

    [LibraryImport(Library, EntryPoint = "np2_host_mute_background")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial HostResult MuteBackground(int muted);

    [LibraryImport(Library, EntryPoint = "np2_host_draw_panel")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial HostResult DrawPanel(PanelKind kind, nint pixels, int capacity, out int width,
                                                 out int height);

    [LibraryImport(Library, EntryPoint = "np2_host_soft_key")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial HostResult SoftKey(int x, int y);

    [LibraryImport(Library, EntryPoint = "np2_host_take_activity")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint TakeActivity();

    [LibraryImport(Library, EntryPoint = "np2_host_set_display_timing")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial HostResult SetDisplayTiming(int displaySync, int realPalettes);

    [DllImport(Library, EntryPoint = "np2_host_set_video_filter", CallingConvention = CallingConvention.Cdecl,
               ExactSpelling = true)]
    internal static extern HostResult SetVideoFilter(int enabled, int profile, [In] uint[] values, int count);

    [LibraryImport(Library, EntryPoint = "np2_host_set_frame_pacing")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial HostResult SetFramePacing(int noWait, int interval);

    [LibraryImport(Library, EntryPoint = "np2_host_set_machine_switches")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial HostResult SetMachineSwitches(int swapButtons, int joyRapid, int mouseRapid, int itf,
                                                          int memorySpeed);

    [LibraryImport(Library, EntryPoint = "np2_host_set_mouse_capture")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial HostResult SetMouseCapture(int enabled);

    [LibraryImport(Library, EntryPoint = "np2_host_set_menu_active")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial HostResult SetMenuActive(int open);

    [LibraryImport(Library, EntryPoint = "np2_host_take_shortcuts")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial DesktopShortcut TakeShortcuts();

    [LibraryImport(Library, EntryPoint = "np2_host_set_shortcuts")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial HostResult SetShortcuts(int mask);

    [LibraryImport(Library, EntryPoint = "np2_host_send_cad")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial HostResult SendCtrlAltDel();

    [LibraryImport(Library, EntryPoint = "np2_host_type_character")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial HostResult TypeCharacter(int sjis, int kanjiMode);

    [LibraryImport(Library, EntryPoint = "np2_host_open", StringMarshalling = StringMarshalling.Utf8)]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial HostResult Open(string? configuration);

    [LibraryImport(Library, EntryPoint = "np2_host_step")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial HostResult Step();

    [LibraryImport(Library, EntryPoint = "np2_host_frame_delay_ms")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial int FrameDelayMs();

    [LibraryImport(Library, EntryPoint = "np2_host_set_paused")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial HostResult SetPaused(int paused);

    [LibraryImport(Library, EntryPoint = "np2_host_reset")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial HostResult Reset();

    [LibraryImport(Library, EntryPoint = "np2_host_midi_panic")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial HostResult MidiPanic();

    [LibraryImport(Library, EntryPoint = "np2_host_print_job")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial int PrintJob(out nint data, out int overflow);

    [LibraryImport(Library, EntryPoint = "np2_host_clear_print_job")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial HostResult ClearPrintJob();

    [LibraryImport(Library, EntryPoint = "np2_host_close")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial void Close();

    [LibraryImport(Library, EntryPoint = "np2_host_error")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static partial nint Error();

    internal static string CopyError()
    {
        string? message = Marshal.PtrToStringUTF8(Error());
        return string.IsNullOrWhiteSpace(message) ? "The emulator did not provide error details." : message;
    }
}
