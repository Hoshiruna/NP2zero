using System.Globalization;
using System.Text;
using Avalonia;
using Avalonia.Media;
using Avalonia.Media.Imaging;
using Avalonia.Platform;
using SkiaSharp;

namespace NP2.Desktop;

internal sealed class ToolSkin : IDisposable
{
    internal readonly record struct Slot(int X, int Y, int Width, int Height, bool Painted);

    private readonly Dictionary<string, string> _values;
    internal Bitmap Background { get; }
    internal int Width => Background.PixelSize.Width;
    internal int Height => Background.PixelSize.Height;
    internal int FontSize { get; }
    internal FontFamily? Font { get; }
    internal IBrush Idle { get; }
    internal IBrush Active { get; }

    internal ToolSkin(string path)
    {
        if (!Path.IsPathFullyQualified(path) || path.StartsWith(@"\\") || path.StartsWith("//") ||
            (OperatingSystem.IsWindows() && new DriveInfo(Path.GetPathRoot(path)!).DriveType == DriveType.Network))
            throw new InvalidDataException("Choose a skin on a local drive.");

        byte[] bytes = ReadFile(path, 256 * 1024);
        string directory = Path.GetDirectoryName(path)!;
        foreach (var encoding in SkinEncodings(bytes))
        {
            string text;
            try
            {
                text = encoding.GetString(bytes).TrimStart('\uFEFF');
            }
            catch (DecoderFallbackException)
            {
                continue;
            }
            var values = SettingsFile.ReadSection(text, "ToolWindow");
            if (values.GetValueOrDefault("MAIN") is not { Length : > 0 } main)
                continue;
            string relative = main.Replace('\\', Path.DirectorySeparatorChar);
            if (Path.IsPathRooted(relative) || relative.Contains(':') ||
                relative.Split(Path.DirectorySeparatorChar).Contains(".."))
                throw new InvalidDataException("Keep the background bitmap in the skin folder.");
            string bitmap = Path.Combine(directory, relative);
            if (!File.Exists(bitmap))
                continue;

            _values = values;
            FontSize = short.TryParse(values.GetValueOrDefault("FONTSIZE"), out short size) && size != 0
                           ? Math.Clamp(Math.Abs((int)size), 8, 32)
                           : 12;
            if (values.GetValueOrDefault("FONT") is { Length : > 0 and <= 128 } font &&
                font.IndexOfAny(['#', ':', '/', '\\']) < 0)
                Font = new FontFamily(font);
            Idle = LightColor("COLOR1", 0x600000);
            Active = LightColor("COLOR2", 0xff0000);
            Background = LoadBitmap(bitmap);
            return;
        }
        throw new InvalidDataException("Check the [ToolWindow] section and the MAIN bitmap file.");
    }

    private static IEnumerable<Encoding> SkinEncodings(byte[] bytes)
    {
        Encoding[] marked = [
            new UTF8Encoding(true, true), new UnicodeEncoding(false, true, true), new UnicodeEncoding(true, true, true)
        ];
        foreach (var encoding in marked)
        {
            if (bytes.AsSpan().StartsWith(encoding.Preamble))
            {
                yield return encoding;
                yield break;
            }
        }

        // Unmarked skins can reference a bitmap in the author's local code page.
        yield return new UTF8Encoding(false, true);
        int local = CultureInfo.CurrentCulture.TextInfo.ANSICodePage;
        foreach (int page in new[] { 932, 936, 950, 1252 }.OrderByDescending(page => page == local))
        {
            if (CodePagesEncodingProvider.Instance.GetEncoding(page, EncoderFallback.ExceptionFallback,
                                                               DecoderFallback.ExceptionFallback) is {} encoding)
                yield return encoding;
        }
    }

    private static byte[] ReadFile(string path, int limit)
    {
        using var file = File.OpenRead(path);
        long length = file.Length;
        if (length <= 0 || length > limit)
            throw new InvalidDataException("The skin file is empty or too large.");
        byte[] data = new byte[(int)length];
        file.ReadExactly(data);
        return data;
    }

    private static Bitmap LoadBitmap(string path)
    {
        using var stream = new MemoryStream(ReadFile(path, 16 * 1024 * 1024));
        using var codec = SKCodec.Create(stream);
        if (codec == null || codec.EncodedFormat != SKEncodedImageFormat.Bmp || codec.Info.Width is < 1 or > 4096 ||
            codec.Info.Height is < 1 or > 2048)
            throw new InvalidDataException("Choose a BMP background up to 4096 × 2048 pixels.");
        var info = new SKImageInfo(codec.Info.Width, codec.Info.Height, SKColorType.Bgra8888, SKAlphaType.Premul);
        using var pixels = new SKBitmap(info);
        if (codec.GetPixels(info, pixels.GetPixels()) != SKCodecResult.Success)
            throw new InvalidDataException("The skin bitmap is damaged.");
        return new Bitmap(PixelFormat.Bgra8888, AlphaFormat.Premul, pixels.GetPixels(),
                          new PixelSize(info.Width, info.Height), new Vector(96, 96), pixels.RowBytes);
    }

    private IBrush LightColor(string key, uint fallback)
    {
        string value = _values.GetValueOrDefault(key, "").TrimStart('#');
        if (value.StartsWith("0x", StringComparison.OrdinalIgnoreCase))
            value = value[2..];
        if (!uint.TryParse(value, NumberStyles.HexNumber, CultureInfo.InvariantCulture, out uint rgb))
            rgb = fallback;
        return new SolidColorBrush(Color.FromUInt32(0xff000000 | rgb));
    }

    internal Slot? Find(string key)
    {
        if (!_values.TryGetValue(key, out var value))
            return null;
        var parts = value.Split(',');
        if (parts.Length < 4)
            return null;
        Span<short> fields = stackalloc short[5];
        fields.Clear();
        for (int i = 0; i < Math.Min(parts.Length, fields.Length); i++)
            if (!short.TryParse(parts[i], NumberStyles.Integer, CultureInfo.InvariantCulture, out fields[i]))
                return null;
        int x = fields[0], y = fields[1], width = fields[2], height = fields[3];
        // The Win32 combo box height includes its expanded list.
        if (key.EndsWith("LIST", StringComparison.Ordinal) && height > 0)
            height = Math.Min(FontSize + 6, Height - y);
        if (x < 0 || y < 0 || width <= 0 || height <= 0 || x + width > Width || y + height > Height)
            return null;
        return new Slot(x, y, width, height, fields[4] == 1);
    }

    public void Dispose() => Background.Dispose();
}
