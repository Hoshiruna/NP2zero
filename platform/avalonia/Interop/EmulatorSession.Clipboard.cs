using System.Text;
using Avalonia;
using Avalonia.Media.Imaging;
using Avalonia.Platform;

namespace NP2.Desktop;

internal sealed partial class EmulatorSession
{
    private unsafe byte[] ReadScreen(ScreenSource source, out int width, out int height)
    {
        if (_inCall || State != SessionState.Paused)
            throw new InvalidOperationException("Pause the emulator before copying the screen.");

        int length = NativeHost.CopyScreen(source, 0, 0, out width, out height);
        if (length < 0)
            throw new InvalidOperationException(NativeHost.CopyError());
        if (source == ScreenSource.Text)
        {
            if (length != 80 * 25 + 24 * 2)
                throw new InvalidDataException("The text screen has an unexpected size.");
        }
        else if (width is < 1 or > 4096 || height is < 1 or > 4096 || length != width * height * 4)
            throw new InvalidDataException("The screen has invalid dimensions.");

        var buffer = new byte[length];
        fixed(byte* data = buffer)
        {
            int copied = NativeHost.CopyScreen(source, (nint)data, length, out int columns, out int rows);
            if (copied < 0)
                throw new InvalidOperationException(NativeHost.CopyError());
            if (copied != length || columns != width || rows != height)
                throw new InvalidDataException("The screen changed while copying.");
        }
        return buffer;
    }

    internal string CopyScreenText()
    {
        byte[] text = ReadScreen(ScreenSource.Text, out _, out _);
        return CodePagesEncodingProvider.Instance.GetEncoding(932)!.GetString(text);
    }

    internal unsafe Bitmap CopyScreenImage(ScreenSource source)
    {
        if (source != ScreenSource.Pc98 && source != ScreenSource.Wab)
            throw new ArgumentOutOfRangeException(nameof(source));
        byte[] pixels = ReadScreen(source, out int width, out int height);
        fixed(byte* data = pixels)
        {
            return new Bitmap(PixelFormat.Bgra8888, AlphaFormat.Opaque, (nint)data, new PixelSize(width, height),
                              new Vector(96, 96), width * 4);
        }
    }
}
