using System.ComponentModel;
using System.Runtime.InteropServices;
using SkiaSharp;

namespace NP2.Desktop;

// Rendered jobs go through the Windows driver. RAW jobs use WindowsPrinter instead.
internal static class WindowsPagePrinter
{
    private const string Gdi = "gdi32.dll";

    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    private struct DocInfo
    {
        internal int Size;
        internal string Title;
        internal nint Output, DataType;
        internal uint Flags;
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct BitmapHeader
    {
        internal uint Size;
        internal int Width, Height;
        internal ushort Planes, BitsPerPixel;
        internal uint Compression, ImageSize;
        internal int PixelsPerMeterX, PixelsPerMeterY;
        internal uint ColorsUsed, ColorsImportant;
    }

    [DllImport(Gdi, CharSet = CharSet.Unicode, SetLastError = true)]
    private static extern nint CreateDC(string driver, string device, nint output, nint settings);

    [DllImport(Gdi, ExactSpelling = true)]
    private static extern bool DeleteDC(nint dc);

    [DllImport(Gdi, CharSet = CharSet.Unicode, SetLastError = true)]
    private static extern int StartDoc(nint dc, ref DocInfo info);

    [DllImport(Gdi, ExactSpelling = true)]
    private static extern int StartPage(nint dc);

    [DllImport(Gdi, ExactSpelling = true)]
    private static extern int EndPage(nint dc);

    [DllImport(Gdi, ExactSpelling = true)]
    private static extern int EndDoc(nint dc);

    [DllImport(Gdi, ExactSpelling = true)]
    private static extern int AbortDoc(nint dc);

    [DllImport(Gdi, ExactSpelling = true)]
    private static extern int GetDeviceCaps(nint dc, int index);

    [DllImport(Gdi, ExactSpelling = true)]
    private static extern int StretchDIBits(nint dc, int x, int y, int width, int height, int sourceX, int sourceY,
                                            int sourceWidth, int sourceHeight, nint pixels, ref BitmapHeader header,
                                            uint usage, uint operation);

    private static void PrintPage(nint dc, SKBitmap page)
    {
        const int horizontalResolution = 8, verticalResolution = 10, dpiX = 88, dpiY = 90;
        const uint sourceCopy = 0x00cc0020;
        if (StartPage(dc) <= 0)
            throw new IOException("The printer could not start the page.");
        int width = GetDeviceCaps(dc, horizontalResolution);
        int height = GetDeviceCaps(dc, verticalResolution);
        int xDpi = GetDeviceCaps(dc, dpiX);
        int yDpi = GetDeviceCaps(dc, dpiY);
        if (width <= 0 || height <= 0 || xDpi <= 0 || yDpi <= 0)
            throw new IOException("The printer did not report a printable area.");
        double scale = Math.Min(1, Math.Min(width / (8.0 * xDpi), height / (11.0 * yDpi)));
        int w = (int)(8 * xDpi * scale);
        int h = (int)(11 * yDpi * scale);
        // Skia's opaque BGRA rows are already a top-down 32-bit Windows DIB.
        var header = new BitmapHeader { Size = (uint)Marshal.SizeOf<BitmapHeader>(), Width = page.Width,
                                        Height = -page.Height, Planes = 1, BitsPerPixel = 32 };
        int lines = StretchDIBits(dc, (width - w) / 2, (height - h) / 2, w, h, 0, 0, page.Width, page.Height,
                                  page.GetPixels(), ref header, 0, sourceCopy);
        GC.KeepAlive(page);
        if (lines <= 0 || EndPage(dc) <= 0)
            throw new IOException("The printer could not finish the page.");
    }

    internal static void Send(string queue, byte[] data, PrinterMode mode)
    {
        new DotMatrixJob(data, mode).Run(null);
        nint dc = CreateDC("WINSPOOL", queue, 0, 0);
        if (dc == 0)
            throw new Win32Exception();
        bool started = false;
        try
        {
            var info = new DocInfo { Size = Marshal.SizeOf<DocInfo>(), Title = "NP2 parallel port" };
            if (StartDoc(dc, ref info) <= 0)
                throw new Win32Exception();
            started = true;
            new DotMatrixJob(data, mode).Run(page => PrintPage(dc, page));
            if (EndDoc(dc) <= 0)
                throw new IOException("The printer could not finish the document.");
            started = false;
        }
        finally
        {
            if (started)
                AbortDoc(dc);
            DeleteDC(dc);
        }
    }
}
