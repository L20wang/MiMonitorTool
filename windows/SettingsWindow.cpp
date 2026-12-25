#include "pch.h"
#include "SettingsWindow.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <microsoft.ui.xaml.window.h>

#include "Config.h"
#include "Log.h"
#include "Startup.h"
#include "UiTheme.h"

using namespace winrt;
using namespace winrt::Microsoft::UI::Windowing;
using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;
using namespace winrt::Microsoft::UI::Xaml::Controls::Primitives;
using namespace winrt::Microsoft::UI::Xaml::Input;
using namespace winrt::Microsoft::UI::Xaml::Media;

namespace
{
    constexpr uint32_t kModChoices[] = {
        0,
        GPro::kModControl | GPro::kModAlt,
        GPro::kModControl | GPro::kModShift,
        GPro::kModAlt | GPro::kModShift,
        GPro::kModWin | GPro::kModShift,
    };

    struct KeyChoice { uint32_t vk; wchar_t const* label; };
    std::vector<KeyChoice> const& KeyChoices()
    {
        static std::vector<KeyChoice> list = [] {
            std::vector<KeyChoice> out;
            out.push_back({ 0, L"无" });
            for (wchar_t c = L'1'; c <= L'9'; ++c) out.push_back({ static_cast<uint32_t>(c), nullptr });
            out.push_back({ static_cast<uint32_t>('0'), L"0" });
            for (uint32_t i = 0; i < 12; ++i) out.push_back({ 0x70 + i, nullptr });
            for (wchar_t c = L'A'; c <= L'Z'; ++c) out.push_back({ static_cast<uint32_t>(c), nullptr });
            return out;
        }();
        return list;
    }

    std::wstring KeyChoiceLabel(uint32_t vk)
    {
        if (vk == 0) return L"无";
        if ((vk >= '0' && vk <= '9') || (vk >= 'A' && vk <= 'Z'))
            return std::wstring(1, static_cast<wchar_t>(vk));
        if (vk >= 0x70 && vk <= 0x7B)
            return L"F" + std::to_wstring(vk - 0x70 + 1);
        return L"VK" + std::to_wstring(vk);
    }

    constexpr int kSdrModes[] = { 14, 10, 9 };
    constexpr int kHdrModes[] = { 18, 16, 17 };
    constexpr int kColorTemps[] = { 0, 1, 2, 8, 3 };
    constexpr int kGamuts[] = { 0, 3, 6, 4, 5, 7 };
    constexpr int kResponses[] = { 1, 2, 3 };
    constexpr int kSources[] = { 29, 23, 24, 30 };

    void AddCol(Grid const& g, GridUnitType t, double v)
    {
        ColumnDefinition d; d.Width(GridLength{ v, t }); g.ColumnDefinitions().Append(d);
    }
}

SettingsWindow::SettingsWindow()
{
    m_window = Window();
    m_window.SystemBackdrop(DesktopAcrylicBackdrop());
    check_hresult(m_window.as<IWindowNative>()->get_WindowHandle(&m_hwnd));
    m_appWindow = m_window.AppWindow();
    m_appWindow.Title(L"设置与预设管理 · GProControl");
    if (auto presenter = m_appWindow.Presenter().try_as<OverlappedPresenter>())
    {
        presenter.IsResizable(false);
        presenter.IsMaximizable(false);
        presenter.IsMinimizable(false);
    }
    m_appWindow.Closing([this](auto const&, AppWindowClosingEventArgs const& args) {
        args.Cancel(true);
        Hide();
    });
    BuildUi();
    ApplyTheme();
    SelectTab(0);
    m_root.ActualThemeChanged([this](auto const&, auto const&) { ApplyTheme(); });
    m_root.Loaded([this](auto const&, auto const&) {
        ResizeToContent();
        if (auto xamlRoot = m_root.XamlRoot())
            xamlRoot.Changed([this](auto const&, auto const&) { ResizeToContent(); });
    });
}

void SettingsWindow::BuildUi()
{
    m_root = Grid();
    m_root.Padding(Thickness{ 24, 20, 24, 20 });

    Grid shell;
    RowDefinition r0, r1;
    r0.Height(GridLength{ 0, GridUnitType::Auto });
    r1.Height(GridLength{ 1, GridUnitType::Star });
    shell.RowDefinitions().Append(r0);
    shell.RowDefinitions().Append(r1);
    shell.RowSpacing(16);

    StackPanel topBar;
    topBar.Spacing(12);
    TextBlock heading;
    heading.Text(L"GProControl 设置");
    heading.FontSize(22);
    heading.FontWeight(winrt::Windows::UI::Text::FontWeights::SemiBold());
    topBar.Children().Append(heading);

    Grid tabBar;
    tabBar.ColumnSpacing(8);
    wchar_t const* titles[] = { L"连接设置", L"预设组管理", L"联动与系统" };
    for (int i = 0; i < 3; ++i)
    {
        AddCol(tabBar, GridUnitType::Star, 1);
        ToggleButton btn;
        btn.Content(box_value(titles[i]));
        btn.HorizontalAlignment(HorizontalAlignment::Stretch);
        btn.CornerRadius(CornerRadius{ 6, 6, 6, 6 });
        btn.Click([this, i](auto const&, auto const&) { SelectTab(i); });
        Grid::SetColumn(btn, i);
        tabBar.Children().Append(btn);
        m_tabButtons.push_back(btn);
    }
    topBar.Children().Append(tabBar);
    shell.Children().Append(topBar);

    ScrollViewer scroll;
    scroll.HorizontalScrollBarVisibility(ScrollBarVisibility::Disabled);
    scroll.VerticalScrollBarVisibility(ScrollBarVisibility::Auto);
    StackPanel pages;
    m_tabPanels.push_back(BuildConnectionTab());
    m_tabPanels.push_back(BuildPresetsTab());
    m_tabPanels.push_back(BuildSystemTab());
    for (auto const& p : m_tabPanels) pages.Children().Append(p);
    scroll.Content(pages);
    Grid::SetRow(scroll, 1);
    shell.Children().Append(scroll);

    m_root.Children().Append(shell);
    m_root.KeyDown([this](auto const&, KeyRoutedEventArgs const& args) {
        if (args.Key() == winrt::Windows::System::VirtualKey::Escape) { Hide(); args.Handled(true); }
    });
    m_window.Content(m_root);
}

StackPanel SettingsWindow::BuildConnectionTab()
{
    StackPanel tab;
    tab.Spacing(14);
    auto secondaryBrush = Application::Current().Resources().Lookup(box_value(L"TextFillColorSecondaryBrush")).as<Brush>();

    m_mode = ComboBox();
    m_mode.Header(box_value(L"连接方式"));
    m_mode.HorizontalAlignment(HorizontalAlignment::Stretch);
    m_mode.Items().Append(box_value(L"蓝牙 BLE（推荐 · 离线低功耗，支持完整画质/灯效/预设）"));
    m_mode.Items().Append(box_value(L"无线 ADB（免装蓝牙 APK，支持局域网自动扫描与保活守护）"));
    tab.Children().Append(m_mode);

    // BLE section
    m_bleSection = StackPanel();
    m_bleSection.Spacing(8);
    m_tokenField = PasswordBox();
    m_tokenField.Header(box_value(L"蓝牙 Token"));
    m_tokenField.PlaceholderText(L"默认 GProControlBLE，可在显示器端 APK 查看");
    m_tokenField.MaxLength(113);
    m_tokenField.PasswordChanged([this](auto const&, auto const&) { ClearError(); });
    m_bleSection.Children().Append(m_tokenField);

    TextBlock bleHint;
    bleHint.Text(L"在显示器上安装并打开 GProControlBLE.apk，授权蓝牙权限后即可关闭显示器 Wi-Fi，所有画质、游戏、灯效与预设切换均通过低功耗蓝牙直达。");
    bleHint.FontSize(12); bleHint.TextWrapping(TextWrapping::Wrap); bleHint.Foreground(secondaryBrush);
    m_bleSection.Children().Append(bleHint);

    Grid bleRow;
    bleRow.ColumnSpacing(10);
    AddCol(bleRow, GridUnitType::Star, 1);
    AddCol(bleRow, GridUnitType::Auto, 0);
    m_bleDetail = TextBlock();
    m_bleDetail.TextWrapping(TextWrapping::Wrap);
    m_bleDetail.VerticalAlignment(VerticalAlignment::Center);
    m_bleDetail.Foreground(secondaryBrush);
    bleRow.Children().Append(m_bleDetail);
    Button reconnectBtn;
    reconnectBtn.Content(box_value(L"重连蓝牙"));
    reconnectBtn.Click([this](auto const&, auto const&) { SaveConnection(false); });
    Grid::SetColumn(reconnectBtn, 1);
    bleRow.Children().Append(reconnectBtn);
    m_bleSection.Children().Append(bleRow);
    tab.Children().Append(m_bleSection);

    // ADB section
    m_adbSection = StackPanel();
    m_adbSection.Spacing(10);
    Grid addrRow;
    addrRow.ColumnSpacing(8);
    AddCol(addrRow, GridUnitType::Star, 1);
    AddCol(addrRow, GridUnitType::Auto, 0);

    m_addressField = TextBox();
    m_addressField.Header(box_value(L"显示器 ADB 地址"));
    m_addressField.PlaceholderText(L"例如 192.168.1.100:5555");
    m_addressField.MaxLength(64);
    m_addressField.HorizontalAlignment(HorizontalAlignment::Stretch);
    m_addressField.TextChanged([this](auto const&, auto const&) { ClearError(); });
    addrRow.Children().Append(m_addressField);

    m_scanBtn = Button();
    m_scanBtn.Content(box_value(L"扫描局域网"));
    m_scanBtn.VerticalAlignment(VerticalAlignment::Bottom);
    m_scanBtn.Click([this](auto const&, auto const&) { if (OnStartLanScan) OnStartLanScan(); });
    Grid::SetColumn(m_scanBtn, 1);
    addrRow.Children().Append(m_scanBtn);
    m_adbSection.Children().Append(addrRow);

    m_scanResultsPanel = StackPanel();
    m_scanResultsPanel.Spacing(4);
    m_adbSection.Children().Append(m_scanResultsPanel);

    TextBlock adbHint;
    adbHint.Text(L"在显示器开启「网络 ADB 调试」，端口默认 5555。首次连接请在显示器遥控器上选「始终允许」。");
    adbHint.FontSize(12); adbHint.TextWrapping(TextWrapping::Wrap); adbHint.Foreground(secondaryBrush);
    m_adbSection.Children().Append(adbHint);

    m_guardianBtn = Button();
    m_guardianBtn.Content(box_value(L"一键部署显示器端 ADB 保活守护 (AdbGuardian)"));
    m_guardianBtn.Click([this](auto const&, auto const&) { if (OnDeployGuardian) OnDeployGuardian(); });
    m_adbSection.Children().Append(m_guardianBtn);
    tab.Children().Append(m_adbSection);

    m_errorInfo = InfoBar();
    m_errorInfo.Severity(InfoBarSeverity::Error);
    m_errorInfo.IsClosable(false);
    m_errorInfo.IsOpen(false);
    tab.Children().Append(m_errorInfo);

    StackPanel footerBtns;
    footerBtns.Orientation(Orientation::Horizontal);
    footerBtns.HorizontalAlignment(HorizontalAlignment::Right);
    footerBtns.Spacing(8);
    Button closeBtn;
    closeBtn.Content(box_value(L"关闭"));
    closeBtn.MinWidth(88);
    closeBtn.Click([this](auto const&, auto const&) { Hide(); });
    footerBtns.Children().Append(closeBtn);

    m_saveConnBtn = Button();
    m_saveConnBtn.Content(box_value(L"保存连接设置"));
    m_saveConnBtn.MinWidth(104);
    m_saveConnBtn.Style(Application::Current().Resources().Lookup(box_value(L"AccentButtonStyle")).as<Style>());
    m_saveConnBtn.Click([this](auto const&, auto const&) { SaveConnection(true); });
    footerBtns.Children().Append(m_saveConnBtn);
    tab.Children().Append(footerBtns);

    m_mode.SelectionChanged([this](auto const&, auto const&) { ChangeMode(); });
    m_mode.SelectedIndex(Config::Mode() == Config::ConnectionMode::Bluetooth ? 0 : 1);
    return tab;
}

StackPanel SettingsWindow::BuildPresetsTab()
{
    StackPanel tab;
    tab.Spacing(12);

    // Top action bar
    StackPanel actions;
    actions.Orientation(Orientation::Horizontal);
    actions.Spacing(6);
    auto makeActBtn = [](wchar_t const* text, bool accent = false) {
        Button b;
        b.Content(box_value(text));
        b.FontSize(12);
        b.Padding(Thickness{ 9, 4, 9, 4 });
        if (accent) b.Style(Application::Current().Resources().Lookup(box_value(L"AccentButtonStyle")).as<Style>());
        return b;
    };

    auto snapNewBtn = makeActBtn(L"+ 快照新建", true);
    snapNewBtn.Click([this](auto const&, auto const&) {
        if (OnCapturePreset) OnCapturePreset("新预设");
    });
    actions.Children().Append(snapNewBtn);

    auto updateSlotBtn = makeActBtn(L"覆盖当前槽位");
    updateSlotBtn.Click([this](auto const&, auto const&) {
        if (!m_selectedPresetId.empty() && OnUpdatePresetSlot) OnUpdatePresetSlot(m_selectedPresetId);
    });
    actions.Children().Append(updateSlotBtn);

    auto applyBtn = makeActBtn(L"应用");
    applyBtn.Click([this](auto const&, auto const&) {
        if (!m_selectedPresetId.empty() && OnApplyPreset) OnApplyPreset(m_selectedPresetId);
    });
    actions.Children().Append(applyBtn);

    auto cloneBtn = makeActBtn(L"克隆");
    cloneBtn.Click([this](auto const&, auto const&) {
        if (auto newId = m_store.Clone(m_selectedPresetId))
        {
            m_selectedPresetId = *newId;
            if (OnSavePresetsJson) OnSavePresetsJson(m_store.SaveToJson());
            RebuildPresetList();
        }
    });
    actions.Children().Append(cloneBtn);

    auto upBtn = makeActBtn(L"↑");
    upBtn.Click([this](auto const&, auto const&) {
        if (m_store.MoveUp(m_selectedPresetId))
        {
            if (OnSavePresetsJson) OnSavePresetsJson(m_store.SaveToJson());
            RebuildPresetList();
        }
    });
    actions.Children().Append(upBtn);

    auto dnBtn = makeActBtn(L"↓");
    dnBtn.Click([this](auto const&, auto const&) {
        if (m_store.MoveDown(m_selectedPresetId))
        {
            if (OnSavePresetsJson) OnSavePresetsJson(m_store.SaveToJson());
            RebuildPresetList();
        }
    });
    actions.Children().Append(dnBtn);

    auto delBtn = makeActBtn(L"删除");
    delBtn.Click([this](auto const&, auto const&) {
        if (m_store.Remove(m_selectedPresetId))
        {
            m_selectedPresetId = m_store.Presets().empty() ? "" : m_store.Presets().front().id;
            if (OnSavePresetsJson) OnSavePresetsJson(m_store.SaveToJson());
            RebuildPresetList();
        }
    });
    actions.Children().Append(delBtn);
    tab.Children().Append(actions);

    m_presetList = ListView();
    m_presetList.MaxHeight(130);
    m_presetList.SelectionMode(ListViewSelectionMode::Single);
    m_presetList.SelectionChanged([this](auto const&, auto const&) {
        if (m_syncingEditor) return;
        int idx = m_presetList.SelectedIndex();
        if (idx >= 0 && idx < static_cast<int>(m_store.Presets().size()))
            LoadPresetIntoEditor(m_store.Presets()[idx].id);
    });
    tab.Children().Append(m_presetList);

    // Editor Card
    Border editorCard;
    editorCard.CornerRadius(CornerRadius{ 8, 8, 8, 8 });
    editorCard.Padding(Thickness{ 14, 12, 14, 12 });
    editorCard.Background(Application::Current().Resources().Lookup(box_value(L"CardBackgroundFillColorDefaultBrush")).as<Brush>());

    StackPanel ed;
    ed.Spacing(10);

    Grid nameRow;
    nameRow.ColumnSpacing(10);
    AddCol(nameRow, GridUnitType::Star, 1);
    AddCol(nameRow, GridUnitType::Auto, 0);
    m_presetNameBox = TextBox();
    m_presetNameBox.Header(box_value(L"预设名称"));
    nameRow.Children().Append(m_presetNameBox);
    m_showQuickCheck = CheckBox();
    m_showQuickCheck.Content(box_value(L"在托盘首页显示"));
    m_showQuickCheck.VerticalAlignment(VerticalAlignment::Bottom);
    Grid::SetColumn(m_showQuickCheck, 1);
    nameRow.Children().Append(m_showQuickCheck);
    ed.Children().Append(nameRow);

    // Global Hotkey Row
    Grid hkRow;
    hkRow.ColumnSpacing(8);
    AddCol(hkRow, GridUnitType::Star, 1);
    AddCol(hkRow, GridUnitType::Star, 1);
    m_hkModCombo = ComboBox();
    m_hkModCombo.Header(box_value(L"全局快捷键修饰键"));
    m_hkModCombo.HorizontalAlignment(HorizontalAlignment::Stretch);
    for (auto l : { L"未绑定", L"Ctrl + Alt", L"Ctrl + Shift", L"Alt + Shift", L"Win + Shift" })
        m_hkModCombo.Items().Append(box_value(l));
    hkRow.Children().Append(m_hkModCombo);

    m_hkKeyCombo = ComboBox();
    m_hkKeyCombo.Header(box_value(L"快捷键按键"));
    m_hkKeyCombo.HorizontalAlignment(HorizontalAlignment::Stretch);
    for (auto const& kc : KeyChoices()) m_hkKeyCombo.Items().Append(box_value(KeyChoiceLabel(kc.vk)));
    Grid::SetColumn(m_hkKeyCombo, 1);
    hkRow.Children().Append(m_hkKeyCombo);
    ed.Children().Append(hkRow);

    // Included Parameter Groups
    TextBlock grpLbl;
    grpLbl.Text(L"切换该预设时包含的参数大项：");
    grpLbl.FontSize(12);
    ed.Children().Append(grpLbl);

    Grid grpGrid;
    grpGrid.ColumnSpacing(6);
    for (int i = 0; i < 3; ++i) AddCol(grpGrid, GridUnitType::Star, 1);
    RowDefinition gr0, gr1;
    gr0.Height(GridLength{ 0, GridUnitType::Auto });
    gr1.Height(GridLength{ 0, GridUnitType::Auto });
    grpGrid.RowDefinitions().Append(gr0);
    grpGrid.RowDefinitions().Append(gr1);

    auto makeChk = [](wchar_t const* text) { CheckBox c; c.Content(box_value(text)); return c; };
    m_optPicture = makeChk(L"画面参数");   Grid::SetRow(m_optPicture, 0); Grid::SetColumn(m_optPicture, 0); grpGrid.Children().Append(m_optPicture);
    m_optSync    = makeChk(L"320Hz/同步"); Grid::SetRow(m_optSync,    0); Grid::SetColumn(m_optSync,    1); grpGrid.Children().Append(m_optSync);
    m_optGame    = makeChk(L"游戏工具");   Grid::SetRow(m_optGame,    0); Grid::SetColumn(m_optGame,    2); grpGrid.Children().Append(m_optGame);
    m_optLight   = makeChk(L"屏幕灯");     Grid::SetRow(m_optLight,   1); Grid::SetColumn(m_optLight,   0); grpGrid.Children().Append(m_optLight);
    m_optAudio   = makeChk(L"音频设置");   Grid::SetRow(m_optAudio,   1); Grid::SetColumn(m_optAudio,   1); grpGrid.Children().Append(m_optAudio);
    m_optSource  = makeChk(L"信号源");     Grid::SetRow(m_optSource,  1); Grid::SetColumn(m_optSource,  2); grpGrid.Children().Append(m_optSource);
    ed.Children().Append(grpGrid);

    // SDR / HDR Slot Switcher
    Grid slotBar;
    slotBar.ColumnSpacing(8);
    AddCol(slotBar, GridUnitType::Star, 1);
    AddCol(slotBar, GridUnitType::Star, 1);
    m_slotSdrBtn = ToggleButton();
    m_slotSdrBtn.Content(box_value(L"编辑 SDR 画面槽位"));
    m_slotSdrBtn.HorizontalAlignment(HorizontalAlignment::Stretch);
    m_slotSdrBtn.Click([this](auto const&, auto const&) {
        if (!m_editingHdrSlot) { m_slotSdrBtn.IsChecked(true); return; }
        SaveSlotFieldsFromEditor(true);
        m_editingHdrSlot = false;
        LoadSlotFieldsToEditor(false);
    });
    slotBar.Children().Append(m_slotSdrBtn);

    m_slotHdrBtn = ToggleButton();
    m_slotHdrBtn.Content(box_value(L"编辑 HDR 画面槽位"));
    m_slotHdrBtn.HorizontalAlignment(HorizontalAlignment::Stretch);
    m_slotHdrBtn.Click([this](auto const&, auto const&) {
        if (m_editingHdrSlot) { m_slotHdrBtn.IsChecked(true); return; }
        SaveSlotFieldsFromEditor(false);
        m_editingHdrSlot = true;
        LoadSlotFieldsToEditor(true);
    });
    Grid::SetColumn(m_slotHdrBtn, 1);
    slotBar.Children().Append(m_slotHdrBtn);
    ed.Children().Append(slotBar);

    auto makeCombo = [](wchar_t const* h, std::vector<std::wstring> const& items) {
        ComboBox cb; cb.Header(box_value(h)); cb.HorizontalAlignment(HorizontalAlignment::Stretch);
        for (auto const& s : items) cb.Items().Append(box_value(s));
        return cb;
    };

    Grid pRow1; pRow1.ColumnSpacing(8); AddCol(pRow1, GridUnitType::Star, 1); AddCol(pRow1, GridUnitType::Star, 1);
    m_edPicMode = makeCombo(L"画面模式", { L"标准", L"游戏", L"电影" });
    m_edLocalDimming = makeCombo(L"精密控光", { L"关", L"低", L"中", L"高" });
    pRow1.Children().Append(m_edPicMode);
    Grid::SetColumn(m_edLocalDimming, 1); pRow1.Children().Append(m_edLocalDimming);
    ed.Children().Append(pRow1);

    Grid pRow2; pRow2.ColumnSpacing(8); AddCol(pRow2, GridUnitType::Star, 1); AddCol(pRow2, GridUnitType::Star, 1);
    m_edColorTemp = makeCombo(L"色温", { L"冷色", L"标准", L"暖色", L"原色", L"自定义" });
    m_edGamut = makeCombo(L"色域", { L"自动", L"sRGB", L"DCI-P3", L"AdobeRGB", L"BT2020", L"BT709" });
    pRow2.Children().Append(m_edColorTemp);
    Grid::SetColumn(m_edGamut, 1); pRow2.Children().Append(m_edGamut);
    ed.Children().Append(pRow2);

    Grid pRow3; pRow3.ColumnSpacing(8); AddCol(pRow3, GridUnitType::Star, 1); AddCol(pRow3, GridUnitType::Star, 1);
    m_edResponse = makeCombo(L"灰阶响应", { L"普通", L"快速", L"高速" });
    m_edSource = makeCombo(L"目标信号源（勾选信号源时生效）", { L"DP", L"HDMI 1", L"HDMI 2", L"USB-C" });
    pRow3.Children().Append(m_edResponse);
    Grid::SetColumn(m_edSource, 1); pRow3.Children().Append(m_edSource);
    ed.Children().Append(pRow3);

    Grid blRow; blRow.ColumnSpacing(8); AddCol(blRow, GridUnitType::Pixel, 52); AddCol(blRow, GridUnitType::Star, 1); AddCol(blRow, GridUnitType::Pixel, 32);
    TextBlock blL; blL.Text(L"背光"); blL.VerticalAlignment(VerticalAlignment::Center); blRow.Children().Append(blL);
    m_edBacklight = Slider(); m_edBacklight.Minimum(1); m_edBacklight.Maximum(100); m_edBacklight.Value(50);
    m_edBacklightText = TextBlock(); m_edBacklightText.Text(L"50"); m_edBacklightText.VerticalAlignment(VerticalAlignment::Center);
    m_edBacklight.ValueChanged([this](auto const&, RangeBaseValueChangedEventArgs const& a) {
        m_edBacklightText.Text(std::to_wstring(static_cast<int>(std::lround(a.NewValue()))));
    });
    Grid::SetColumn(m_edBacklight, 1); blRow.Children().Append(m_edBacklight);
    Grid::SetColumn(m_edBacklightText, 2); blRow.Children().Append(m_edBacklightText);
    ed.Children().Append(blRow);

    Grid volRow; volRow.ColumnSpacing(8); AddCol(volRow, GridUnitType::Pixel, 52); AddCol(volRow, GridUnitType::Star, 1); AddCol(volRow, GridUnitType::Pixel, 32);
    TextBlock vL; vL.Text(L"音量"); vL.VerticalAlignment(VerticalAlignment::Center); volRow.Children().Append(vL);
    m_edVolume = Slider(); m_edVolume.Minimum(0); m_edVolume.Maximum(100); m_edVolume.Value(20);
    m_edVolumeText = TextBlock(); m_edVolumeText.Text(L"20"); m_edVolumeText.VerticalAlignment(VerticalAlignment::Center);
    m_edVolume.ValueChanged([this](auto const&, RangeBaseValueChangedEventArgs const& a) {
        m_edVolumeText.Text(std::to_wstring(static_cast<int>(std::lround(a.NewValue()))));
    });
    Grid::SetColumn(m_edVolume, 1); volRow.Children().Append(m_edVolume);
    Grid::SetColumn(m_edVolumeText, 2); volRow.Children().Append(m_edVolumeText);
    ed.Children().Append(volRow);

    m_presetInfo = InfoBar();
    m_presetInfo.Severity(InfoBarSeverity::Success);
    m_presetInfo.IsOpen(false);
    ed.Children().Append(m_presetInfo);

    Button savePresetBtn;
    savePresetBtn.Content(box_value(L"保存预设修改并注册快捷键"));
    savePresetBtn.HorizontalAlignment(HorizontalAlignment::Right);
    savePresetBtn.Style(Application::Current().Resources().Lookup(box_value(L"AccentButtonStyle")).as<Style>());
    savePresetBtn.Click([this](auto const&, auto const&) { SaveEditorToPreset(); });
    ed.Children().Append(savePresetBtn);

    editorCard.Child(ed);
    tab.Children().Append(editorCard);
    return tab;
}

StackPanel SettingsWindow::BuildSystemTab()
{
    StackPanel tab;
    tab.Spacing(14);

    m_hdrDisplayCombo = ComboBox();
    m_hdrDisplayCombo.Header(box_value(L"HDR 检测目标显示器"));
    m_hdrDisplayCombo.HorizontalAlignment(HorizontalAlignment::Stretch);
    m_hdrDisplayCombo.SelectionChanged([this](auto const&, auto const&) {
        if (m_syncingSystem) return;
        int idx = m_hdrDisplayCombo.SelectedIndex();
        if (idx <= 0) Config::SetHdrTargetDisplayId(L"");
        else if (idx - 1 < static_cast<int>(m_displays.size()))
            Config::SetHdrTargetDisplayId(m_displays[idx - 1].deviceId);
        if (OnReloadSettings) OnReloadSettings();
    });
    tab.Children().Append(m_hdrDisplayCombo);

    auto makeSwitch = [](wchar_t const* header) {
        ToggleSwitch s; s.Header(box_value(header));
        s.OnContent(box_value(L"开启")); s.OffContent(box_value(L"关闭"));
        return s;
    };

    m_hdrAutoPresetSwitch = makeSwitch(L"Windows 切换 SDR / HDR 时自动应用当前预设对应槽位");
    m_hdrAutoPresetSwitch.Toggled([this](auto const&, auto const&) {
        if (m_syncingSystem) return;
        Config::SetHdrAutoFollowPreset(m_hdrAutoPresetSwitch.IsOn());
        if (OnReloadSettings) OnReloadSettings();
    });
    tab.Children().Append(m_hdrAutoPresetSwitch);

    m_hdrLdMemSwitch = makeSwitch(L"无预设时启用 Windows SDR / HDR 分区控光记忆");
    m_hdrLdMemSwitch.Toggled([this](auto const&, auto const&) {
        if (m_syncingSystem) return;
        Config::SetHdrLocalDimmingMemoryEnabled(m_hdrLdMemSwitch.IsOn());
        if (OnReloadSettings) OnReloadSettings();
    });
    tab.Children().Append(m_hdrLdMemSwitch);

    m_crosshairLinkSwitch = makeSwitch(L"准星仅在游戏模式下生效（切离游戏模式自动隐藏并记忆）");
    m_crosshairLinkSwitch.Toggled([this](auto const&, auto const&) {
        if (m_syncingSystem) return;
        Config::SetCrosshairGameModeOnly(m_crosshairLinkSwitch.IsOn());
    });
    tab.Children().Append(m_crosshairLinkSwitch);

    m_volumeKeySwitch = makeSwitch(L"接管键盘音量键（在线控显示器，按住 Alt 临时调系统音量）");
    m_volumeKeySwitch.Toggled([this](auto const&, auto const&) {
        if (m_syncingSystem) return;
        bool en = m_volumeKeySwitch.IsOn();
        if (OnCaptureChanged && OnCaptureChanged(en)) Config::SetCaptureVolumeKeys(en);
    });
    tab.Children().Append(m_volumeKeySwitch);

    m_startupSwitch = makeSwitch(L"开机自启动并最小化到系统托盘");
    m_startupSwitch.Toggled([this](auto const&, auto const&) {
        if (m_syncingSystem) return;
        Startup::SetEnabled(m_startupSwitch.IsOn());
    });
    tab.Children().Append(m_startupSwitch);

    m_ui4kSwitch = makeSwitch(L"显示器 4K UI 模式（3840×2160 / DPI 640，需重启显示器生效）");
    m_ui4kSwitch.Toggled([this](auto const&, auto const&) {
        if (m_syncingSystem) return;
        if (OnSetParam) OnSetParam("ui_4k", m_ui4kSwitch.IsOn() ? 1 : 0);
    });
    tab.Children().Append(m_ui4kSwitch);

    Button openLogsBtn;
    openLogsBtn.Content(box_value(L"打开操作日志目录"));
    openLogsBtn.Click([](auto const&, auto const&) {
        ShellExecuteW(nullptr, L"open", Log::DirectoryPath().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    });
    tab.Children().Append(openLogsBtn);

    return tab;
}

void SettingsWindow::SelectTab(int index)
{
    m_activeTab = std::clamp(index, 0, 2);
    for (int i = 0; i < 3; ++i)
    {
        bool act = (i == m_activeTab);
        m_tabButtons[i].IsChecked(act);
        m_tabPanels[i].Visibility(act ? Visibility::Visible : Visibility::Collapsed);
    }
    if (m_activeTab == 2) RefreshDisplaysList();
    ResizeToContent();
}

void SettingsWindow::ApplyTheme()
{
    m_root.Background(Ui::Brush(Ui::Rgba(0, 0, 0, 0)));
    BOOL dark = m_root.ActualTheme() == ElementTheme::Dark;
    DwmSetWindowAttribute(m_hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
}

void SettingsWindow::ClearError()
{
    if (m_errorInfo && m_errorInfo.IsOpen()) { m_errorInfo.IsOpen(false); ResizeToContent(); }
}

void SettingsWindow::ChangeMode()
{
    bool ble = m_mode.SelectedIndex() == 0;
    m_bleSection.Visibility(ble ? Visibility::Visible : Visibility::Collapsed);
    m_adbSection.Visibility(ble ? Visibility::Collapsed : Visibility::Visible);
    m_errorInfo.IsOpen(false);
    ResizeToContent();
}

void SettingsWindow::SaveConnection(bool close)
{
    auto err = [this](wchar_t const* msg) { m_errorInfo.Message(msg); m_errorInfo.IsOpen(true); ResizeToContent(); };
    bool ble = m_mode.SelectedIndex() == 0;
    bool ok = false;
    if (ble)
    {
        std::wstring token(m_tokenField.Password());
        if (!Ble::AuthLineUtf8(Config::WideToUtf8(token))) { err(L"Token 需为 1–113 字节且不含控制字符。"); return; }
        ok = Config::SetBleToken(token) && Config::SetMode(Config::ConnectionMode::Bluetooth);
    }
    else
    {
        auto addr = Config::Normalize(std::wstring(m_addressField.Text()));
        if (!addr) { err(L"请输入有效的 IPv4 地址，端口 1–65535。"); return; }
        ok = Config::SetDeviceAddress(*addr) && Config::SetMode(Config::ConnectionMode::Adb);
    }
    if (!ok) { err(L"无法保存设置，请稍后重试。"); return; }
    if (OnSaved) OnSaved();
    if (close) Hide();
}

void SettingsWindow::ApplyState(
    TrayProtocol::Snapshot const& state,
    std::string const& presetsJson,
    std::string const& scanResultsJson)
{
    m_lastSnapshot = state;
    auto detail = state.bluetooth ? Ble::Detail(state.bleStatus, state.bleError, state.bleCommand) : L"蓝牙模式未启用";
    if (m_bleDetail) m_bleDetail.Text(detail);
    if (m_scanBtn)
    {
        m_scanBtn.IsEnabled(!state.scanningLan);
        m_scanBtn.Content(box_value(state.scanningLan ? L"扫描中…" : L"扫描局域网"));
    }
    if (m_guardianBtn) m_guardianBtn.IsEnabled(!state.bluetooth && state.online);

    if (!presetsJson.empty() && presetsJson != m_lastPresetsJson)
    {
        m_lastPresetsJson = presetsJson;
        m_store.LoadFromJson(presetsJson);
        RebuildPresetList();
    }
    if (scanResultsJson != m_lastScanJson)
    {
        m_lastScanJson = scanResultsJson;
        RebuildScanResults(scanResultsJson);
    }
    if (m_ui4kSwitch)
    {
        m_syncingSystem = true;
        m_ui4kSwitch.IsOn(state.monitor.ui4k);
        m_ui4kSwitch.IsEnabled(state.online);
        m_syncingSystem = false;
    }
}

void SettingsWindow::RebuildScanResults(std::string const& json)
{
    if (!m_scanResultsPanel) return;
    m_scanResultsPanel.Children().Clear();
    // Parse simple array of {"ip":"...","model":"..."}
    size_t pos = 0;
    while ((pos = json.find("\"ip\":\"", pos)) != std::string::npos)
    {
        pos += 6;
        auto endIp = json.find('"', pos);
        if (endIp == std::string::npos) break;
        std::string ip = json.substr(pos, endIp - pos);
        std::string model = "ADB 设备";
        auto mPos = json.find("\"model\":\"", endIp);
        if (mPos != std::string::npos)
        {
            mPos += 9;
            auto endM = json.find('"', mPos);
            if (endM != std::string::npos) model = json.substr(mPos, endM - mPos);
        }
        Button itemBtn;
        std::wstring ipW = Config::Utf8ToWide(ip);
        itemBtn.Content(box_value(L"发现设备：" + ipW + L" (" + Config::Utf8ToWide(model) + L") — 点击填入"));
        itemBtn.HorizontalAlignment(HorizontalAlignment::Stretch);
        itemBtn.Click([this, ipW](auto const&, auto const&) {
            m_addressField.Text(ipW);
        });
        m_scanResultsPanel.Children().Append(itemBtn);
        pos = endIp + 1;
    }
}

void SettingsWindow::RebuildPresetList()
{
    m_syncingEditor = true;
    m_presetList.Items().Clear();
    int selectIdx = -1;
    auto const& presets = m_store.Presets();
    for (size_t i = 0; i < presets.size(); ++i)
    {
        auto const& p = presets[i];
        std::wstring row = Config::Utf8ToWide(p.name);
        if (p.sdrPicture.populated && p.hdrPicture.populated) row += L"  [SDR+HDR]";
        else if (p.hdrPicture.populated) row += L"  [HDR]";
        else if (p.sdrPicture.populated) row += L"  [SDR]";
        if (!p.hotkey.Empty()) row += L"  (" + Config::Utf8ToWide(p.hotkey.FormatUtf8()) + L")";
        m_presetList.Items().Append(box_value(row));
        if (p.id == m_selectedPresetId) selectIdx = static_cast<int>(i);
    }
    if (selectIdx < 0 && !presets.empty())
    {
        selectIdx = 0;
        m_selectedPresetId = presets.front().id;
    }
    if (selectIdx >= 0) m_presetList.SelectedIndex(selectIdx);
    m_syncingEditor = false;
    if (!m_selectedPresetId.empty()) LoadPresetIntoEditor(m_selectedPresetId);
}

void SettingsWindow::LoadPresetIntoEditor(std::string const& id)
{
    auto const* p = m_store.FindById(id);
    if (!p) return;
    m_selectedPresetId = id;
    m_syncingEditor = true;
    m_presetNameBox.Text(Config::Utf8ToWide(p->name));
    m_showQuickCheck.IsChecked(p->showInQuickPanel);
    m_optPicture.IsChecked(p->options.picture);
    m_optSync.IsChecked(p->options.displaySync);
    m_optGame.IsChecked(p->options.gameTools);
    m_optLight.IsChecked(p->options.screenLight);
    m_optAudio.IsChecked(p->options.audio);
    m_optSource.IsChecked(p->options.inputSource);

    int modIdx = 0;
    for (int i = 0; i < 5; ++i) if (kModChoices[i] == p->hotkey.modifiers) { modIdx = i; break; }
    m_hkModCombo.SelectedIndex(modIdx);
    int keyIdx = 0;
    auto const& keys = KeyChoices();
    for (size_t i = 0; i < keys.size(); ++i) if (keys[i].vk == p->hotkey.vkCode) { keyIdx = static_cast<int>(i); break; }
    m_hkKeyCombo.SelectedIndex(keyIdx);

    auto srcIt = p->sharedValues.find("source");
    int srcIdx = 0;
    if (srcIt != p->sharedValues.end())
        for (int i = 0; i < 4; ++i) if (kSources[i] == srcIt->second) srcIdx = i;
    m_edSource.SelectedIndex(srcIdx);

    int vol = p->sharedValues.count("volume") ? p->sharedValues.at("volume") : 20;
    m_edVolume.Value(vol);
    m_edVolumeText.Text(std::to_wstring(vol));

    m_syncingEditor = false;
    LoadSlotFieldsToEditor(m_editingHdrSlot);
}

void SettingsWindow::LoadSlotFieldsToEditor(bool hdrSlot)
{
    auto const* p = m_store.FindById(m_selectedPresetId);
    if (!p) return;
    m_slotSdrBtn.IsChecked(!hdrSlot);
    m_slotHdrBtn.IsChecked(hdrSlot);
    auto const& vals = hdrSlot ? p->hdrPicture.values : p->sdrPicture.values;

    auto getOr = [&](char const* k, int def) {
        auto it = vals.find(k);
        return it != vals.end() ? it->second : def;
    };

    int pm = getOr("picture_mode", hdrSlot ? 18 : 14);
    auto primary = GPro::PrimaryPictureMode(pm).value_or(14);
    m_edPicMode.SelectedIndex(primary == 10 ? 1 : primary == 9 ? 2 : 0);

    int bl = getOr("backlight", hdrSlot ? 80 : 50);
    m_edBacklight.Value(bl);
    m_edBacklightText.Text(std::to_wstring(bl));

    m_edLocalDimming.SelectedIndex(std::clamp(getOr("local_dimming", hdrSlot ? 2 : 0), 0, 3));

    int ct = getOr("color_temp", 1);
    int ctIdx = 1;
    for (int i = 0; i < 5; ++i) if (kColorTemps[i] == ct) ctIdx = i;
    m_edColorTemp.SelectedIndex(ctIdx);

    int gm = getOr("gamut", 0);
    int gmIdx = 0;
    for (int i = 0; i < 6; ++i) if (kGamuts[i] == gm) gmIdx = i;
    m_edGamut.SelectedIndex(gmIdx);

    int rt = getOr("response_time", 2);
    int rtIdx = 1;
    for (int i = 0; i < 3; ++i) if (kResponses[i] == rt) rtIdx = i;
    m_edResponse.SelectedIndex(rtIdx);
}

void SettingsWindow::SaveSlotFieldsFromEditor(bool hdrSlot)
{
    auto* p = m_store.FindById(m_selectedPresetId);
    if (!p) return;
    auto& slot = hdrSlot ? p->hdrPicture : p->sdrPicture;
    slot.populated = true;
    int pmIdx = std::clamp(m_edPicMode.SelectedIndex(), 0, 2);
    slot.values["picture_mode"] = hdrSlot ? kHdrModes[pmIdx] : kSdrModes[pmIdx];
    slot.values["backlight"] = static_cast<int>(std::lround(m_edBacklight.Value()));
    slot.values["local_dimming"] = std::clamp(m_edLocalDimming.SelectedIndex(), 0, 3);
    slot.values["color_temp"] = kColorTemps[std::clamp(m_edColorTemp.SelectedIndex(), 0, 4)];
    slot.values["gamut"] = kGamuts[std::clamp(m_edGamut.SelectedIndex(), 0, 5)];
    slot.values["response_time"] = kResponses[std::clamp(m_edResponse.SelectedIndex(), 0, 2)];
}

void SettingsWindow::SaveEditorToPreset()
{
    auto* p = m_store.FindById(m_selectedPresetId);
    if (!p) return;
    auto nameUtf8 = Config::WideToUtf8(std::wstring(m_presetNameBox.Text()));
    if (!nameUtf8.empty()) p->name = nameUtf8;
    auto checked = [](CheckBox const& box) {
        auto v = box.IsChecked();
        return v && v.Value();
    };
    p->showInQuickPanel    = checked(m_showQuickCheck);
    p->options.picture     = checked(m_optPicture);
    p->options.displaySync = checked(m_optSync);
    p->options.gameTools   = checked(m_optGame);
    p->options.screenLight = checked(m_optLight);
    p->options.audio       = checked(m_optAudio);
    p->options.inputSource = checked(m_optSource);

    int modIdx = std::clamp(m_hkModCombo.SelectedIndex(), 0, 4);
    int keyIdx = std::clamp(m_hkKeyCombo.SelectedIndex(), 0, static_cast<int>(KeyChoices().size()) - 1);
    p->hotkey.modifiers = kModChoices[modIdx];
    p->hotkey.vkCode = (modIdx == 0) ? 0 : KeyChoices()[keyIdx].vk;

    p->sharedValues["source"] = kSources[std::clamp(m_edSource.SelectedIndex(), 0, 3)];
    p->sharedValues["volume"] = static_cast<int>(std::lround(m_edVolume.Value()));
    SaveSlotFieldsFromEditor(m_editingHdrSlot);

    if (OnSavePresetsJson) OnSavePresetsJson(m_store.SaveToJson());
    RebuildPresetList();
    m_presetInfo.Message(L"预设已保存，全局快捷键已同步更新。");
    m_presetInfo.IsOpen(true);
}

void SettingsWindow::RefreshDisplaysList()
{
    m_syncingSystem = true;
    m_displays = HdrMonitor::EnumerateDisplays();
    m_hdrDisplayCombo.Items().Clear();
    m_hdrDisplayCombo.Items().Append(box_value(L"自动识别小米系显示器（EDID: XMI*）"));
    auto configured = Config::HdrTargetDisplayId();
    int sel = 0;
    for (size_t i = 0; i < m_displays.size(); ++i)
    {
        m_hdrDisplayCombo.Items().Append(box_value(m_displays[i].label));
        if (!configured.empty() && m_displays[i].deviceId == configured) sel = static_cast<int>(i) + 1;
    }
    m_hdrDisplayCombo.SelectedIndex(sel);
    m_syncingSystem = false;
}

void SettingsWindow::SyncSystemSwitches()
{
    m_syncingSystem = true;
    m_hdrAutoPresetSwitch.IsOn(Config::HdrAutoFollowPreset());
    m_hdrLdMemSwitch.IsOn(Config::HdrLocalDimmingMemoryEnabled());
    m_crosshairLinkSwitch.IsOn(Config::CrosshairGameModeOnly());
    m_volumeKeySwitch.IsOn(Config::CaptureVolumeKeys().value_or(false));
    m_startupSwitch.IsOn(Startup::IsEnabled().value_or(false));
    m_ui4kSwitch.IsOn(m_lastSnapshot.monitor.ui4k);
    m_ui4kSwitch.IsEnabled(m_lastSnapshot.online);
    m_syncingSystem = false;
    RefreshDisplaysList();
}

void SettingsWindow::Show(int initialTab)
{
    SyncSystemSwitches();
    if (!m_appWindow.IsVisible())
    {
        m_addressField.Text(Config::DeviceAddress().value_or(L""));
        m_tokenField.Password(Config::BleToken());
        m_mode.SelectedIndex(Config::Mode() == Config::ConnectionMode::Bluetooth ? 0 : 1);
        m_errorInfo.IsOpen(false);
        m_presetInfo.IsOpen(false);
        SelectTab(initialTab);
        CenterOnScreen();
    }
    else
    {
        SelectTab(initialTab);
    }
    m_appWindow.Show();
    m_window.Activate();
    SetForegroundWindow(m_hwnd);
    ResizeToContent();
}

void SettingsWindow::Hide() { m_appWindow.Hide(); }

void SettingsWindow::ResizeToContent()
{
    constexpr float widthDip = 560.0f;
    m_root.Measure({ widthDip, std::numeric_limits<float>::infinity() });
    double scale = static_cast<double>(GetDpiForWindow(m_hwnd)) / 96.0;
    auto height = std::clamp(m_root.DesiredSize().Height, 400.0f, 700.0f);
    MONITORINFO monitor{ sizeof(monitor) };
    if (GetMonitorInfoW(MonitorFromWindow(m_hwnd, MONITOR_DEFAULTTONEAREST), &monitor))
        height = std::min(height, static_cast<float>((monitor.rcWork.bottom - monitor.rcWork.top) / scale - 60));
    m_appWindow.ResizeClient({ static_cast<int>(std::ceil(widthDip * scale)), static_cast<int>(std::ceil(height * scale)) });
}

void SettingsWindow::CenterOnScreen()
{
    POINT cursor{}; GetCursorPos(&cursor);
    MONITORINFO info{ sizeof(info) };
    if (!GetMonitorInfoW(MonitorFromPoint(cursor, MONITOR_DEFAULTTONEAREST), &info)) return;
    auto size = m_appWindow.Size();
    int x = info.rcWork.left + (info.rcWork.right - info.rcWork.left - size.Width) / 2;
    int y = info.rcWork.top + (info.rcWork.bottom - info.rcWork.top - size.Height) / 2;
    m_appWindow.Move({ x, y });
}
