using System.Globalization;
using Avalonia.Controls;

namespace NP2.Desktop;

internal sealed class MixerChannel(string key, string label, int value)
{
    internal string Key { get; } = key;
    public string Label { get; } = label;
    public double Level { get; set; } = Math.Min(value, 128);
}

internal partial class SettingsWindow
{
    private void LoadAudioOptions()
    {
        BeeperVolume.SelectedIndex = _file.Number("BEEP_vol") & 3;
        BeeperOffset.IsChecked = _file.Flag("NBEEPOFS");
        LoadSoundBoards(Convert.ToByte(_file["SNDboard"], 16));

        MixerChannel Channel(string key, string label) => new(key, label, _file.Number(key));
        MixerChannels.ItemsSource =
            new[] { Channel("volume_F", "FM"),  Channel("volume_S", "SSG"),    Channel("volume_A", "ADPCM"),
                    Channel("volume_P", "PCM"), Channel("volume_R", "Rhythm"), Channel("DAVOLUME", "CD-DA") };
    }

    private void LoadSoundBoards(int selected)
    {
        // SNDboard stores a SOUNDID from pccore.h, not the index in this list.
        void Board(int id, string label) => AddChoice(SoundBoard, label, id, id == selected);

        Board(0x00, "No sound board");
        Board(0x01, "PC-9801-14");
        Board(0x02, "PC-9801-26K");
        Board(0x04, "PC-9801-86");
        Board(0x06, "PC-9801-26K + 86");
        Board(0x14, "PC-9801-86 + Chibi-oto");
        Board(0x08, "PC-9801-118");
        Board(0x64, "PC-9801-86 + Mate-X PCM (B460)");
        Board(0x68, "PC-9801-86 + 118 (B460)");
        Board(0x60, "Mate-X PCM");
        Board(0x20, "Speak board");
        Board(0x24, "PC-9801-86 + Speak board");
        Board(0x40, "Spark board");
        if (_file.Flag("sound_px"))
        {
            Board(0x30, "Otomi x2");
            Board(0x50, "Otomi x2 + 86");
        }
        Board(0x32, "Sound Orchestra");
        Board(0x82, "Sound Orchestra-V");
        Board(0x22, "Little Orchestra L");
        Board(0x83, "Multimedia Orchestra");
        if (_file.Flag("sound_sb16"))
        {
            Board(0x41, "Sound Blaster 16");
            Board(0x44, "PC-9801-86 + Sound Blaster 16");
            Board(0x43, "Mate-X PCM + Sound Blaster 16");
            Board(0x45, "PC-9801-118 + Sound Blaster 16");
            Board(0x42, "PC-9801-86 + Mate-X PCM (B460) + Sound Blaster 16");
            Board(0x46, "PC-9801-86 + 118 (B460) + Sound Blaster 16");
        }
        Board(0x80, "AMD-98");
        Board(0x70, "WaveStar");
        if (SoundBoard.SelectedIndex < 0)
            Board(selected, $"Saved board (0x{selected:X2}, unavailable)");
    }

    private void SaveAudioOptions(Dictionary<string, string> options)
    {
        if (BeeperVolume.SelectedIndex >= 0 && BeeperVolume.SelectedIndex != (_file.Number("BEEP_vol") & 3))
            options["BEEP_vol"] = BeeperVolume.SelectedIndex.ToString(CultureInfo.InvariantCulture);
        options["NBEEPOFS"] = Flag(BeeperOffset);
        if (SoundBoard.SelectedItem is ComboBoxItem { Tag : int id })
            options["SNDboard"] = id.ToString("x2", CultureInfo.InvariantCulture);

        foreach (var channel in MixerChannels.Items.OfType<MixerChannel>())
        {
            // Leave out-of-range values from older profiles alone until the user moves the slider.
            int value = (int)Math.Round(channel.Level);
            if (value != Math.Min(_file.Number(channel.Key), 128))
                options[channel.Key] = value.ToString(CultureInfo.InvariantCulture);
        }
    }
}
