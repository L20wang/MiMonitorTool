#pragma once

#include <windows.h>

#include <functional>
#include <string>

#include <winrt/Microsoft.UI.Dispatching.h>
#include <winrt/Microsoft.UI.Windowing.h>
#include <winrt/Microsoft.UI.Xaml.Controls.h>

class RemoteWindow
{
public:
    RemoteWindow();
    ~RemoteWindow();

    RemoteWindow(RemoteWindow const&) = delete;
    RemoteWindow& operator=(RemoteWindow const&) = delete;

    void Show(std::wstring const& monitorName = {});
    void Hide();
    bool IsVisible() const { return m_appWindow && m_appWindow.IsVisible(); }
    void UpdateTitle(std::wstring const& monitorName);

    std::function<void(std::string const&)> OnSendKey;

private:
    void BuildUi();
    void ApplyTheme();
    void ResizeToContent();
    void CenterOnScreen();
    void EnsureOnScreen();
    void ScheduleDisplayRelayout();
    void RelayoutForDisplayChange();
    void Send(std::string const& keycode);
    static LRESULT CALLBACK FrameSubclassProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam,
        UINT_PTR subclassId, DWORD_PTR refData);

    winrt::Microsoft::UI::Xaml::Window m_window{ nullptr };
    winrt::Microsoft::UI::Windowing::AppWindow m_appWindow{ nullptr };
    HWND m_hwnd{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::Grid m_root{ nullptr };
    bool m_xamlRootHooked{ false };
    bool m_relayoutPending{ false };
    double m_lastScale{ 0.0 };
};
