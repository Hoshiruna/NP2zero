using System.Globalization;
using Avalonia.Controls;
using Avalonia.Interactivity;

namespace NP2.Desktop;

internal partial class CalendarWindow : Window
{
    private readonly EmulatorSession _session;

    internal CalendarWindow(EmulatorSession session)
    {
        InitializeComponent();
        _session = session;
        var current = session.ReadCalendar();
        HostClock.IsChecked = current.Real;
        VirtualClock.IsChecked = !current.Real;
        DateField.Text = current.Date.ToString("0000-00-00", CultureInfo.InvariantCulture);
        TimeField.Text = current.Time.ToString("00:00:00", CultureInfo.InvariantCulture);
    }

    private void OnNow(object? sender, RoutedEventArgs args)
    {
        var now = DateTime.Now;
        DateField.Text = now.ToString("yyyy-MM-dd", CultureInfo.InvariantCulture);
        TimeField.Text = now.ToString("HH:mm:ss", CultureInfo.InvariantCulture);
        ErrorText.IsVisible = false;
    }

    private void OnApply(object? sender, RoutedEventArgs args)
    {
        bool real = HostClock.IsChecked == true;
        DateTime value = default;
        string dateTime = $"{DateField.Text?.Trim()} {TimeField.Text?.Trim()}";
        if (!real && (!DateTime.TryParseExact(dateTime, "yyyy-MM-dd HH:mm:ss", CultureInfo.InvariantCulture,
                                              DateTimeStyles.None, out value) ||
                      value.Year is < 1980 or > 2079))
        {
            ErrorText.Text = "Enter a valid date and time between 1980 and 2079.";
            ErrorText.IsVisible = true;
            return;
        }
        if (_session.SetCalendar(real, value) is string error)
        {
            ErrorText.Text = error;
            ErrorText.IsVisible = true;
            return;
        }
        Close();
    }

    private void OnCancel(object? sender, RoutedEventArgs args) => Close();
}
