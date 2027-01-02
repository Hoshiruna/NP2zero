using System.Runtime.InteropServices;

namespace NP2.Desktop;

// Values match the slot kinds in np2_host.h.
internal enum HardDiskKind
{
    Absent = 0,
    Ide = 1,
    Sasi = 2,
    Scsi = 3,
    CdRom = 4,
    Disabled = 5
}

internal sealed record HardDiskSlot(int Address, HardDiskKind Kind, string Configured, string Mounted, bool Pending)
{
    internal bool IsDisk => Kind is HardDiskKind.Ide or HardDiskKind.Sasi or HardDiskKind.Scsi;
    internal bool IsCdRom => Kind == HardDiskKind.CdRom;
    internal bool ChangingDisc { get; private init; }
    internal string ? RejectedDisc { get; init; }
    internal bool Failed => RejectedDisc != null || (!Pending && !ChangingDisc && Configured != Mounted);

    internal string Label =>
        Kind switch { HardDiskKind.Sasi => $"SASI #{Address}", HardDiskKind.Scsi => $"SCSI #{Address - 0x20}",
                      HardDiskKind.CdRom => $"IDE #{Address} (CD-ROM)",
                      HardDiskKind.Disabled => $"IDE #{Address} (disabled)",
                      _ => $"IDE #{Address}" };

    internal static HardDiskSlot Read(int address, bool staged = false)
    {
        var kind = NativeHost.HardDisk(address, out var configured, out var mounted);
        var selected = Marshal.PtrToStringUTF8(configured) ?? string.Empty;
        var current = Marshal.PtrToStringUTF8(mounted) ?? string.Empty;
        return new HardDiskSlot(address, kind, selected, current,
                                staged && selected != current) { ChangingDisc =
                                                                     kind == HardDiskKind.CdRom && mounted == 0 };
    }

    internal static IReadOnlyList<HardDiskSlot> ReadAll()
    {
        var disks = new List<HardDiskSlot>();
        foreach (var address in new[] { 0, 1, 2, 3, 0x20, 0x21, 0x22, 0x23 })
        {
            var slot = Read(address);
            if (slot.Kind != HardDiskKind.Absent)
                disks.Add(slot);
        }
        return disks;
    }
}
