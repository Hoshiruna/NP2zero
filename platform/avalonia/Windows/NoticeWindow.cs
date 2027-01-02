using Avalonia;
using Avalonia.Controls;
using Avalonia.Layout;
using Avalonia.Media;

namespace NP2.Desktop;

internal sealed class NoticeWindow : Window
{
    internal NoticeWindow(string title, string message, string? confirm = null)
    {
        Title = title;
        Width = 420;
        SizeToContent = SizeToContent.Height;
        CanResize = false;
        WindowStartupLocation = WindowStartupLocation.CenterOwner;
        var buttons = new StackPanel { Orientation = Orientation.Horizontal, Spacing = 8,
                                       HorizontalAlignment = HorizontalAlignment.Right };
        if (confirm != null)
        {
            var accept = new Button { Content = confirm, MinWidth = 80,
                                      HorizontalContentAlignment = HorizontalAlignment.Center };
            accept.Click += (_, _) => Close(true);
            buttons.Children.Add(accept);
        }
        var dismiss = new Button { Content = confirm == null ? "OK" : "Cancel", IsDefault = true, IsCancel = true,
                                   MinWidth = 80, HorizontalContentAlignment = HorizontalAlignment.Center };
        dismiss.Click += (_, _) => Close();
        buttons.Children.Add(dismiss);
        Content = new StackPanel {
            Margin = new Thickness(18), Spacing = 16,
            Children = { new ScrollViewer {
                            MaxHeight = 240,
                            HorizontalScrollBarVisibility = Avalonia.Controls.Primitives.ScrollBarVisibility.Disabled,
                            Content = new SelectableTextBlock { Text = message, TextWrapping = TextWrapping.Wrap }
                        },
                         buttons }
        };
    }
}
