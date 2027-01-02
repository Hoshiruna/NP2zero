// Adapted from NP2's Win32 printer emulation. Copyright (c) 2026 SimK. See LICENSES/LICENSE-Print.txt.
namespace NP2.Desktop;

internal sealed partial class DotMatrixJob
{
    private void Pr201(byte control)
    {
        switch (control)
        {
        case 14:
            _scaleX = 2;
            return;
        case 15:
            _scaleX = 1;
            return;
        case 18 or 20:
            return;
        case 0x1f:
            int lines = Next() - 16;
            if (lines < 0)
                throw Invalid("Unsupported vertical tab channel");
            for (int i = 0; i < lines; i++)
                LineFeed();
            return;
        case 0x1b:
            break;
        default:
            throw Invalid($"Unsupported PR201 control {control:X2}");
        }

        char command = (char)Next();
        switch (command)
        {
        case 'S' or 'I' or 'J' or 'V' or 'W' or 'U':
            int depth = command switch { 'S' or 'V' => 1, 'I' or 'W' => 2,
                                         _ => 3 };
            bool repeat = command is 'V' or 'W' or 'U';
            Columns(Digits(4), depth, _scaleX / 160.0, depth == 1 ? 1.0 / 80 : 1.0 / 160, repeat);
            break;
        case 'F':
            _x = Digits(4) / 160.0;
            break;
        case 'L':
            _left = Digits(3) * _pitch;
            break;
        case '/':
            _right = Math.Min(Width, Digits(3) * _pitch);
            break;
        case 'A':
            _spacing = 1.0 / 6;
            break;
        case 'B':
            _spacing = 1.0 / 8;
            break;
        case 'T':
            _spacing = Digits(2) / 120.0;
            break;
        case 'f' or 'r':
            _reverse = command == 'r';
            break;
        case 'a' or 'b':
            if (_marked)
                FeedPage();
            break;
        case 'N' or 'H' or 'Q' or 'E' or 'P' or 'K' or 't':
            _kanji = command is 'K' or 't';
            _pitch = command switch { 'Q' => 1.0 / 17, 'E' => 1.0 / 12, 'P' => 0.09,
                                      _ => 0.1 };
            break;
        case 'C':
            _ink = Digits(1) & 7;
            break;
        case '!' or '"':
            _bold = command == '!';
            break;
        case 'X' or 'Y':
            _underline = command == 'X';
            break;
        case 'e':
            _scaleY = Math.Max(1, Digits(1));
            _scaleX = Math.Max(1, Digits(1));
            break;
        case 'R':
            int count = Digits(3);
            byte first = Next();
            byte second = _kanji ? Next() : (byte)0;
            for (int i = 0; i < count; i++)
                Letter(first, second);
            break;
        case <= '\x08':
            _x += command * _scaleX / 160.0;
            break;
        case 'c' when Next() == '1':
            Reset();
            break;
        case 'D' or 'M' or '>' or ']' or '2':
            break;
        default:
            throw Invalid($"Unsupported PR201 ESC {((int)command):X2}");
        }
    }
}
