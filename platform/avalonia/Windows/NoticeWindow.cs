using Avalonia;
using Avalonia.Controls;
using Avalonia.Layout;
using Avalonia.Media;

namespace NP2.Desktop;

internal sealed class NoticeWindow : Window
{
    internal NoticeWindow(string title, string message)
    {
        Title = title;
        Width = 420;
        SizeToContent = SizeToContent.Height;
        CanResize = false;
        WindowStartupLocation = WindowStartupLocation.CenterOwner;
        var ok = new Button { Content = "OK",
            IsDefault = true,
            IsCancel = true,
            MinWidth = 80,
            HorizontalAlignment = HorizontalAlignment.Right,
            HorizontalContentAlignment = HorizontalAlignment.Center };
        ok.Click += (_, _) => Close();
        Content = new StackPanel { Margin = new Thickness(18),
            Spacing = 16,
            Children = {
                new ScrollViewer { MaxHeight = 240,
                    HorizontalScrollBarVisibility = Avalonia.Controls.Primitives.ScrollBarVisibility.Disabled,
                    Content = new SelectableTextBlock { Text = message, TextWrapping = TextWrapping.Wrap } },
                ok
            } };
    }
}
