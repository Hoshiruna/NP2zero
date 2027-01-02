using System.Globalization;
using Avalonia.Controls;

namespace NP2.Desktop;

public partial class VideoFiltersView : UserControl
{
    private readonly List<StackPanel> _profiles = [];
    private readonly List<FilterStageEditor> _stages = [];

    public VideoFiltersView() => InitializeComponent();

    internal void LoadProfiles(SettingsFile file)
    {
        EnableFilters.IsChecked = file.Flag("vf1_enable");

        // Keep each profile's draft, but leave stages past its configured output untouched.
        for (int p = 0; p < file.Number("vf1_pcount"); p++)
        {
            var panel = new StackPanel { Spacing = 8 };
            int count = Math.Min(file.Number($"vf1_p{p}_fc"), file.Number($"vf1_p{p}_fno") + 1);
            if (count == 0)
                panel.Children.Add(new TextBlock { Text = "This profile has no filter stages." });
            for (int stage = 0; stage < count; stage++)
            {
                var editor = new FilterStageEditor(file, p, stage);
                _stages.Add(editor);
                panel.Children.Add(editor.View);
            }
            _profiles.Add(panel);
        }
        ActiveProfile.ItemsSource = Enumerable.Range(1, _profiles.Count).ToArray();
        ActiveProfile.SelectionChanged += (_, _) =>
        {
            if (ActiveProfile.SelectedIndex >= 0)
                StageList.Content = _profiles[ActiveProfile.SelectedIndex];
        };
        ActiveProfile.SelectedIndex = file.Number("vf1_pno");
    }

    internal void ReadOptions(Dictionary<string, string> options)
    {
        options["vf1_enable"] = EnableFilters.IsChecked == true ? "true" : "false";
        options["vf1_pno"] = ActiveProfile.SelectedIndex.ToString(CultureInfo.InvariantCulture);
        foreach (var stage in _stages)
        {
            if (!stage.TryRead(options, out string error))
            {
                ActiveProfile.SelectedIndex = stage.Profile;
                throw new InvalidDataException(error);
            }
        }
    }
}
