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
    Exit = 2
}

[Flags]
internal enum DesktopShortcut
{
    OpenMenu = 1,
    Capture = 2,
    Fullscreen = 4
}

internal static partial class NativeHost
{
    private const string Library = "np2_host";

    internal enum DeviceKind
    {
        Playback = 0,
        Joystick = 1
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

    [LibraryImport(Library, EntryPoint = "np2_host_set_video_mode")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial HostResult SetVideoMode(int fullscreen, int rotation);

    [LibraryImport(Library, EntryPoint = "np2_host_set_frame_pacing")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial HostResult SetFramePacing(int noWait, int interval);

    [LibraryImport(Library, EntryPoint = "np2_host_set_mouse_capture")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial HostResult SetMouseCapture(int enabled);

    [LibraryImport(Library, EntryPoint = "np2_host_set_menu_active")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial HostResult SetMenuActive(int open);

    [LibraryImport(Library, EntryPoint = "np2_host_take_shortcuts")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial DesktopShortcut TakeShortcuts();

    [LibraryImport(Library, EntryPoint = "np2_host_open", StringMarshalling = StringMarshalling.Utf8)]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial HostResult Open(string? configuration);

    [LibraryImport(Library, EntryPoint = "np2_host_step")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial HostResult Step();

    [LibraryImport(Library, EntryPoint = "np2_host_set_paused")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial HostResult SetPaused(int paused);

    [LibraryImport(Library, EntryPoint = "np2_host_reset")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial HostResult Reset();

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
