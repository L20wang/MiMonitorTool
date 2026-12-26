#include "pch.h"
#include "RemoteWindow.h"
#include "UiTheme.h"

#include <algorithm>
#include <cmath>
#include <commctrl.h>
#include <limits>
#include <microsoft.ui.xaml.window.h>

using namespace winrt;
using namespace winrt::Microsoft::UI::Windowing;
using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;
using namespace winrt::Microsoft::UI::Xaml::Input;
using namespace winrt::Microsoft::UI::Xaml::Media;

namespace
{
    void AddCol(Grid const& g, GridUnitType t, double v)
    {
        ColumnDefinition d;
        d.Width(GridLength{ v, t });
        g.ColumnDefinitions().Append(d);
    }

    void AddRow(Grid const& g, GridUnitType t, double v)
    {
        RowDefinition d;
        d.Height(GridLength{ v, t });
        g.RowDefinitions().Append(d);
    }
}

RemoteWindow::RemoteWindow()
{
    m_window = Window();
    m_window.SystemBackdrop(DesktopAcrylicBackdrop());
    check_hresult(m_window.as<IWindowNative>()->get_WindowHandle(&m_hwnd));
    m_appWindow = m_window.AppWindow();
    m_appWindow.Title(L"虚拟遥控器");

    if (auto presenter = m_appWindow.Presenter().try_as<OverlappedPresenter>())
    {
        presenter.IsResizable(false);
        presenter.IsMaximizable(false);
        presenter.IsMinimizable(false);
        presenter.IsAlwaysOnTop(true);
    }

    SetWindowSubclass(m_hwnd, &RemoteWindow::FrameSubclassProc, 1, reinterpret_cast<DWORD_PTR>(this));

    m_appWindow.Closing([this](auto const&, AppWindowClosingEventArgs const& args) {
        args.Cancel(true);
        Hide();
    });

    BuildUi();
    ApplyTheme();

    m_root.ActualThemeChanged([this](auto const&, auto const&) { ApplyTheme(); });
    m_root.Loaded([this](auto const&, auto const&) {
        ResizeToContent();
        if (!m_xamlRootHooked)
        {
            if (auto xamlRoot = m_root.XamlRoot())
            {
                m_xamlRootHooked = true;
                m_lastScale = xamlRoot.RasterizationScale();
                xamlRoot.Changed([this](auto const& sender, auto const&) {
                    double scale = sender.RasterizationScale();
                    if (scale > 0.0 && std::abs(scale - m_lastScale) > 0.001)
                    {
                        m_lastScale = scale;
                        ScheduleDisplayRelayout();
                    }
                });
            }
        }
    });
}

RemoteWindow::~RemoteWindow()
{
    if (m_hwnd)
    {
        RemoveWindowSubclass(m_hwnd, &RemoteWindow::FrameSubclassProc, 1);
        m_hwnd = nullptr;
    }
}

LRESULT CALLBACK RemoteWindow::FrameSubclassProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam,
    UINT_PTR subclassId, DWORD_PTR refData)
{
    if (message == WM_NCDESTROY)
    {
        RemoveWindowSubclass(window, &RemoteWindow::FrameSubclassProc, subclassId);
        return DefSubclassProc(window, message, wParam, lParam);
    }
    LRESULT result = DefSubclassProc(window, message, wParam, lParam);
    if (refData && (message == WM_DISPLAYCHANGE || message == WM_DPICHANGED ||
        (message == WM_SETTINGCHANGE && wParam == SPI_SETWORKAREA)))
    {
        reinterpret_cast<RemoteWindow*>(refData)->ScheduleDisplayRelayout();
    }
    return result;
}

void RemoteWindow::Send(std::string const& keycode)
{
    if (OnSendKey) OnSendKey(keycode);
}

void RemoteWindow::BuildUi()
{
    m_root = Grid();
    m_root.Padding(Thickness{ 16, 14, 16, 14 });
    auto secondaryBrush = Application::Current().Resources().Lookup(box_value(L"TextFillColorSecondaryBrush")).as<Brush>();
    auto accentStyle = Application::Current().Resources().Lookup(box_value(L"AccentButtonStyle")).as<Style>();

    StackPanel panel;
    panel.Spacing(12);

    auto makeBtn = [this](wchar_t const* text, char const* keycode, double minHeight = 36.0, bool accent = false) {
        Button b;
        b.Content(box_value(text));
        b.FontSize(13);
        b.HorizontalAlignment(HorizontalAlignment::Stretch);
        b.MinHeight(minHeight);
        b.CornerRadius(CornerRadius{ 6, 6, 6, 6 });
        if (accent) b.Style(Application::Current().Resources().Lookup(box_value(L"AccentButtonStyle")).as<Style>());
        std::string kc(keycode);
        b.Click([this, kc](auto const&, auto const&) { Send(kc); });
        return b;
    };
    (void)accentStyle;

    // Top utility row: Power, Mute, Vol-, Vol+
    Grid topRow;
    topRow.ColumnSpacing(6);
    for (int i = 0; i < 4; ++i) AddCol(topRow, GridUnitType::Star, 1);
    auto bPwr  = makeBtn(L"电源",  "KEYCODE_POWER",       34.0); Grid::SetColumn(bPwr,  0); topRow.Children().Append(bPwr);
    auto bMute = makeBtn(L"静音",  "KEYCODE_VOLUME_MUTE", 34.0); Grid::SetColumn(bMute, 1); topRow.Children().Append(bMute);
    auto bVolD = makeBtn(L"音量-", "KEYCODE_VOLUME_DOWN", 34.0); Grid::SetColumn(bVolD, 2); topRow.Children().Append(bVolD);
    auto bVolU = makeBtn(L"音量+", "KEYCODE_VOLUME_UP",   34.0); Grid::SetColumn(bVolU, 3); topRow.Children().Append(bVolU);
    panel.Children().Append(topRow);

    // Center 3x3 D-pad
    Grid dpad;
    dpad.ColumnSpacing(8);
    dpad.RowSpacing(8);
    for (int i = 0; i < 3; ++i)
    {
        AddCol(dpad, GridUnitType::Star, 1);
        AddRow(dpad, GridUnitType::Auto, 0);
    }

    auto bUp = makeBtn(L"▲",   "KEYCODE_DPAD_UP",     44.0); Grid::SetRow(bUp, 0); Grid::SetColumn(bUp, 1); dpad.Children().Append(bUp);
    auto bLt = makeBtn(L"◀",   "KEYCODE_DPAD_LEFT",   44.0); Grid::SetRow(bLt, 1); Grid::SetColumn(bLt, 0); dpad.Children().Append(bLt);
    auto bOk = makeBtn(L"确定", "KEYCODE_DPAD_CENTER", 44.0, true); Grid::SetRow(bOk, 1); Grid::SetColumn(bOk, 1); dpad.Children().Append(bOk);
    auto bRt = makeBtn(L"▶",   "KEYCODE_DPAD_RIGHT",  44.0); Grid::SetRow(bRt, 1); Grid::SetColumn(bRt, 2); dpad.Children().Append(bRt);
    auto bDn = makeBtn(L"▼",   "KEYCODE_DPAD_DOWN",   44.0); Grid::SetRow(bDn, 2); Grid::SetColumn(bDn, 1); dpad.Children().Append(bDn);
    panel.Children().Append(dpad);

    // Bottom nav row: Back, Home, Menu
    Grid navRow;
    navRow.ColumnSpacing(8);
    for (int i = 0; i < 3; ++i) AddCol(navRow, GridUnitType::Star, 1);
    auto bBack = makeBtn(L"返回", "KEYCODE_BACK", 36.0); Grid::SetColumn(bBack, 0); navRow.Children().Append(bBack);
    auto bHome = makeBtn(L"主页", "KEYCODE_HOME", 36.0); Grid::SetColumn(bHome, 1); navRow.Children().Append(bHome);
    auto bMenu = makeBtn(L"菜单", "KEYCODE_MENU", 36.0); Grid::SetColumn(bMenu, 2); navRow.Children().Append(bMenu);
    panel.Children().Append(navRow);

    TextBlock hint;
    hint.Text(L"可拖动标题栏移至任意位置 · 聚焦时支持方向键 / 回车 / 退格");
    hint.FontSize(11);
    hint.TextWrapping(TextWrapping::Wrap);
    hint.TextAlignment(TextAlignment::Center);
    hint.Foreground(secondaryBrush);
    panel.Children().Append(hint);

    m_root.Children().Append(panel);

    m_root.KeyDown([this](auto const&, KeyRoutedEventArgs const& args) {
        using winrt::Windows::System::VirtualKey;
        switch (args.Key())
        {
        case VirtualKey::Up:     Send("KEYCODE_DPAD_UP");     args.Handled(true); break;
        case VirtualKey::Down:   Send("KEYCODE_DPAD_DOWN");   args.Handled(true); break;
        case VirtualKey::Left:   Send("KEYCODE_DPAD_LEFT");   args.Handled(true); break;
        case VirtualKey::Right:  Send("KEYCODE_DPAD_RIGHT");  args.Handled(true); break;
        case VirtualKey::Enter:  Send("KEYCODE_DPAD_CENTER"); args.Handled(true); break;
        case VirtualKey::Back:   Send("KEYCODE_BACK");        args.Handled(true); break;
        case VirtualKey::Home:   Send("KEYCODE_HOME");        args.Handled(true); break;
        case VirtualKey::Escape: Hide();                      args.Handled(true); break;
        default: break;
        }
    });

    m_window.Content(m_root);
}

void RemoteWindow::ApplyTheme()
{
    m_root.Background(Ui::Brush(Ui::Rgba(0, 0, 0, 0)));
    BOOL dark = m_root.ActualTheme() == ElementTheme::Dark;
    DwmSetWindowAttribute(m_hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
}

void RemoteWindow::UpdateTitle(std::wstring const& monitorName)
{
    if (!m_appWindow) return;
    if (!monitorName.empty())
        m_appWindow.Title(hstring(monitorName + L" · 虚拟遥控器"));
    else
        m_appWindow.Title(L"虚拟遥控器");
}

void RemoteWindow::Show(std::wstring const& monitorName)
{
    UpdateTitle(monitorName);
    bool wasVisible = m_appWindow.IsVisible();
    if (!wasVisible)
    {
        ResizeToContent();
        CenterOnScreen();
    }
    m_appWindow.Show();
    m_window.Activate();
    SetForegroundWindow(m_hwnd);
    ResizeToContent();
    if (!wasVisible) CenterOnScreen();
    else EnsureOnScreen();
}

void RemoteWindow::Hide()
{
    if (m_appWindow) m_appWindow.Hide();
}

void RemoteWindow::ResizeToContent()
{
    if (!m_root || !m_appWindow || !m_hwnd) return;
    constexpr float widthDip = 276.0f;
    m_root.Measure({ widthDip, std::numeric_limits<float>::infinity() });
    UINT dpi = GetDpiForWindow(m_hwnd);
    double scale = dpi == 0 ? 1.0 : static_cast<double>(dpi) / 96.0;
    float height = std::clamp(m_root.DesiredSize().Height, 260.0f, 440.0f);
    m_appWindow.ResizeClient({
        static_cast<int>(std::ceil(widthDip * scale)),
        static_cast<int>(std::ceil(height * scale))
    });
}

void RemoteWindow::CenterOnScreen()
{
    if (!m_appWindow) return;
    POINT cursor{}; GetCursorPos(&cursor);
    MONITORINFO info{ sizeof(info) };
    if (!GetMonitorInfoW(MonitorFromPoint(cursor, MONITOR_DEFAULTTONEAREST), &info)) return;
    auto size = m_appWindow.Size();
    int x = info.rcWork.left + (info.rcWork.right - info.rcWork.left - size.Width) / 2;
    int y = info.rcWork.top + (info.rcWork.bottom - info.rcWork.top - size.Height) / 2;
    int maxX = std::max<int>(info.rcWork.left, info.rcWork.right - size.Width);
    int maxY = std::max<int>(info.rcWork.top, info.rcWork.bottom - size.Height);
    m_appWindow.Move({ std::clamp(x, static_cast<int>(info.rcWork.left), maxX),
                       std::clamp(y, static_cast<int>(info.rcWork.top), maxY) });
}

void RemoteWindow::EnsureOnScreen()
{
    if (!m_appWindow || !m_hwnd) return;
    MONITORINFO info{ sizeof(info) };
    if (!GetMonitorInfoW(MonitorFromWindow(m_hwnd, MONITOR_DEFAULTTONEAREST), &info)) return;
    auto pos = m_appWindow.Position();
    auto size = m_appWindow.Size();
    int maxX = std::max<int>(info.rcWork.left, info.rcWork.right - size.Width);
    int maxY = std::max<int>(info.rcWork.top, info.rcWork.bottom - size.Height);
    int clampedX = std::clamp(pos.X, static_cast<int>(info.rcWork.left), maxX);
    int clampedY = std::clamp(pos.Y, static_cast<int>(info.rcWork.top), maxY);
    if (clampedX != pos.X || clampedY != pos.Y)
        m_appWindow.Move({ clampedX, clampedY });
}

void RemoteWindow::ScheduleDisplayRelayout()
{
    if (m_relayoutPending) return;
    auto dq = m_window ? m_window.DispatcherQueue() : nullptr;
    if (!dq) return;
    m_relayoutPending = true;
    dq.TryEnqueue([this] {
        m_relayoutPending = false;
        RelayoutForDisplayChange();
    });
}

void RemoteWindow::RelayoutForDisplayChange()
{
    if (!m_appWindow || !m_hwnd || !IsVisible()) return;
    ResizeToContent();
    EnsureOnScreen();
    SetWindowPos(m_hwnd, nullptr, 0, 0, 0, 0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    if (m_root) m_root.UpdateLayout();
}
