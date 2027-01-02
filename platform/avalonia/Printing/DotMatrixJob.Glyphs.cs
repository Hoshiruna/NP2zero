namespace NP2.Desktop;

internal sealed partial class DotMatrixJob
{
    private enum Script
    {
        Normal,
        Super,
        Sub
    }

    private readonly record struct FontTraits(bool Draft, bool Proportional, Script Position);
    private readonly record struct Glyph(ReadOnlyMemory<byte> Dots, int Columns, int Left, int Right);

    // RAM survives page breaks. Glyphs reference the captured job without copying their bitmaps.
    private readonly Glyph?[] _glyphs = new Glyph?[128];
    private FontTraits? _ramTraits;
    private bool _useRam, _romCopied, _draft, _proportional;
    private Script _script;
    private FontTraits CurrentFont => new(_draft, _proportional, _script);

    private void ClearGlyphs(bool copyRom = false)
    {
        Array.Clear(_glyphs);
        _romCopied = copyRom;
        _ramTraits = copyRom ? CurrentFont : null;
    }

    private void DefineGlyphs()
    {
        if (Next() != 0)
            throw Invalid("Expected a 24-pin ESC/P character definition");
        int first = Next();
        int last = Next();
        if (first > last || last >= _glyphs.Length)
            throw Invalid("Invalid ESC/P character range");

        if (_ramTraits != CurrentFont)
        {
            ClearGlyphs();
            _ramTraits = CurrentFont;
        }
        int depth = _script == Script.Normal ? 3 : 2;
        for (int code = first; code <= last; code++)
        {
            int left = Next();
            int columns = Next();
            int right = Next();
            if (columns > (_draft ? 15 : 37) || left + columns + right > (_draft ? 18 : 42))
                throw Invalid("Invalid ESC/P character width");
            _glyphs[code] = new Glyph(TakeGlyph(columns * depth), columns, left, right);
        }
    }

    // Return false when ESC : copied a built-in character that has not been redefined.
    private bool PrintRamCharacter(byte code)
    {
        if (_glyphs[code] is not Glyph glyph || _ramTraits is not FontTraits traits)
            return !_romCopied || code < 32 || code == 127;
        int depth = traits.Position == Script.Normal ? 3 : 2;
        int scale = _singleLineWide ? 2 : _scaleX;
        double dx = scale / (traits.Draft ? 120.0 : 360.0);
        double dy = _scaleY / 180.0;
        double advance = traits.Proportional ? (glyph.Left + glyph.Columns + glyph.Right) * dx : CharacterPitch * scale;
        double left = traits.Proportional ? glyph.Left * dx : 0;
        CountDots(glyph.Columns, depth * 8);
        Place(Math.Max(advance, left + glyph.Columns * dx), 24 * dy, true);
        _extraHeight = Math.Max(_extraHeight, (_scaleY - 1) * 0.15);
        if (_page != null)
        {
            double x = _left + _x + left;
            double y = _y + (traits.Position == Script.Sub ? 8 * dy : 0);
            var dots = glyph.Dots.Span;
            for (int row = 0; row < depth * 8; row++)
            {
                int mask = 128 >> (row % 8);
                for (int col = 0; col < glyph.Columns; col++)
                {
                    if ((dots[col * depth + row / 8] & mask) == 0)
                        continue;
                    _page.Dot(x + col * dx, y + row * dy, dx, dy, _ink);
                    col++; // A 24-pin head cannot fire on consecutive horizontal dots.
                }
            }
            if (_underline)
                _page.Dot(_left + _x, _y + 23 * dy, advance, dy, _ink);
        }
        _x += advance;
        return true;
    }
}
