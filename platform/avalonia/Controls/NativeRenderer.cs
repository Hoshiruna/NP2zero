using System.Runtime.InteropServices;
using Avalonia.Controls;
using Avalonia.Platform;

namespace NP2.Desktop;

// Avalonia owns the child window. SDL borrows its handle for one session.
public sealed partial class NativeRenderer : NativeControlHost
{
    internal nint Handle { get; private set; }
    internal event Action? Ready;
    internal event Action? Destroying;

    protected override IPlatformHandle CreateNativeControlCore(IPlatformHandle parent)
    {
        var child = base.CreateNativeControlCore(parent);
        Handle = child.Handle;
        Ready?.Invoke();
        return child;
    }

    protected override void DestroyNativeControlCore(IPlatformHandle control)
    {
        Destroying?.Invoke();
        Handle = 0;
        base.DestroyNativeControlCore(control);
    }

    internal void FocusDisplay()
    {
        if (OperatingSystem.IsWindows() && Handle != 0)
        {
            Focus();
            SetFocus(Handle);
        }
    }

    internal void FocusMenu(Window owner)
    {
        if (OperatingSystem.IsWindows() && owner.TryGetPlatformHandle() is {} parent)
            SetFocus(parent.Handle);
    }

    [LibraryImport("user32.dll")]
    private static partial nint SetFocus(nint hwnd);
}
