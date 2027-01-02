// Adapted from NP2's Win32 printer emulation. Copyright (c) 2026 SimK. See LICENSES/LICENSE-Print.txt.
using System.Buffers.Binary;
using System.Text;
using SkiaSharp;

namespace NP2.Desktop;

internal enum PrinterMode
{
    Raw,
    Pr201,
    EscP
}

// Coordinates are in inches. Each dialect supplies its own dot pitch and bit order.
internal sealed partial class DotMatrixJob(byte[] data, PrinterMode mode)
{
    private const double Width = 8, Height = 11;
    private static readonly Encoding ShiftJis = CodePagesEncodingProvider.Instance.GetEncoding(
        932, EncoderFallback.ExceptionFallback, DecoderFallback.ExceptionFallback)!;

    private int _offset;
    private int _pageCount;
    private int _characters;
    private long _dots;
    private bool _marked;
    private double _x, _y, _left, _right = Width;
    private double _top, _bottom = Height, _pageLength = Height;
    private double _pitch = 0.1, _spacing = 1.0 / 6;
    private double _extraHeight;
    private int _scaleX = 1, _scaleY = 1;
    private bool _kanji, _bold, _underline, _reverse, _singleLineWide, _condensed;
    private int _ink;
    private PrinterPage? _page;
    private Action<SKBitmap>? _emit;

    private InvalidDataException Invalid(string reason) =>
        new($"{reason} (byte {_offset:N0}). Check the printer mode or save the original PRN file.");

    private ReadOnlySpan<byte> Take(int count)
    {
        if (count > data.Length - _offset)
            throw Invalid("Incomplete printer command");
        var bytes = data.AsSpan(_offset, count);
        _offset += count;
        return bytes;
    }

    private byte Next() => Take(1)[0];
    private int Word() => BinaryPrimitives.ReadUInt16LittleEndian(Take(2));

    private ReadOnlyMemory<byte> TakeGlyph(int length)
    {
        int start = _offset;
        Take(length);
        return data.AsMemory(start, length);
    }

    private int Digits(int length)
    {
        int value = 0;
        foreach (byte b in Take(length))
        {
            if (b < '0' || b > '9')
                throw Invalid("Expected a decimal printer parameter");
            value = value * 10 + b - '0';
        }
        return value;
    }

    private void Reset()
    {
        _x = _left = 0;
        _extraHeight = 0;
        _right = Width;
        _top = 0;
        _bottom = _pageLength = Height;
        _unit = null;
        _draft = _proportional = _useRam = false;
        _script = Script.Normal;
        _pitch = 0.1;
        _spacing = 1.0 / 6;
        _scaleX = _scaleY = 1;
        _kanji = _bold = _underline = _reverse = _singleLineWide = _condensed = false;
        _ink = 0;
    }

    private void FeedPage()
    {
        if (++_pageCount > 100)
            throw Invalid("A rendered job can contain up to 100 pages");
        if (_page != null)
        {
            _emit!(_page.Bitmap);
            _page.Clear();
        }
        _marked = _singleLineWide = false;
        _extraHeight = 0;
        _x = 0;
        _y = _top;
    }

    private void LineFeed()
    {
        _x = 0;
        _singleLineWide = false;
        double distance = _spacing + _extraHeight;
        _extraHeight = 0;
        MoveVertical(_y + (_reverse ? -distance : distance));
    }

    private void MoveVertical(double position)
    {
        _y = Math.Max(_top, position);
        if (_y >= _bottom - 1e-8)
            FeedPage();
    }

    private void Place(double width, double height, bool wrap)
    {
        if (wrap && _left + _x + width > _right + 1e-8)
            LineFeed();
        if (_left + _x + width > _right + 1e-8 || _right > Width || _x < 0)
            throw Invalid("Output exceeds the 8-inch print area");
        if (height > _bottom - _top + 1e-8)
            throw Invalid("Output is taller than the printable area");
        if (_y + height > _bottom + 1e-8)
        {
            // A vertical overflow must not undo an explicit horizontal position.
            double x = _x;
            FeedPage();
            _x = x;
        }
        _marked = true;
    }

    private void Letter(byte first, byte second = 0)
    {
        if (++_characters > 500000)
            throw Invalid("Too many characters in this print job");
        if (_useRam && !_kanji && first < 128 && PrintRamCharacter(first))
            return;
        bool fullWidth = _kanji && first != 0;
        Span<byte> bytes = stackalloc byte[2];
        if (fullWidth)
        {
            if (first is < 0x21 or > 0x7e || second is < 0x21 or > 0x7e)
                throw Invalid("Invalid JIS character");
            // Convert JIS X 0208 row and cell numbers to Shift-JIS.
            int row = first - 0x21;
            bytes[0] = (byte)(row / 2 + (row < 62 ? 0x81 : 0xc1));
            bytes[1] = (byte)(second + (row % 2 == 1 ? 0x7e : second < 0x60 ? 0x1f : 0x20));
        }
        else
            bytes[0] = _kanji ? second : first;
        string text;
        try
        {
            text = ShiftJis.GetString(bytes[..(fullWidth ? 2 : 1)]);
        }
        catch (DecoderFallbackException)
        {
            throw Invalid("Unsupported character code");
        }
        double pitch = fullWidth ? (mode == PrinterMode.Pr201 ? 0.15 : 21.0 / 160) : CharacterPitch;
        double width = pitch * (_singleLineWide ? 2 : _scaleX);
        double height = 0.15 * _scaleY;
        Place(width, height, true);
        _extraHeight = Math.Max(_extraHeight, (_scaleY - 1) * (mode == PrinterMode.Pr201 ? _spacing : 0.15));
        double offset = _script == Script.Sub ? height / 3 : 0;
        double textHeight = _script == Script.Normal ? height : height * 2 / 3;
        _page?.Text(text, _left + _x, _y + offset, width, textHeight, _ink, _bold, _underline);
        _x += width;
    }

    private double CharacterPitch => _condensed ? 1.0 / 17 : _pitch;

    private void CountDots(int columns, int rows)
    {
        _dots += (long)columns * rows;
        if (_dots > 100_000_000)
            throw Invalid("Too much graphics data in this print job");
    }

    private void PlaceGraphics(int columns, int rows, double dx, double dy)
    {
        CountDots(columns, rows);
        Place(columns * dx, rows * dy, false);
    }

    private void Columns(int count, int depth, double dx, double dy, bool repeat = false)
    {
        var bytes = Take((repeat ? 1 : count) * depth);
        if (count == 0)
            return;
        PlaceGraphics(count, depth * 8, dx, dy);
        if (_page != null)
        {
            for (int col = 0; col < count; col++)
            {
                int start = repeat ? 0 : col * depth;
                for (int row = 0; row < depth * 8; row++)
                {
                    int mask = mode == PrinterMode.Pr201 ? 1 << (row % 8) : 128 >> (row % 8);
                    if ((bytes[start + row / 8] & mask) != 0)
                        _page.Dot(_left + _x + col * dx, _y + row * dy, dx, mode == PrinterMode.Pr201 ? 1.0 / 160 : dy,
                                  _ink);
                }
            }
        }
        _x += count * dx;
    }

    // A null destination validates the entire stream before a Windows spool job starts.
    internal void Run(Action<SKBitmap>? emit)
    {
        using var page = emit == null ? null : new PrinterPage(mode == PrinterMode.Pr201 ? 320 : 360);
        _page = page;
        _emit = emit;
        while (_offset < data.Length)
        {
            byte b = Next();
            switch (b)
            {
            case 0 when _kanji:
                Letter(0, Next());
                break;
            case 0 or 7 or 0x11 or 0x13 or 0x7f:
                break;
            case 8:
                _x = Math.Max(0, _x - CharacterPitch);
                break;
            case 9:
                double tab = CharacterPitch * 8;
                _x = (Math.Floor(_x / tab + 1e-8) + 1) * tab;
                break;
            case 10 or 11:
                LineFeed();
                break;
            case 12:
                FeedPage();
                break;
            case 13:
                _x = 0;
                break;
            case >= 32:
                Letter(b, _kanji ? Next() : (byte)0);
                break;
            default:
                if (mode == PrinterMode.Pr201)
                    Pr201(b);
                else
                    EscP(b);
                break;
            }
        }
        if (_marked)
            FeedPage();
        if (_pageCount == 0)
            throw Invalid("No printable pages found");
    }
}
