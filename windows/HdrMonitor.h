#pragma once

#include <optional>
#include <string>
#include <vector>

namespace HdrMonitor
{
    struct DisplayInfo
    {
        std::wstring deviceName;   // e.g. \\.\DISPLAY1
        std::wstring deviceId;     // e.g. \\?\DISPLAY#XMI3009#...
        std::wstring productCode;  // e.g. XMI3009 / XMI27B3
        std::wstring friendlyName; // EDID monitor name, e.g. Redmi G Pro 32U / Redmi G Pro 27U
        std::wstring label;        // Friendly display label
    };

    std::vector<DisplayInfo> EnumerateDisplays();
    std::optional<DisplayInfo> ResolveTargetDisplay(
        std::vector<DisplayInfo> const& displays,
        std::wstring const& configuredDeviceId);
    std::wstring ResolveMonitorDisplayName(std::wstring const& configuredDeviceId);

    // Queries Windows DXGI IDXGIOutput6 ColorSpace for HDR (RGB_FULL_G2084_NONE_P2020)
    std::optional<bool> QueryWindowsHdrEnabled(std::wstring const& targetDeviceName = {});

    // Toggles Windows HDR (Advanced Color) for the target display (or primary/all HDR-capable displays if empty)
    bool SetWindowsHdrEnabled(bool enable, std::wstring const& targetDeviceName = {});
}
