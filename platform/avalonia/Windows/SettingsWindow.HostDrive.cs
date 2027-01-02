using System.Globalization;
using Avalonia.Interactivity;
using Avalonia.Platform.Storage;

namespace NP2.Desktop;

internal partial class SettingsWindow
{
    // DOS HOSTDRV always permits reads. Only write and delete are optional.
    private const int HostReadAccess = 1;
    private const int HostWriteAccess = 2;
    private const int HostDeleteAccess = 4;

    private bool HostDriveConfigured => _file.Flag("use_hdrv") && _file["hdrvroot"].Length != 0;

    private void LoadHostDriveOptions()
    {
        HostDrivePage.IsVisible = _file.SupportsHostDrive;
        if (!_file.SupportsHostDrive)
            return;

        HostDriveEnabled.IsChecked = HostDriveConfigured;
        HostFolder.Text = _file["hdrvroot"];
        int access = _file.Number("hdrv_acc");
        HostWrite.IsChecked = (access & HostWriteAccess) != 0;
        HostDelete.IsChecked = (access & HostDeleteAccess) != 0;
        HostFolder.TextChanging += (_, _) =>
        {
            HostWrite.IsChecked = false;
            HostDelete.IsChecked = false;
        };
    }

    private async void OnBrowseHostFolder(object? sender, RoutedEventArgs args)
    {
        SaveErrorPanel.IsVisible = false;
        try
        {
            var folders = await StorageProvider.OpenFolderPickerAsync(
                new FolderPickerOpenOptions { Title = "Choose a folder to share", AllowMultiple = false });
            if (folders.Count == 0)
                return;
            using var folder = folders[0];
            HostFolder.Text = folder.TryGetLocalPath() ?? throw new IOException("Choose a local folder.");
        }
        catch (Exception ex)
        {
            SaveError.Text = $"Could not select a shared folder. {ex.Message}";
            SaveErrorPanel.IsVisible = true;
        }
    }

    private void SaveHostDriveOptions(Dictionary<string, string> options)
    {
        if (!_file.SupportsHostDrive)
            return;

        if (HostDriveEnabled.IsChecked != true)
        {
            if (HostDriveConfigured)
                options["use_hdrv"] = "false";
            return;
        }

        string folder = HostFolder.Text ?? "";
        if (!HostDriveConfigured || folder != _file["hdrvroot"])
        {
            try
            {
                _file.ValidateHostFolder(folder);
            }
            catch (InvalidDataException)
            {
                Pages.SelectedItem = HostDrivePage;
                HostFolder.Focus();
                throw;
            }
            options["use_hdrv"] = "true";
            options["hdrvroot"] = folder;
        }

        int access = _file.Number("hdrv_acc") & ~(HostWriteAccess | HostDeleteAccess);
        if (folder != _file["hdrvroot"])
            access |= HostReadAccess;
        if (HostWrite.IsChecked == true)
            access |= HostWriteAccess;
        if (HostDelete.IsChecked == true)
            access |= HostDeleteAccess;
        options["hdrv_acc"] = access.ToString(CultureInfo.InvariantCulture);
    }
}
