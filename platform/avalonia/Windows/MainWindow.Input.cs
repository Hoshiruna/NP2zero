using System.Runtime.InteropServices;
using Avalonia.Controls;
using Avalonia.Input;
using Avalonia.Input.Platform;
using Avalonia.Platform.Storage;
using Avalonia.Threading;

namespace NP2.Desktop;

public partial class MainWindow
{
    private sealed record FileDrop(string[] Paths, bool Reset);

    private void RegisterDesktopInput()
    {
        DragDrop.AddDragOverHandler(this, OnDragOver);
        DragDrop.AddDropHandler(this, OnDrop);
        _session.PasteFailed += error => Dispatcher.UIThread.Post(() => ShowPasteError(error));
        if (OperatingSystem.IsWindows())
            Win32Properties.AddWndProcHookCallback(this, FilterWindowMessages);
    }

    private async void ShowPasteError(string error)
    {
        if (_closing || _exiting || _modal)
            return;
        _modal = true;
        try
        {
            await ShowCommandErrorAsync("Paste stopped", error);
        }
        finally
        {
            _dialog = null;
            _modal = false;
            RestoreFocus();
        }
    }

    [LibraryImport("user32.dll")]
    private static partial short GetKeyState(int key);

    private nint FilterWindowMessages(nint hwnd, uint message, nint wParam, nint lParam, ref bool handled)
    {
        if (HandleWindowMove(message, lParam))
        {
            handled = true;
            return 1;
        }
        // The child HWND can forward Alt+F4 to the parent even when SDL doesn't request a close.
        const int systemCommand = 0x0112, close = 0xf060, alt = 0x12, f4 = 0x73;
        if (message == systemCommand && (wParam & 0xfff0) == close && _session.State != SessionState.Stopped &&
            (_session.ShortcutMask & 2) == 0 && GetKeyState(alt) < 0 && GetKeyState(f4) < 0)
            handled = true;
        return 0;
    }

    private async Task CopyToClipboardAsync(MenuCommand command)
    {
        try
        {
            var clipboard = Clipboard ?? throw new IOException("The clipboard is unavailable.");
            if (command == MenuCommand.CopyText)
                await clipboard.SetTextAsync(_session.CopyScreenText());
            else
            {
                var source = command == MenuCommand.CopyWab ? ScreenSource.Wab : ScreenSource.Pc98;
                var image = _session.CopyScreenImage(source);
                try
                {
                    // The clipboard can request pixels later, when another application pastes.
                    await clipboard.SetBitmapAsync(image);
                }
                catch
                {
                    image.Dispose();
                    throw;
                }
            }
            await clipboard.FlushAsync();
        }
        catch (Exception ex)
        {
            await ShowCommandErrorAsync("Copy to clipboard", NativeHost.LoadError(ex) ?? ex.Message);
        }
    }

    private async Task RunInputCommandAsync(MenuCommand command, SettingsFile settings)
    {
        try
        {
            if (command == MenuCommand.SendCtrlAltDel)
            {
                if (_session.SendCtrlAltDel() is string error)
                    await ShowCommandErrorAsync("Send Ctrl+Alt+Del", error);
                return;
            }
            if (command == MenuCommand.Paste)
            {
                if (_session.Pasting)
                {
                    _session.SetPaste(null);
                    return;
                }
                if (Clipboard == null)
                    throw new IOException("The clipboard is unavailable.");
                string? text = await Clipboard.TryGetTextAsync();
                if (!_closing && !_exiting && _session.Settings == settings)
                    _session.SetPaste(new ClipboardPaste(text ?? "", settings.Number("knjpaste")));
                return;
            }

            int mask = _session.ShortcutMask;
            bool allowDrop = _session.AllowDrop;
            if (command == MenuCommand.AllowDrop)
            {
                allowDrop = !allowDrop;
                settings.Save(new() { ["DRAGDROP"] = allowDrop ? "true" : "false" });
            }
            else
            {
                mask ^= command == MenuCommand.AltEnter ? 1 : 2;
                settings.Save(new() { ["shortcut"] = mask.ToString("x2") });
            }
            _session.UpdateInputOptions(mask, allowDrop);
        }
        catch (Exception ex)
        {
            Menus.UpdateChecks(_session);
            await ShowCommandErrorAsync(command == MenuCommand.Paste ? "Paste clipboard text" : "Input settings",
                                        ex.Message);
        }
    }

    private void OnDragOver(object? sender, DragEventArgs args)
    {
        bool ready = !_modal && !_closing && !_exiting && !Menus.IsMenuOpen && _session.State != SessionState.Stopped &&
                     _session.AllowDrop;
        args.DragEffects = ready && args.DataTransfer.Contains(DataFormat.File)
                               ? args.DragEffects & DragDropEffects.Copy
                               : DragDropEffects.None;
        args.Handled = true;
    }

    private void OnDrop(object? sender, DragEventArgs args)
    {
        OnDragOver(sender, args);
        if (args.DragEffects == DragDropEffects.None)
            return;
        var items = args.DataTransfer.TryGetFiles();
        if (items == null || items.Length == 0)
        {
            args.DragEffects = DragDropEffects.None;
            return;
        }

        var paths = items.Select(item => item is IStorageFile ? item.TryGetLocalPath() ?? "" : "").ToArray();
        var drop = new FileDrop(paths, args.KeyModifiers.HasFlag(KeyModifiers.Shift));
        var settings = _session.Settings;
        // Finish the platform drop callback before restarting a machine or opening a dialog.
        Dispatcher.UIThread.Post(() =>
                                 {
                                     if (!_closing && !_exiting && !_modal && _session.Settings == settings &&
                                         _session.AllowDrop)
                                         ShowCommandDialog(MenuCommand.DropFiles, null, 0, drop);
                                 });
    }

    private static bool Matches(string path, FilePickerFileType type) =>
        type.Patterns?.Contains("*" + Path.GetExtension(path), StringComparer.OrdinalIgnoreCase) == true;

    private async Task OpenDropAsync(FileDrop drop)
    {
        const string title = "Open dropped files";
        try
        {
            if (drop.Paths.Any(string.IsNullOrEmpty))
                throw new IOException("Drop local files only. Folders and unavailable files cannot be opened.");
            string first = drop.Paths[0];
            if (drop.Paths.Length == 1 && Matches(first, VmConfigurations))
            {
                await LoadConfigurationAsync(first, confirmRestart: true);
                return;
            }

            if (drop.Reset && _session.Settings?.ConfirmActions == true && !await ConfirmResetAsync())
                return;
            ApplyDiskChanges(drop.Paths, startup: false);
            if (drop.Reset && !_closing && !_exiting)
                _session.Reset();
        }
        catch (IOException ex)
        {
            await ShowCommandErrorAsync(title, ex.Message);
        }
    }

    private void ApplyDiskChanges(string[] paths, bool startup)
    {
        foreach (var (path, change) in PlanDiskChanges(paths, startup))
        {
            if (_closing || _exiting)
                return;
            if (change() is string error)
                throw new IOException($"{Path.GetFileName(path)}: {error}");
        }
    }

    private List<(string Path, Func<string?> Change)> PlanDiskChanges(string[] paths, bool startup)
    {
        var changes = new List<(string, Func<string?>)>();
        var floppies = new Queue<int>();
        for (int drive = 0; drive < _session.Floppies.Count; drive++)
            if (_session.Floppies[drive] != null)
                floppies.Enqueue(drive);
        var disks = _session.HardDisks;
        var ide = new Queue<HardDiskSlot>(disks.Where(d => d.Kind is HardDiskKind.Ide or HardDiskKind.Sasi));
        var scsi = new Queue<HardDiskSlot>(disks.Where(d => d.Kind == HardDiskKind.Scsi));
        var cd = new Queue<HardDiskSlot>(disks.Where(d => d.IsCdRom));
        bool changingDisc = disks.Any(d => d.ChangingDisc);
        foreach (string path in paths)
        {
            if (!File.Exists(path))
                throw new IOException($"Cannot open disk image: {path}");
            if (Matches(path, VmConfigurations))
                throw new IOException("Drop a VM configuration by itself.");
            if (Matches(path, FloppyImages))
            {
                if (!floppies.TryDequeue(out int drive))
                    throw new IOException("There are not enough floppy drives for these images.");
                changes.Add((path, () => _session.ChangeFloppy(drive, path)));
                continue;
            }
            if (Matches(path, CdImages))
            {
                if (!cd.TryDequeue(out var slot))
                    throw new IOException("No CD-ROM drive is available for this image.");
                if (changingDisc)
                    throw new IOException("Wait for the current disc change to finish, then drop one CD at a time.");
                // The core queues only one live disc swap. Before the first frame, an
                // explicit eject lets every configured CD drive load its image immediately.
                if (startup && slot.Mounted.Length != 0)
                    changes.Add((path, () => _session.ChangeCdRom(slot.Address, null)));
                changingDisc = !startup && slot.Mounted.Length != 0;
                changes.Add((path, () => _session.ChangeCdRom(slot.Address, path)));
                continue;
            }

            var targets = Matches(path, IdeImages) ? ide : Matches(path, ScsiImages) ? scsi : null;
            if (targets == null)
                throw new IOException($"Unsupported file: {Path.GetFileName(path)}");
            if (!targets.TryDequeue(out var disk))
                throw new IOException($"No matching hard disk slot for {Path.GetFileName(path)}.");
            changes.Add((path, () => _session.ChangeHardDisk(disk.Address, path)));
        }
        return changes;
    }
}
