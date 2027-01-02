using Avalonia.Controls;

namespace NP2.Desktop;

public partial class MainMenuView
{
    internal event Action<int, string>? FloppySelected;

    private void SelectFloppy(int drive, string path)
    {
        Bar.Close();
        FloppySelected?.Invoke(drive, path);
    }

    private sealed class FloppyMenu
    {
        private const int Limit = 20;
        private readonly MenuItem _menu;
        private readonly MenuItem _eject;
        private readonly Action<string> _select;
        private readonly int _fixedItems;
        private SettingsFile? _profile;
        private string? _image;
        private CancellationTokenSource? _scan;

        internal FloppyMenu(MenuItem menu, MenuItem eject, Action<string> select)
        {
            _menu = menu;
            _eject = eject;
            _select = select;
            _fixedItems = menu.Items.Count;
            menu.PropertyChanged += (_, args) =>
            {
                if (args.Property != MenuItem.IsSubMenuOpenProperty)
                    return;
                if (menu.IsSubMenuOpen)
                    RefreshFolder();
                else
                    _scan?.Cancel();
            };
            menu.DetachedFromVisualTree += (_, _) => _scan?.Cancel();
        }

        internal void Update(SettingsFile? settings, string? path)
        {
            _menu.IsVisible = path != null;
            _eject.IsEnabled = !string.IsNullOrEmpty(path);
            _eject.Header = string.IsNullOrEmpty(path) ? "_Eject" : "_Eject " + Label(path);
            ToolTip.SetTip(_eject, path);
            var profile = settings?.ListFloppyFolder == true ? settings : null;
            if (_profile == profile && _image == path)
                return;
            _profile = profile;
            _image = path;
            RefreshFolder();
        }

        private static string Label(string path) => Path.GetFileName(path).Replace("_", "__");

        private async void RefreshFolder()
        {
            _scan?.Cancel();
            while (_menu.Items.Count > _fixedItems)
                _menu.Items.RemoveAt(_menu.Items.Count - 1);
            if (!_menu.IsSubMenuOpen || _profile == null || string.IsNullOrEmpty(_image))
                return;

            var profile = _profile;
            string image = _image;
            string baseDirectory = Path.GetDirectoryName(profile.FilePath)!;
            using var scan = new CancellationTokenSource(TimeSpan.FromSeconds(3));
            _scan = scan;
            try
            {
                string current = Path.GetFullPath(image, baseDirectory);
                var paths = await Task.Run(() => NearbyImages(current, scan.Token), scan.Token);
                if (scan.IsCancellationRequested || !_menu.IsSubMenuOpen || !profile.ListFloppyFolder ||
                    paths.Length == 0)
                    return;
                string folder = Path.GetDirectoryName(current)!;
                string label = Label(folder);
                _menu.Items.Add(new Separator());
                _menu.Items.Add(new MenuItem { Header = label.Length == 0 ? folder : label, IsEnabled = false });
                foreach (string path in paths)
                {
                    bool mounted = PathComparer.Equals(current, path);
                    var item = new MenuItem { Header = Label(path), ToggleType = MenuItemToggleType.CheckBox,
                                              IsChecked = mounted, IsEnabled = !mounted };
                    ToolTip.SetTip(item, path);
                    item.Click += (_, args) =>
                    {
                        args.Handled = true;
                        if (_profile == profile && _image == image && profile.ListFloppyFolder)
                            _select(path);
                    };
                    _menu.Items.Add(item);
                }
            }
            catch (Exception ex) when (ex is OperationCanceledException or IOException or UnauthorizedAccessException or
                                           ArgumentException or NotSupportedException)
            {
                // Open and Eject remain available if the disk folder is offline.
            }
            finally
            {
                if (_scan == scan)
                    _scan = null;
            }
        }

        private static readonly StringComparer PathComparer =
            OperatingSystem.IsWindows() ? StringComparer.OrdinalIgnoreCase : StringComparer.Ordinal;

        private static string[] NearbyImages(string image, CancellationToken token)
        {
            string extension = Path.GetExtension(image);
            if (extension.Length == 0 || Path.GetDirectoryName(image) is not {} folder)
                return [];
            var files = new List<string>();
            foreach (string path in Directory.EnumerateFiles(folder))
            {
                token.ThrowIfCancellationRequested();
                if (extension.Equals(Path.GetExtension(path), StringComparison.OrdinalIgnoreCase))
                    files.Add(path);
            }
            files.Sort(CompareNames);
            int current = files.FindIndex(path => PathComparer.Equals(path, image));
            int start = Math.Clamp(current - Limit / 2, 0, Math.Max(0, files.Count - Limit));
            return files.Skip(start).Take(Limit).ToArray();
        }

        // Win32 orders disk2 before disk02 and disk10. Compare digits without overflowing an integer.
        private static int CompareNames(string left, string right)
        {
            var a = Path.GetFileName(left.AsSpan());
            var b = Path.GetFileName(right.AsSpan());
            while (!a.IsEmpty && !b.IsEmpty)
            {
                if (char.IsAsciiDigit(a[0]) && char.IsAsciiDigit(b[0]))
                {
                    int i = 1, j = 1;
                    while (i < a.Length && char.IsAsciiDigit(a[i]))
                        i++;
                    while (j < b.Length && char.IsAsciiDigit(b[j]))
                        j++;
                    var x = a[..i].TrimStart('0');
                    var y = b[..j].TrimStart('0');
                    if (x.Length != y.Length)
                        return x.Length.CompareTo(y.Length);
                    int number = x.SequenceCompareTo(y);
                    if (number != 0 || i != j)
                        return number != 0 ? number : i.CompareTo(j);
                    a = a[i..];
                    b = b[j..];
                    continue;
                }
                char first = char.ToLowerInvariant(a[0]), second = char.ToLowerInvariant(b[0]);
                if (first != second)
                    return first == '.' ? -1 : second == '.' ? 1 : first.CompareTo(second);
                a = a[1..];
                b = b[1..];
            }
            return a.Length != b.Length ? a.Length.CompareTo(b.Length) : string.CompareOrdinal(left, right);
        }
    }
}
