using System.ComponentModel;
using System.Runtime.InteropServices;

namespace NP2.Desktop;

// RAW jobs already contain printer commands. Let the selected queue pass them through unchanged.
internal static class WindowsPrinter
{
    private const string Spooler = "winspool.drv";

    [StructLayout(LayoutKind.Sequential)]
    private struct PrinterInfo
    {
        internal nint Name;
        internal nint Server;
        internal uint Attributes;
    }

    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    private struct DocumentInfo
    {
        internal string Title;
        internal string? Output;
        internal string DataType;
    }

    [DllImport(Spooler, EntryPoint = "EnumPrintersW", ExactSpelling = true, SetLastError = true)]
    private static extern bool EnumPrinters(uint flags, nint name, uint level, nint info, uint size, out uint needed,
                                            out uint count);

    [DllImport(Spooler, EntryPoint = "OpenPrinterW", ExactSpelling = true, CharSet = CharSet.Unicode,
               SetLastError = true)]
    private static extern bool OpenPrinter(string name, out nint handle, nint defaults);

    [DllImport(Spooler, EntryPoint = "StartDocPrinterW", ExactSpelling = true, SetLastError = true)]
    private static extern uint StartDocPrinter(nint printer, uint level, ref DocumentInfo document);

    [DllImport(Spooler, SetLastError = true)]
    private static extern bool WritePrinter(nint printer, byte[] data, uint size, out uint written);

    [DllImport(Spooler, SetLastError = true)]
    private static extern bool EndDocPrinter(nint printer);

    [DllImport(Spooler)]
    private static extern bool AbortPrinter(nint printer);

    [DllImport(Spooler)]
    private static extern bool ClosePrinter(nint printer);

    internal static string[] ListQueues()
    {
        const uint localAndConnected = 2 | 4;
        if (EnumPrinters(localAndConnected, 0, 4, 0, 0, out uint size, out _))
            return [];
        if (size == 0)
            throw new Win32Exception();
        nint buffer = Marshal.AllocHGlobal(checked((int)size));
        try
        {
            if (!EnumPrinters(localAndConnected, 0, 4, buffer, size, out _, out uint count))
                throw new Win32Exception();
            var names = new List<string>();
            int stride = Marshal.SizeOf<PrinterInfo>();
            for (int i = 0; i < count; i++)
            {
                var info = Marshal.PtrToStructure<PrinterInfo>(buffer + i * stride);
                if (Marshal.PtrToStringUni(info.Name) is { Length : > 0 } name)
                    names.Add(name);
            }
            return names.OrderBy(name => name).ToArray();
        }
        finally
        {
            Marshal.FreeHGlobal(buffer);
        }
    }

    internal static void Send(string queue, byte[] data)
    {
        if (!OpenPrinter(queue, out nint printer, 0))
            throw new Win32Exception();
        bool started = false;
        try
        {
            var document = new DocumentInfo { Title = "NP2 parallel port", DataType = "RAW", Output = null };
            if (StartDocPrinter(printer, 1, ref document) == 0)
                throw new Win32Exception();
            started = true;
            if (!WritePrinter(printer, data, (uint)data.Length, out uint written))
                throw new Win32Exception();
            if (written != data.Length)
                throw new IOException("The printer accepted only part of the job.");
            if (!EndDocPrinter(printer))
                throw new Win32Exception();
            started = false;
        }
        finally
        {
            if (started)
                AbortPrinter(printer);
            ClosePrinter(printer);
        }
    }
}
