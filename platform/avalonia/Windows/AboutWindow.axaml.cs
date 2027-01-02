using Avalonia.Controls;
using Avalonia.Interactivity;

namespace NP2.Desktop;

public partial class AboutWindow : Window
{
    public AboutWindow() => InitializeComponent();

    private void OnClose(object? sender, RoutedEventArgs args) => Close();
}
