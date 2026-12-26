#pragma once

#include <memory>
#include <string>

#include <winrt/Microsoft.UI.Dispatching.h>
#include <winrt/Microsoft.UI.Xaml.h>
#include <winrt/Microsoft.UI.Xaml.Markup.h>
#include <winrt/Microsoft.UI.Xaml.XamlTypeInfo.h>

#include "MainWindow.h"
#include "OverlayHud.h"
#include "RemoteWindow.h"
#include "SettingsWindow.h"
#include "TrayProtocol.h"

class App : public winrt::Microsoft::UI::Xaml::ApplicationT<App, winrt::Microsoft::UI::Xaml::Markup::IXamlMetadataProvider>
{
public:
    explicit App(HWND tray);

    void OnLaunched(winrt::Microsoft::UI::Xaml::LaunchActivatedEventArgs const& args);

    winrt::Microsoft::UI::Xaml::Markup::IXamlType GetXamlType(winrt::Windows::UI::Xaml::Interop::TypeName const& type);
    winrt::Microsoft::UI::Xaml::Markup::IXamlType GetXamlType(winrt::hstring const& name);
    winrt::com_array<winrt::Microsoft::UI::Xaml::Markup::XmlnsDefinition> GetXmlnsDefinitions();

private:
    static LRESULT CALLBACK MessageProc(HWND hwnd, UINT message, WPARAM w, LPARAM l);
    LRESULT Request(UINT message, LPARAM value = 0);
    bool SendCopyData(ULONG_PTR id, void const* ptr, size_t size);
    void Show(TrayProtocol::View view);
    void CheckLifetime();

    HWND m_tray{};
    HWND m_endpoint{};
    UINT_PTR m_serial{};
    ULONGLONG m_hiddenSince{};
    bool m_updateQueued{};
    TrayProtocol::Snapshot m_state{};
    std::string m_presetsJson;
    std::string m_scanResultsJson;
    winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer m_lifetime{ nullptr };
    winrt::Microsoft::UI::Xaml::XamlTypeInfo::XamlControlsXamlMetaDataProvider m_metadataProvider;
    std::unique_ptr<MainWindow> m_panel;
    std::unique_ptr<SettingsWindow> m_settings;
    std::unique_ptr<RemoteWindow> m_remote;
    std::unique_ptr<OverlayHud> m_hud;
};
