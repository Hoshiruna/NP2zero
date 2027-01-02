using System.Globalization;

namespace NP2.Desktop;

internal sealed partial class EmulatorSession
{
    internal void SaveVideoFilters(SettingsFile file, Dictionary<string, string> changes)
    {
        if (_inCall || State != SessionState.Paused || Settings != file || !file.SupportsVideoFilters)
            throw new InvalidOperationException("Video filters require a paused session.");

        void Apply(bool edited)
        {
            string Value(string key) => edited ? changes.GetValueOrDefault(key, file[key]) : file[key];
            int profile = int.Parse(Value("vf1_pno"), CultureInfo.InvariantCulture);
            // The native ABI always takes the full [profile][stage][8] array, including unused slots.
            var values = new uint[3 * 3 * 8];
            for (int p = 0; p < 3; p++)
            {
                for (int stage = 0; stage < 3; stage++)
                {
                    string[] row = Value($"vf1_p{p}_p{stage}").Split(',');
                    if (row.Length != 8)
                        throw new InvalidDataException("Each filter must have eight values.");
                    for (int i = 0; i < row.Length; i++)
                        values[(p * 3 + stage) * 8 + i] = uint.Parse(row[i], CultureInfo.InvariantCulture);
                }
            }
            int enabled = Value("vf1_enable") == "true" ? 1 : 0;
            if (NativeHost.SetVideoFilter(enabled, profile, values, values.Length) != HostResult.Ok)
                throw new InvalidOperationException(NativeHost.CopyError());
        }

        Apply(edited: true);
        try
        {
            file.Save(changes);
        }
        catch
        {
            // A failed write must leave Cancel free to discard the edits.
            Apply(edited: false);
            throw;
        }
    }
}
