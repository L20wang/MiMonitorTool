#include "pch.h"

#include "HdrMonitor.h"

#include <wrl/client.h>

#pragma comment(lib, "dxgi.lib")

namespace
{
    std::wstring ExtractProductCode(std::wstring const& deviceId)
    {
        auto first = deviceId.find(L'#');
        if (first == std::wstring::npos) return {};
        auto second = deviceId.find(L'#', first + 1);
        if (second == std::wstring::npos) return deviceId.substr(first + 1);
        return deviceId.substr(first + 1, second - first - 1);
    }

    bool StartsWithCaseInsensitive(std::wstring const& text, std::wstring const& prefix)
    {
        if (text.size() < prefix.size()) return false;
        for (size_t i = 0; i < prefix.size(); ++i)
        {
            if (towupper(text[i]) != towupper(prefix[i])) return false;
        }
        return true;
    }
}

std::vector<HdrMonitor::DisplayInfo> HdrMonitor::EnumerateDisplays()
{
    std::vector<DisplayInfo> result;
    for (DWORD adapterIdx = 0;; ++adapterIdx)
    {
        DISPLAY_DEVICEW adapter{};
        adapter.cb = sizeof(adapter);
        if (!EnumDisplayDevicesW(nullptr, adapterIdx, &adapter, 0)) break;
        if (!(adapter.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP)) continue;

        for (DWORD monIdx = 0;; ++monIdx)
        {
            DISPLAY_DEVICEW monitor{};
            monitor.cb = sizeof(monitor);
            if (!EnumDisplayDevicesW(adapter.DeviceName, monIdx, &monitor, EDD_GET_DEVICE_INTERFACE_NAME)) break;
            if (!(monitor.StateFlags & DISPLAY_DEVICE_ACTIVE)) continue;
            if (monitor.DeviceID[0] == L'\0') continue;

            DisplayInfo info;
            info.deviceName = adapter.DeviceName;
            info.deviceId = monitor.DeviceID;
            info.productCode = ExtractProductCode(info.deviceId);

            std::wstring slot = info.deviceName;
            auto slash = slot.rfind(L'\\');
            if (slash != std::wstring::npos) slot = slot.substr(slash + 1);

            info.label = info.productCode.empty() ? slot : (info.productCode + L" · " + slot);
            result.push_back(std::move(info));
        }
    }
    return result;
}

std::optional<HdrMonitor::DisplayInfo> HdrMonitor::ResolveTargetDisplay(
    std::vector<DisplayInfo> const& displays,
    std::wstring const& configuredDeviceId)
{
    if (!configuredDeviceId.empty())
    {
        for (auto const& d : displays)
            if (d.deviceId == configuredDeviceId) return d;
        return std::nullopt;
    }

    // Auto-match Xiaomi EDID vendor prefix "XMI" (covers XMI27B3 2025 & XMI3009 2026)
    std::vector<DisplayInfo> matches;
    for (auto const& d : displays)
    {
        if (StartsWithCaseInsensitive(d.productCode, L"XMI"))
            matches.push_back(d);
    }
    if (matches.size() == 1) return matches.front();
    if (displays.size() == 1) return displays.front();
    return std::nullopt;
}

std::optional<bool> HdrMonitor::QueryWindowsHdrEnabled(std::wstring const& targetDeviceName)
{
    Microsoft::WRL::ComPtr<IDXGIFactory1> factory;
    if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))) || !factory)
        return std::nullopt;

    bool anyOutput = false;
    bool anyHdr = false;

    for (UINT aIdx = 0;; ++aIdx)
    {
        Microsoft::WRL::ComPtr<IDXGIAdapter1> adapter;
        if (factory->EnumAdapters1(aIdx, &adapter) == DXGI_ERROR_NOT_FOUND) break;
        if (!adapter) break;

        for (UINT oIdx = 0;; ++oIdx)
        {
            Microsoft::WRL::ComPtr<IDXGIOutput> output;
            if (adapter->EnumOutputs(oIdx, &output) == DXGI_ERROR_NOT_FOUND) break;
            if (!output) break;

            Microsoft::WRL::ComPtr<IDXGIOutput6> output6;
            if (FAILED(output.As(&output6)) || !output6) continue;

            DXGI_OUTPUT_DESC1 desc{};
            if (FAILED(output6->GetDesc1(&desc)) || !desc.AttachedToDesktop) continue;

            bool isHdr = (desc.ColorSpace == DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020);
            if (!targetDeviceName.empty())
            {
                if (targetDeviceName == desc.DeviceName)
                    return isHdr;
            }
            else
            {
                anyOutput = true;
                if (isHdr) anyHdr = true;
            }
        }
    }

    if (!targetDeviceName.empty()) return std::nullopt;
    return anyOutput ? std::optional<bool>(anyHdr) : std::nullopt;
}
