using Avalonia;
using Avalonia.Media.Imaging;
using Avalonia.Platform;

namespace NP2.Desktop;

internal sealed partial class EmulatorSession
{
    internal void SoftKey(int x, int y) => WhileActive(() => NativeHost.SoftKey(x, y));

    internal void StopKeyDisplay() => WhileActive(() => NativeHost.DrawPanel(PanelKind.Off, 0, 0, out _, out _));

    internal uint TakeActivity() => _inCall || State == SessionState.Stopped ? 0 : NativeHost.TakeActivity();

    internal bool DrawPanel(PanelKind kind, ref WriteableBitmap? image)
    {
        if (_inCall || State == SessionState.Stopped)
            return false;
        var status = NativeHost.DrawPanel(kind, 0, 0, out int width, out int height);
        if (status == HostResult.Error)
            throw new InvalidOperationException(NativeHost.CopyError());
        if (width is < 1 or > 1024 || height is < 1 or > 1024)
            throw new InvalidDataException("Invalid panel dimensions.");

        var size = new PixelSize(width, height);
        if (image?.PixelSize != size)
        {
            var next = new WriteableBitmap(size, new Vector(96, 96), PixelFormat.Bgra8888, AlphaFormat.Opaque);
            image?.Dispose();
            image = next;
        }
        else if (status == HostResult.Wait)
            return false;

        using var buffer = image.Lock();
        if (buffer.RowBytes != width * 4)
            throw new InvalidOperationException("This display does not support packed BGRA images.");
        if (NativeHost.DrawPanel(kind, buffer.Address, buffer.RowBytes * height, out _, out _) != HostResult.Ok)
            throw new InvalidOperationException(NativeHost.CopyError());
        return true;
    }
}
