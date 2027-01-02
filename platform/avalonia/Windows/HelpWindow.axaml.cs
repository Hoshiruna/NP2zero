using Avalonia.Controls;
using Avalonia.Interactivity;

namespace NP2.Desktop;

public partial class HelpWindow : Window
{
    public HelpWindow() => InitializeComponent();

    private void OnClose(object? sender, RoutedEventArgs args) => Close();
}
