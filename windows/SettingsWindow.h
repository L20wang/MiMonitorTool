#pragma once

#include <windows.h>

#include <functional>
#include <string>
#include <vector>

#include <winrt/Microsoft.UI.Windowing.h>
#include <winrt/Microsoft.UI.Xaml.Controls.h>
#include <winrt/Microsoft.UI.Xaml.Controls.Primitives.h>

#include "HdrMonitor.h"
#include "PresetEngine.h"
#include "TrayProtocol.h"

class SettingsWindow
{
public:
    SettingsWindow();
    ~SettingsWindow() = default;

    SettingsWindow(SettingsWindow const&) = delete;
    SettingsWindow& operator=(SettingsWindow const&) = delete;

    void Show(int initialTab = 0);
    void Hide();
    bool IsVisible() const { return m_appWindow && m_appWindow.IsVisible(); }
    void ApplyState(
        TrayProtocol::Snapshot const& state,
        std::string const& presetsJson,
        std::string const& scanResultsJson);

    std::function<void()> OnSaved;
    std::function<void()> OnReloadSettings;
    std::function<bool(bool)> OnCaptureChanged;
    std::function<void()> OnStartLanScan;
    std::function<void()> OnDeployGuardian;
    std::function<void(std::string const&, int)> OnSetParam;
    std::function<void(std::string const&)> OnApplyPreset;
    std::function<void(std::string const&)> OnSavePresetsJson;
    std::function<void(std::string const&)> OnCapturePreset;
    std::function<void(std::string const&)> OnUpdatePresetSlot;

private:
    void BuildUi();
    winrt::Microsoft::UI::Xaml::Controls::StackPanel BuildConnectionTab();
    winrt::Microsoft::UI::Xaml::Controls::StackPanel BuildPresetsTab();
    winrt::Microsoft::UI::Xaml::Controls::StackPanel BuildSystemTab();
    void SelectTab(int index);
    void ApplyTheme();
    void ClearError();
    void ChangeMode();
    void SaveConnection(bool close = true);
    void SyncSystemSwitches();
    void RebuildPresetList();
    void LoadPresetIntoEditor(std::string const& id);
    void SaveEditorToPreset();
    void LoadSlotFieldsToEditor(bool hdrSlot);
    void SaveSlotFieldsFromEditor(bool hdrSlot);
    void RebuildScanResults(std::string const& json);
    void RefreshDisplaysList();
    void ResizeToContent();
    void CenterOnScreen();

    winrt::Microsoft::UI::Xaml::Window m_window{ nullptr };
    winrt::Microsoft::UI::Windowing::AppWindow m_appWindow{ nullptr };
    HWND m_hwnd{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::Grid m_root{ nullptr };

    int m_activeTab{ 0 };
    std::vector<winrt::Microsoft::UI::Xaml::Controls::Primitives::ToggleButton> m_tabButtons;
    std::vector<winrt::Microsoft::UI::Xaml::Controls::StackPanel> m_tabPanels;

    // Connection Tab
    winrt::Microsoft::UI::Xaml::Controls::ComboBox m_mode{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::StackPanel m_adbSection{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::StackPanel m_bleSection{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::TextBox m_addressField{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::Button m_scanBtn{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::StackPanel m_scanResultsPanel{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::Button m_guardianBtn{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::PasswordBox m_tokenField{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::TextBlock m_bleDetail{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::InfoBar m_errorInfo{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::Button m_saveConnBtn{ nullptr };

    // Presets Tab
    GPro::PresetStore m_store;
    std::string m_lastPresetsJson;
    std::string m_lastScanJson;
    std::string m_selectedPresetId;
    bool m_editingHdrSlot{ false };
    bool m_syncingEditor{ false };
    TrayProtocol::Snapshot m_lastSnapshot{};

    winrt::Microsoft::UI::Xaml::Controls::ListView m_presetList{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::TextBox m_presetNameBox{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::CheckBox m_showQuickCheck{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::ComboBox m_hkModCombo{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::ComboBox m_hkKeyCombo{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::CheckBox m_optPicture{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::CheckBox m_optSync{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::CheckBox m_optGame{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::CheckBox m_optLight{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::CheckBox m_optAudio{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::CheckBox m_optSource{ nullptr };

    winrt::Microsoft::UI::Xaml::Controls::Primitives::ToggleButton m_slotSdrBtn{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::Primitives::ToggleButton m_slotHdrBtn{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::ComboBox m_edPicMode{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::Slider m_edBacklight{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::TextBlock m_edBacklightText{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::ComboBox m_edLocalDimming{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::ComboBox m_edColorTemp{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::ComboBox m_edGamut{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::ComboBox m_edResponse{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::ComboBox m_edSource{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::Slider m_edVolume{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::TextBlock m_edVolumeText{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::InfoBar m_presetInfo{ nullptr };

    // System Tab
    std::vector<HdrMonitor::DisplayInfo> m_displays;
    winrt::Microsoft::UI::Xaml::Controls::ComboBox m_hdrDisplayCombo{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::ToggleSwitch m_hdrAutoPresetSwitch{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::ToggleSwitch m_hdrLdMemSwitch{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::ToggleSwitch m_crosshairLinkSwitch{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::ToggleSwitch m_volumeKeySwitch{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::ToggleSwitch m_startupSwitch{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::ToggleSwitch m_ui4kSwitch{ nullptr };
    bool m_syncingSystem{ false };
};
