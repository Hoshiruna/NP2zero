using System.Text;

namespace NP2.Desktop;

internal sealed class ClipboardPaste
{
    private readonly byte[] _bytes;
    private readonly int _kanjiMode;
    private int _position;
    private long _nextKey;

    internal ClipboardPaste(string text, int kanjiMode)
    {
        if (string.IsNullOrEmpty(text))
            throw new InvalidDataException("The clipboard has no text to paste.");
        _kanjiMode = kanjiMode;
        var encoding = CodePagesEncodingProvider.Instance.GetEncoding(932, EncoderFallback.ExceptionFallback,
                                                                      DecoderFallback.ExceptionFallback)!;
        try
        {
            _bytes = encoding.GetBytes(text.ReplaceLineEndings("\r"));
        }
        catch (EncoderFallbackException)
        {
            throw new InvalidDataException("The clipboard contains characters that Shift-JIS cannot represent.");
        }

        // Check the whole command before sending any keystrokes.
        for (int i = 0; i < _bytes.Length; i++)
        {
            byte value = _bytes[i];
            if (value is 9 or 13 or >= 0x20 and <= 0x7e or >= 0xa1 and <= 0xdf)
                continue;
            if (!IsLeadByte(value) || i + 1 >= _bytes.Length)
                throw new InvalidDataException("The clipboard contains a character the PC-98 keyboard cannot type.");
            i++;
            if (kanjiMode == 0)
                throw new InvalidDataException(
                    "Select a Kanji paste mode in the keyboard settings to paste this text.");
        }
    }

    private static bool IsLeadByte(byte value) => value is >= 0x81 and <= 0x9f or >= 0xe0 and <= 0xef;

    internal HostResult Advance(int multiplier)
    {
        long now = Environment.TickCount64;
        if (now < _nextKey)
            return HostResult.Wait;
        int code = _bytes[_position];
        bool pair = IsLeadByte((byte)code);
        if (pair)
            code = code << 8 | _bytes[_position + 1];
        var result = NativeHost.TypeCharacter(code, _kanjiMode);
        if (result != HostResult.Ok)
            return result;
        _position += pair ? 2 : 1;
        _nextKey = now + (pair ? 5 : 1) * (8 + 256 / Math.Max(1, multiplier));
        return _position == _bytes.Length ? HostResult.Ok : HostResult.Wait;
    }
}
