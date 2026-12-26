#include "pch.h"
#include "OverlayHud.h"
#include "UiTheme.h"

#include <cmath>
#include <commctrl.h>
#include <microsoft.ui.xaml.window.h>

using namespace winrt;
using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;
using namespace winrt::Microsoft::UI::Windowing;

OverlayHud::OverlayHud()
{
    m_window = Window();
    m_window.Title(L"GProControl HUD");
    check_hresult(m_window.as<IWindowNative>()->get_WindowHandle(&m_hwnd));
    m_appWindow = m_window.AppWindow();
    if (auto presenter = m_appWindow.Presenter().try_as<OverlappedPresenter>())
    {
        presenter.SetBorderAndTitleBar(false, false);
        presenter.IsResizable(false);
        presenter.IsMaximizable(false);
        presenter.IsMinimizable(false);
        presenter.IsAlwaysOnTop(true);
    }
    auto style = GetWindowLongPtrW(m_hwnd, GWL_EXSTYLE);
    SetWindowLongPtrW(m_hwnd, GWL_EXSTYLE, (style | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT) & ~WS_EX_APPWINDOW);
    SetWindowSubclass(m_hwnd, &OverlayHud::FrameProc, 1, reinterpret_cast<DWORD_PTR>(this));
    SetWindowPos(m_hwnd, nullptr, 0, 0, 0, 0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    DWM_WINDOW_CORNER_PREFERENCE corner = DWMWCP_ROUND;
    DwmSetWindowAttribute(m_hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &corner, sizeof(corner));
    COLORREF borderColor = DWMWA_COLOR_NONE;
    DwmSetWindowAttribute(m_hwnd, DWMWA_BORDER_COLOR, &borderColor, sizeof(borderColor));

    StackPanel root;
    root.Padding({ 20, 12, 20, 12 });
    root.Background(Ui::Brush(Ui::Rgba(0, 0, 0, 0)));
    root.VerticalAlignment(VerticalAlignment::Center);
    root.Spacing(4);

    m_title = TextBlock();
    m_title.Text(L"小米显示器");
    m_title.FontSize(13);
    m_title.FontWeight(winrt::Windows::UI::Text::FontWeights::SemiBold());
    root.Children().Append(m_title);

    m_volumeRow = Grid();
    m_volumeRow.ColumnSpacing(14);
    for (auto width : { GridLength{ 24, GridUnitType::Pixel }, GridLength{ 1, GridUnitType::Star }, GridLength{ 30, GridUnitType::Pixel } })
    {
        ColumnDefinition column;
        column.Width(width);
        m_volumeRow.ColumnDefinitions().Append(column);
    }
    m_icon = FontIcon();
    m_icon.FontSize(20);
    m_icon.FontFamily(Media::FontFamily(L"Segoe Fluent Icons"));
    m_icon.VerticalAlignment(VerticalAlignment::Center);
    m_volumeRow.Children().Append(m_icon);

    m_slider = Slider();
    m_slider.Minimum(0);
    m_slider.StepFrequency(1);
    m_slider.IsThumbToolTipEnabled(false);
    m_slider.IsTabStop(false);
    m_slider.IsHitTestVisible(false);
    m_slider.VerticalAlignment(VerticalAlignment::Center);
    Grid::SetColumn(m_slider, 1);
    m_volumeRow.Children().Append(m_slider);

    m_value = TextBlock();
    m_value.FontSize(14);
    m_value.TextAlignment(TextAlignment::Right);
    m_value.VerticalAlignment(VerticalAlignment::Center);
    Grid::SetColumn(m_value, 2);
    m_volumeRow.Children().Append(m_value);
    root.Children().Append(m_volumeRow);

    m_subtitle = TextBlock();
    m_subtitle.FontSize(12);
    m_subtitle.Opacity(0.8);
    m_subtitle.Visibility(Visibility::Collapsed);
    root.Children().Append(m_subtitle);

    Grid surface;
    surface.Children().Append(root);
    m_window.Content(surface);

    using namespace winrt::Microsoft::UI::Composition::SystemBackdrops;
    if (DesktopAcrylicController::IsSupported())
    {
        m_window.DispatcherQueue().EnsureSystemDispatcherQueue();
        m_backdropConfig = SystemBackdropConfiguration();
        m_backdropConfig.IsInputActive(true);
        m_backdrop = DesktopAcrylicController();
        m_backdrop.Kind(DesktopAcrylicKind::Base);
        m_backdrop.SetSystemBackdropConfiguration(m_backdropConfig);
        m_backdrop.AddSystemBackdropTarget(m_window.as<winrt::Microsoft::UI::Composition::ICompositionSupportsSystemBackdrop>());
    }
    auto applyTheme = [this](Grid const& content) {
        BOOL dark = content.ActualTheme() == ElementTheme::Dark;
        DwmSetWindowAttribute(m_hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
        if (m_backdropConfig)
            m_backdropConfig.Theme(dark ? SystemBackdropTheme::Dark : SystemBackdropTheme::Light);
        if (!m_backdrop)
            content.Background(Application::Current().Resources().Lookup(box_value(L"SolidBackgroundFillColorBaseBrush")).as<Media::Brush>());
    };
    surface.ActualThemeChanged([applyTheme](auto const& sender, auto const&) { applyTheme(sender.template as<Grid>()); });
    applyTheme(surface);

    m_hideTimer = Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread().CreateTimer();
    m_hideTimer.Interval(std::chrono::milliseconds(1600));
    m_hideTimer.IsRepeating(false);
    m_hideTimer.Tick([this](auto const&, auto const&) { m_appWindow.Hide(); });
}

OverlayHud::~OverlayHud()
{
    if (m_hideTimer) m_hideTimer.Stop();
    if (m_backdrop) m_backdrop.Close();
    if (m_hwnd)
    {
        RemoveWindowSubclass(m_hwnd, &OverlayHud::FrameProc, 1);
        m_hwnd = nullptr;
    }
}

LRESULT CALLBACK OverlayHud::FrameProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam,
    UINT_PTR subclassId, DWORD_PTR refData)
{
    if (message == WM_NCCALCSIZE) return 0;
    if (message == WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    if (message == WM_NCHITTEST) return HTTRANSPARENT;
    if (message == WM_NCDESTROY)
    {
        RemoveWindowSubclass(window, &OverlayHud::FrameProc, subclassId);
        return DefSubclassProc(window, message, wParam, lParam);
    }
    LRESULT result = DefSubclassProc(window, message, wParam, lParam);
    if (refData && (message == WM_DISPLAYCHANGE || message == WM_DPICHANGED ||
        (message == WM_SETTINGCHANGE && wParam == SPI_SETWORKAREA)))
    {
        reinterpret_cast<OverlayHud*>(refData)->ScheduleDisplayRelayout();
    }
    return result;
}

void OverlayHud::ScheduleDisplayRelayout()
{
    if (m_relayoutPending) return;
    auto dq = m_window ? m_window.DispatcherQueue() : nullptr;
    if (!dq) return;
    m_relayoutPending = true;
    dq.TryEnqueue([this] {
        m_relayoutPending = false;
        if (IsVisible())
            PositionAndReveal(m_lastWidthDip, m_lastHeightDip);
    });
}

void OverlayHud::PositionAndReveal(int widthDip, int heightDip)
{
    m_lastWidthDip = widthDip;
    m_lastHeightDip = heightDip;
    HWND foreground = GetForegroundWindow();
    MONITORINFO info{ sizeof(info) };
    if (GetMonitorInfoW(MonitorFromWindow(foreground, MONITOR_DEFAULTTOPRIMARY), &info))
    {
        auto place = [&](UINT dpi) {
            double scale = dpi == 0 ? 1.0 : static_cast<double>(dpi) / 96.0;
            int width = static_cast<int>(std::lround(widthDip * scale));
            int height = static_cast<int>(std::lround(heightDip * scale));
            int x = info.rcWork.left + (info.rcWork.right - info.rcWork.left - width) / 2;
            int y = info.rcWork.bottom - height - static_cast<int>(std::lround(28 * scale));
            m_appWindow.MoveAndResize({ x, y, width, height });
        };
        UINT dpiBefore = GetDpiForWindow(m_hwnd);
        place(dpiBefore);
        UINT dpiAfter = GetDpiForWindow(m_hwnd);
        if (dpiAfter != 0 && dpiAfter != dpiBefore)
            place(dpiAfter);
    }
    m_appWindow.Show(false);
    SetWindowPos(m_hwnd, HWND_TOPMOST, 0, 0, 0, 0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW | SWP_FRAMECHANGED);
    m_hideTimer.Stop();
    m_hideTimer.Start();
}

void OverlayHud::UpdateVolume(int volume, int maximum, bool muted, std::wstring const& title)
{
    m_title.Text(hstring(title.empty() ? L"显示器音量" : title));
    m_volumeRow.Visibility(Visibility::Visible);
    m_subtitle.Visibility(Visibility::Collapsed);
    double ratio = static_cast<double>(volume) / std::max(1, maximum);
    m_icon.Glyph(muted || volume == 0 ? L"\uE74F" : ratio < 0.34 ? L"\uE993" : ratio < 0.67 ? L"\uE994" : L"\uE995");
    m_value.Text(hstring(std::to_wstring(muted ? 0 : volume)));
    m_slider.Maximum(std::max(1, maximum));
    m_slider.Value(muted ? 0 : volume);
}

void OverlayHud::ShowVolume(int volume, int maximum, bool muted, std::wstring const& title)
{
    UpdateVolume(volume, maximum, muted, title);
    PositionAndReveal(308, 78);
}

void OverlayHud::ShowAction(std::wstring const& title, std::wstring const& subtitle)
{
    m_title.Text(hstring(title));
    m_volumeRow.Visibility(Visibility::Collapsed);
    m_subtitle.Text(hstring(subtitle));
    m_subtitle.Visibility(subtitle.empty() ? Visibility::Collapsed : Visibility::Visible);
    PositionAndReveal(320, 72);
}
