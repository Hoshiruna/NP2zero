// Adapted from NP2's Win32 printer emulation. Copyright (c) 2026 SimK. See LICENSES/LICENSE-Print.txt.
namespace NP2.Desktop;

internal sealed partial class DotMatrixJob
{
    private double? _unit;
    private byte[] _raster = [];

    private void EscP(byte control)
    {
        switch (control)
        {
        case 14 or 20:
            _singleLineWide = control == 14;
            return;
        case 15 or 18:
            _condensed = control == 15;
            return;
        case 0x1c:
            byte fs = Next();
            if (fs != '&' && fs != '.')
                throw Invalid($"Unsupported ESC/P FS {fs:X2}");
            _kanji = fs == '&';
            return;
        case 0x1b:
            break;
        default:
            throw Invalid($"Unsupported ESC/P control {control:X2}");
        }

        char command = (char)Next();
        switch (command)
        {
        case '@':
            Reset();
            break;
        case '&':
            DefineGlyphs();
            break;
        case ':':
            if (Next() != 0)
                throw Invalid("Invalid ESC/P font copy");
            Next(); // Typeface number. Built-in characters use the host font.
            if (Next() != 0)
                throw Invalid("Invalid ESC/P font copy");
            ClearGlyphs(copyRom: true);
            break;
        case '%':
            _useRam = SwitchValue();
            break;
        case 'x':
            _draft = !SwitchValue();
            break;
        case 'p':
            _proportional = SwitchValue();
            if (_proportional)
                _draft = false;
            break;
        case 'S':
            _script = SwitchValue() ? Script.Sub : Script.Super;
            break;
        case 'T':
            _script = Script.Normal;
            break;
        case 'C':
            int lines = Next();
            SetPageLength(lines == 0 ? Next() : lines * _spacing);
            break;
        case '(':
            ExtendedEscP();
            break;
        case '.':
            RasterRows();
            break;
        case '*' or 'K' or 'L' or 'Y' or 'Z':
            int density = command switch { 'K' => 0, 'L' => 1, 'Y' => 2, 'Z' => 3,
                                           _ => Next() };
            int dpi = HorizontalDpi(density);
            bool tall = density >= 32;
            Columns(Word(), tall ? 3 : 1, 1.0 / dpi, tall ? 1.0 / 180 : 1.0 / 60);
            break;
        case '0':
            _spacing = 1.0 / 8;
            break;
        case '1':
            _spacing = 7.0 / 72;
            break;
        case '2':
            _spacing = 1.0 / 6;
            break;
        case '3':
            _spacing = Next() / 180.0;
            break;
        case '+':
            _spacing = Next() / 360.0;
            break;
        case 'A':
            _spacing = Next() / 60.0;
            break;
        case 'J':
            MoveVertical(_y + Next() / 180.0);
            break;
        case '$':
            _x = Word() * (_unit ?? 1.0 / 60);
            break;
        case '\\':
            _x += (short)Word() * (_unit ?? (_draft ? 1.0 / 120 : 1.0 / 180));
            break;
        case 'l':
            _left = Next() * CharacterPitch;
            break;
        case 'Q':
            _right = Math.Min(Width, Next() * CharacterPitch);
            break;
        case 'P':
            _pitch = 0.1;
            break;
        case 'M':
            _pitch = 1.0 / 12;
            break;
        case 'g':
            _pitch = 1.0 / 15;
            break;
        case 'E' or 'G':
            _bold = true;
            break;
        case 'F' or 'H':
            _bold = false;
            break;
        case '-':
            _underline = (Next() & 1) != 0;
            break;
        case 'W':
            _scaleX = 1 + (Next() & 1);
            break;
        case 'w':
            _scaleY = 1 + (Next() & 1);
            break;
        case '!':
            int style = Next();
            _pitch = (style & 1) == 0 ? 0.1 : 1.0 / 12;
            _proportional = (style & 2) != 0;
            if (_proportional)
                _draft = false;
            _condensed = (style & 4) != 0;
            _bold = (style & 24) != 0;
            _scaleX = (style & 32) == 0 ? 1 : 2;
            _underline = (style & 128) != 0;
            break;
        case 'r':
            ReadOnlySpan<int> ribbon = [0, 3, 5, 1, 6, 2, 4];
            int code = Next();
            if (code >= ribbon.Length)
                throw Invalid("Invalid ESC/P ribbon color");
            _ink = ribbon[code];
            break;
        case '\x0e' or '\x0f':
            EscP((byte)command);
            break;
        case 'U' or 'k' or 's':
            Next();
            break;
        case '<' or '8' or '9':
            break;
        default:
            throw Invalid($"Unsupported ESC/P ESC {((int)command):X2}");
        }
    }

    private bool SwitchValue()
    {
        return Next() switch { 0 or
                               48 => false,
                               1 or
                               49 => true,
                               _ => throw Invalid("Expected an ESC/P on/off value") };
    }

    private void ExtendedEscP()
    {
        char command = (char)Next();
        int length = Word();
        switch (command)
        {
        case 'G' when length == 1:
            if (!SwitchValue())
                throw Invalid("Invalid ESC/P graphics mode");
            ClearGlyphs();
            _useRam = false;
            _spacing = 24.0 / 160;
            break;
        case 'U' when length == 1:
            int unit = Next();
            if (unit != 5 && (unit < 10 || unit > 60 || unit % 10 != 0))
                throw Invalid("Invalid ESC/P positioning unit");
            _unit = unit / 3600.0;
            break;
        case 'V' when length == 2:
            MoveVertical(_top + Word() * (_unit ?? 1.0 / 360));
            break;
        case 'v' when length == 2:
            MoveVertical(_y + (short)Word() * (_unit ?? 1.0 / 360));
            break;
        case 'C' when length == 2:
            SetPageLength(Word() * (_unit ?? 1.0 / 360));
            break;
        case 'c' when length == 4:
            double top = Word() * (_unit ?? 1.0 / 360);
            double bottom = Word() * (_unit ?? 1.0 / 360);
            if (top >= bottom || bottom > _pageLength + 1e-8)
                throw Invalid("Unsupported ESC/P page margins");
            _top = top;
            _bottom = bottom;
            _y = Math.Max(_y, top);
            break;
        case '^':
            if (_kanji)
                throw Invalid("Literal ESC/P bytes require single-byte character mode");
            foreach (byte code in Take(length))
                Letter(code);
            break;
        default:
            throw Invalid($"Unsupported ESC/P extended command {((int)command):X2} or invalid length");
        }
    }

    private void SetPageLength(double length)
    {
        if (length <= 0 || length > Height + 1e-8)
            throw Invalid("Page length must be within the 11-inch print area");
        _top = 0;
        _pageLength = _bottom = length;
    }

    private int HorizontalDpi(int density)
    {
        switch (density)
        {
        case 0 or 32:
            return 60;
        case 1 or 2 or 33:
            return 120;
        case 3:
            return 240;
        case 4:
            return 80;
        case 6 or 38:
            return 90;
        case 39:
            return 180;
        case 40:
            return 360;
        default:
            throw Invalid($"Unsupported ESC/P density {density}");
        }
    }

    // ESC . is row-major, with each scan line padded to a byte boundary.
    private void RasterRows()
    {
        int compression = Next();
        if (compression > 1)
            throw Invalid($"Unsupported ESC/P raster compression mode {compression}");
        double dy = Next() / 3600.0;
        double dx = Next() / 3600.0;
        int rows = Next();
        int columns = Word();
        if (dx < 1.0 / 360 || dy < 1.0 / 360 || rows == 0 || columns == 0 || rows * dy > Height)
            throw Invalid("Unsupported ESC/P raster dimensions");
        int stride = (columns + 7) / 8;
        PlaceGraphics(columns, rows, dx, dy);
        int size = rows * stride;
        var bytes = compression == 0 ? Take(size) : DecodeRaster(size);
        if (_page != null)
        {
            for (int row = 0; row < rows; row++)
                for (int col = 0; col < columns; col++)
                    if ((bytes[row * stride + col / 8] & (128 >> (col % 8))) != 0)
                        _page.Dot(_left + _x + col * dx, _y + row * dy, dx, dy, _ink);
        }
        _x += columns * dx;
    }

    // ESC . 1 counts the entire padded image. A run can cross a row boundary.
    private ReadOnlySpan<byte> DecodeRaster(int size)
    {
        if (_raster.Length < size)
            _raster = new byte[Math.Max(size, _raster.Length * 2)];
        int written = 0;
        while (written < size)
        {
            int counter = Next();
            // Unlike TIFF PackBits, 0x80 repeats a byte 129 times.
            int count = counter < 128 ? counter + 1 : 257 - counter;
            if (count > size - written)
                throw Invalid("ESC/P raster run exceeds the declared image size");
            var run = _raster.AsSpan(written, count);
            if (counter < 128)
                Take(count).CopyTo(run);
            else
                run.Fill(Next());
            written += count;
        }
        return _raster.AsSpan(0, size);
    }
}
