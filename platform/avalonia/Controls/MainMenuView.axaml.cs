using Avalonia.Controls;
using Avalonia.Interactivity;

namespace NP2.Desktop;

internal enum MenuCommand
{
    Reset,
    Pause,
    Configure,
    LoadConfig,
    Exit,
    Windowed,
    Fullscreen,
    Normal,
    Left,
    Right,
    NoWait,
    Frame1,
    Frame2,
    Frame3,
    Frame4,
    DisplaySettings,
    MouseCapture,
    AudioSettings,
    JoystickSettings,
    About
}

public partial class MainMenuView : UserControl
{
    internal event Action<MenuCommand>? Invoked;
    internal event Action<bool>? ActiveChanged;
    internal bool IsMenuOpen => Bar.IsOpen;

    public MainMenuView()
    {
        InitializeComponent();
        Bar.Opened += (_, _) => ActiveChanged?.Invoke(true);
        Bar.Closed += (_, _) => ActiveChanged?.Invoke(false);
    }

    internal void ToggleMenu()
    {
        if (Bar.IsOpen)
            Bar.Close();
        else
        {
            Bar.Open();
            Emulate.Focus();
            Emulate.IsSubMenuOpen = true;
        }
    }

    private void OnCommand(object? sender, RoutedEventArgs args)
    {
        if (sender is MenuItem { Tag : string name } && Enum.TryParse<MenuCommand>(name, out var command))
        {
            args.Handled = true;
            Bar.Close();
            Invoked?.Invoke(command);
        }
    }

    internal void SetMachine(bool ia32)
    {
        IDE0.IsVisible = IDE1.IsVisible = IDE2.IsVisible = IDE3.IsVisible = IdeOptions.IsVisible = ia32;
        SASI0.IsVisible = SASI1.IsVisible = !ia32;
    }

    internal void UpdateChecks(EmulatorSession session)
    {
        PauseItem.IsChecked = session.State == SessionState.Paused;
        WindowedItem.IsChecked = !session.Fullscreen;
        FullscreenItem.IsChecked = session.Fullscreen;
        NormalItem.IsChecked = session.Rotation == 0;
        LeftItem.IsChecked = session.Rotation == 1;
        RightItem.IsChecked = session.Rotation == 2;
        NoWaitItem.IsChecked = session.NoWait;
        Frame1Item.IsChecked = session.Interval == 1;
        Frame2Item.IsChecked = session.Interval == 2;
        Frame3Item.IsChecked = session.Interval == 3;
        Frame4Item.IsChecked = session.Interval == 4;
        MouseCaptureItem.IsChecked = session.Capture;
    }
}
