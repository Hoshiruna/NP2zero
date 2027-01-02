using SkiaSharp;

namespace NP2.Desktop;

internal sealed class PrinterPage : IDisposable
{
    private static readonly SKColor[] Ribbon = [
        SKColors.Black, SKColors.Blue, SKColors.Red, SKColors.Magenta, SKColors.Lime, SKColors.Cyan, SKColors.Yellow,
        SKColors.White
    ];

    private readonly int _dpi;
    private readonly SKCanvas _canvas;
    private readonly SKPaint _paint = new() { BlendMode = SKBlendMode.Multiply };
    private readonly SKFont _font = new() { Typeface = SKTypeface.Default };
    internal SKBitmap Bitmap { get; }

    internal PrinterPage(int dpi)
    {
        _dpi = dpi;
        Bitmap = new SKBitmap(8 * dpi, 11 * dpi, SKColorType.Bgra8888, SKAlphaType.Opaque);
        _canvas = new SKCanvas(Bitmap);
        Clear();
    }

    internal void Clear() => _canvas.Clear(SKColors.White);

    internal void Dot(double x, double y, double width, double height, int ink)
    {
        _paint.Color = Ribbon[ink];
        _canvas.DrawRect((float)(x * _dpi), (float)(y * _dpi), (float)(width * _dpi), (float)(height * _dpi), _paint);
    }

    internal void Text(string text, double x, double y, double width, double height, int ink, bool bold, bool underline)
    {
        if (!_font.ContainsGlyph(text[0]))
        {
            using var fallback = SKFontManager.Default.MatchCharacter(text[0]);
            if (fallback == null)
                throw new InvalidDataException(
                    $"No installed font can draw U+{(int)text[0]:X4}. Save the PRN file instead.");
            _font.Typeface = fallback;
        }
        _paint.Color = Ribbon[ink];
        _font.Embolden = bold;
        _font.Size = (float)(height * _dpi * 0.9);
        _font.ScaleX = 1;
        float advance = _font.MeasureText(text);
        if (advance > 0)
            _font.ScaleX = (float)(width * _dpi / advance);
        _canvas.DrawText(text, (float)(x * _dpi), (float)((y + height * 0.82) * _dpi), SKTextAlign.Left, _font, _paint);
        if (underline)
            Dot(x, y + height - 1.0 / 160, width, 1.0 / 160, ink);
    }

    internal static void SavePdf(Stream output, byte[] data, PrinterMode mode)
    {
        using var document = SKDocument.CreatePdf(output) ?? throw new IOException("Could not create the PDF.");
        try
        {
            new DotMatrixJob(data, mode)
                .Run(bitmap =>
                     {
                         // Center the 8 x 11 inch print area on A4, in PDF points.
                         var canvas = document.BeginPage(595, 842);
                         canvas.DrawBitmap(bitmap, SKRect.Create(9.5f, 25, 576, 792));
                         document.EndPage();
                     });
            document.Close();
        }
        catch
        {
            document.Abort();
            throw;
        }
    }

    public void Dispose()
    {
        _font.Dispose();
        _paint.Dispose();
        _canvas.Dispose();
        Bitmap.Dispose();
    }
}
