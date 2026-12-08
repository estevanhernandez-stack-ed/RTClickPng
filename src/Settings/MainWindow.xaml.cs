using System;
using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Windows;
using System.Windows.Interop;
using RTClickPng.Settings.Services;
using RTClickPng.Shared;

namespace RTClickPng.Settings;

public partial class MainWindow : Window
{
    private readonly SettingsService _service = new();
    private SettingsSchema _current = new();
    private bool _loaded;

    public MainWindow()
    {
        InitializeComponent();
        try
        {
            _current = _service.Read();
            ShowJpegToggle.IsChecked = _current.ShowJpegVariants;
            ConfirmOverwriteToggle.IsChecked = _current.ConfirmBeforeOverwrite;
            ReminderToggle.IsChecked = _current.ShowMainMenuReminder;
            StatusText.Text = Paths.SettingsJsonPath;
            _loaded = true;
            RefreshPlacement();
            Activated += (_, _) => RefreshPlacement();
        }
        catch (System.Exception ex)
        {
            App.LogFailure("MainWindow/ctor", ex);
            throw;
        }
    }

    protected override void OnSourceInitialized(EventArgs e)
    {
        base.OnSourceInitialized(e);
        var hwnd = new WindowInteropHelper(this).Handle;
        if (hwnd == IntPtr.Zero) return;

        // Dark caption glyphs (min/max/close) + dark system accents.  Available on Win10 19041+.
        int useDark = 1;
        _ = DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, ref useDark, sizeof(int));

        // Caption, caption-text, and border colors.  Win11 22000+ attributes (we target 22621).
        int caption = Bgr(0x0F, 0x1F, 0x31);   // #0F1F31 — matches window body
        _ = DwmSetWindowAttribute(hwnd, DWMWA_CAPTION_COLOR, ref caption, sizeof(int));
        _ = DwmSetWindowAttribute(hwnd, DWMWA_BORDER_COLOR, ref caption, sizeof(int));

        int text = Bgr(0xE6, 0xEB, 0xF3);      // #E6EBF3 — matches body text
        _ = DwmSetWindowAttribute(hwnd, DWMWA_TEXT_COLOR, ref text, sizeof(int));
    }

    // DWM uses COLORREF (0x00BBGGRR) — pack R,G,B bytes into the low 24 bits in BGR order.
    private static int Bgr(byte r, byte g, byte b) => (b << 16) | (g << 8) | r;

    private const int DWMWA_USE_IMMERSIVE_DARK_MODE = 20;
    private const int DWMWA_BORDER_COLOR = 34;
    private const int DWMWA_CAPTION_COLOR = 35;
    private const int DWMWA_TEXT_COLOR = 36;

    [DllImport("dwmapi.dll", ExactSpelling = true)]
    private static extern int DwmSetWindowAttribute(IntPtr hwnd, int attr, ref int value, int size);

    private void OnShowJpegToggled(object sender, RoutedEventArgs e)
    {
        if (!_loaded) return;
        _current.ShowJpegVariants = ShowJpegToggle.IsChecked == true;
        _service.Write(_current);
    }

    private void OnConfirmOverwriteToggled(object sender, RoutedEventArgs e)
    {
        if (!_loaded) return;
        _current.ConfirmBeforeOverwrite = ConfirmOverwriteToggle.IsChecked == true;
        _service.Write(_current);
    }

    private void OnReminderToggled(object sender, RoutedEventArgs e)
    {
        if (!_loaded) return;
        _current.ShowMainMenuReminder = ReminderToggle.IsChecked == true;
        _service.Write(_current);
    }

    private void RefreshPlacement()
    {
        try
        {
            switch (MenuPlacementReader.Current())
            {
                case MenuPlacement.Demoted:
                    NoticeTitle.Text = "Windows moved Right Click to PNG into App extensions.";
                    NoticeBody.Text = "Turn it on under App extensions to bring it back to the main right-click menu.";
                    ReminderRow.Visibility = Visibility.Visible;
                    NoticePanel.Visibility = Visibility.Visible;
                    break;
                case MenuPlacement.ExtensionsHidden:
                    NoticeTitle.Text = "Windows is hiding app extensions.";
                    NoticeBody.Text = "Turn on the App extensions submenu, or turn on Right Click to PNG, to see it in the right-click menu.";
                    ReminderRow.Visibility = Visibility.Collapsed;
                    NoticePanel.Visibility = Visibility.Visible;
                    break;
                default:
                    NoticePanel.Visibility = Visibility.Collapsed;
                    break;
            }
        }
        catch
        {
            NoticePanel.Visibility = Visibility.Collapsed;
        }
    }

    private void OnOpenMenuSettingsClicked(object sender, RoutedEventArgs e)
    {
        try
        {
            Process.Start(new ProcessStartInfo("ms-settings:personalization-contextmenu") { UseShellExecute = true });
        }
        catch
        {
        }
    }
}
