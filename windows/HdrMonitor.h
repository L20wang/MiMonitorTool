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
        int width{ 0 };            // Active pixel width, e.g. 3840
        int height{ 0 };           // Active pixel height, e.g. 2160
        int refreshHz{ 0 };        // Rounded vertical refresh rate in Hz, e.g. 160 / 320
    };

    std::vector<DisplayInfo> EnumerateDisplays();
    std::optional<DisplayInfo> ResolveTargetDisplay(
        std::vector<DisplayInfo> const& displays,
        std::wstring const& configuredDeviceId);
    std::wstring ResolveMonitorDisplayName(std::wstring const& configuredDeviceId);

    // Query (or re-enable) SDR wide color on this exact display interface only.
    bool SdrWideColor(std::wstring const& deviceId, bool restore = false);

    // Queries Windows DXGI IDXGIOutput6 ColorSpace for HDR (RGB_FULL_G2084_NONE_P2020)
    std::optional<bool> QueryWindowsHdrEnabled(std::wstring const& targetDeviceName = {});

    enum class HdrToggleResult
    {
        AlreadyMatched,
        Changed,
        Failed,
    };

    // Toggles Windows HDR (Advanced Color) strictly for targetDeviceName (returns Failed if empty)
    HdrToggleResult SetWindowsHdrEnabled(bool enable, std::wstring const& targetDeviceName);
}
